// Thuisbatterij vasthouden terwijl de auto laadt: Solis S6-EH3P10K2-H met datalogger S2-WL-ST, via Modbus TCP.
//
// Vasthouden = de maximale ontlaadstroom (holding register 43118, stappen van 0,1 A) op 0 zetten, en na het laden de
// oude waarde terugzetten. Laden met zonnestroom blijft gewoon werken.
//
// - Schrijven gebeurt alleen bij begin en einde van het laden: instellingen staan in het EEPROM van de omvormer.
// - De oude waarde gaat eerst in het flashgeheugen van het bordje, dan pas wordt er geschreven. Valt het bordje uit
//   tijdens het laden, dan zet het die waarde na de herstart terug.
// - Elke schrijfopdracht wordt teruggelezen, en daarna kijkt het bordje of de batterij echt niet meer levert.
// - Het bordje zoekt de datalogger zelf (poort 502) en controleert de registers van de omvormer voor het iets schrijft.
//
// Alleen POSIX-sockets, zodat test/solis_test.cpp dit op een computer kan testen. poll() en geen select(): zie CLAUDE.md.
#pragma once

#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/poll.h>
#include <sys/socket.h>
#include <unistd.h>

#include <atomic>
#include <cerrno>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>

namespace solis {

constexpr uint16_t REG_MAX_ONTLADEN = 43118;  // holding, 0,1 A
constexpr uint16_t REG_BATTERIJ = 33135;      // input: +0 richting (1 = ontladen), +4 SOC (%), +14/+15 vermogen (W)
constexpr uint16_t AANTAL_BATTERIJ = 16;
constexpr int LEVERT_W = 200;  // minder telt als meetruis of eigen verbruik

enum class Status : int {
  UIT,             // de schakelaar staat uit
  ZOEKT,           // de datalogger zoeken
  NIET_GEVONDEN,   // geen datalogger met een Solis erachter
  KLAAR,           // gevonden, de auto laadt niet
  VASTGEHOUDEN,    // ontlaadstroom staat op 0
  LEVERT_TOCH,     // staat op 0, maar de batterij levert nog
  STAAT_AL_OP_0,   // niet door ons: dan ook niets terug te zetten
  SCHRIJVEN_MISLUKT,
  TERUGZETTEN_MISLUKT,
};

// Wat een herstart moet overleven. bewaar_*() geeft pas true als het echt in het flashgeheugen staat.
struct Opslag {
  virtual ~Opslag() = default;
  virtual int oude_waarde() = 0;  // -1: niets terug te zetten
  virtual bool bewaar_oude_waarde(int waarde) = 0;
  virtual uint32_t ip() = 0;  // netwerkvolgorde, 0: onbekend
  virtual void bewaar_ip(uint32_t ip) = 0;
};

// Eén verbinding met de datalogger. Die laat maar weinig verbindingen toe: na elke klus weer sluiten. Sluiten en meteen
// opnieuw openen vermijden: bij sommige firmware van de S2-WL-ST loopt poort 502 dan enkele minuten vast.
class Modbus {
 public:
  Modbus(uint32_t ip, uint16_t poort, int timeout_ms) : timeout_ms_(timeout_ms) {
    fd_ = open_(ip, poort);
    if (fd_ >= 0 && !(wacht_(POLLOUT) && verbonden_(fd_))) sluit_();
  }
  Modbus(int open_fd, int timeout_ms) : fd_(open_fd), timeout_ms_(timeout_ms) {}  // neemt de verbinding over
  ~Modbus() { sluit_(); }
  Modbus(const Modbus &) = delete;
  Modbus &operator=(const Modbus &) = delete;

  bool open() const { return fd_ >= 0; }

  // functie 3: holding registers, functie 4: input registers
  bool lees(uint8_t functie, uint16_t adres, uint16_t aantal, uint16_t *uit) {
    uint8_t data[2 + 2 * 32];
    if (aantal > 32) return false;
    const int n = vraag_(functie, adres, aantal, data, sizeof(data));
    if (n != 1 + 2 * aantal || data[0] != 2 * aantal) return false;
    for (int i = 0; i < aantal; i++) uit[i] = data[1 + 2 * i] << 8 | data[2 + 2 * i];
    return true;
  }
  bool schrijf(uint16_t adres, uint16_t waarde) {
    uint8_t data[8];
    return vraag_(6, adres, waarde, data, sizeof(data)) == 4 && (data[0] << 8 | data[1]) == adres &&
           (data[2] << 8 | data[3]) == waarde;
  }

  static int open_(uint32_t ip, uint16_t poort) {
    const int fd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return -1;
    fcntl(fd, F_SETFL, fcntl(fd, F_GETFL, 0) | O_NONBLOCK);
    sockaddr_in doel = {};
    doel.sin_family = AF_INET;
    doel.sin_port = htons(poort);
    doel.sin_addr.s_addr = ip;
    if (connect(fd, (sockaddr *) &doel, sizeof(doel)) != 0 && errno != EINPROGRESS) {
      close(fd);
      return -1;
    }
    return fd;
  }
  static bool verbonden_(int fd) {
    int fout = 0;
    socklen_t lengte = sizeof(fout);
    return getsockopt(fd, SOL_SOCKET, SO_ERROR, &fout, &lengte) == 0 && fout == 0;
  }

 private:
  bool wacht_(short waarop) {
    pollfd p = {fd_, waarop, 0};
    return poll(&p, 1, timeout_ms_) == 1 && (p.revents & waarop);
  }
  bool ontvang_(uint8_t *doel, int n) {
    while (n > 0) {
      if (!wacht_(POLLIN)) return false;
      const int r = recv(fd_, doel, n, 0);
      if (r <= 0) return false;
      doel += r;
      n -= r;
    }
    return true;
  }
  // Stuurt één vraag en geeft de lengte van de data na de functiecode, of -1. Na een fout sluit de verbinding, zodat
  // een laat antwoord nooit bij een volgende vraag terechtkomt.
  int vraag_(uint8_t functie, uint16_t adres, uint16_t waarde, uint8_t *data, int max) {
    if (fd_ < 0) return -1;
    const uint16_t nr = ++nr_;
    const uint8_t uit[12] = {uint8_t(nr >> 8), uint8_t(nr), 0, 0, 0, 6, 1, functie,
                             uint8_t(adres >> 8), uint8_t(adres), uint8_t(waarde >> 8), uint8_t(waarde)};
    uint8_t kop[8];
    if (send(fd_, uit, sizeof(uit), 0) == (int) sizeof(uit) && ontvang_(kop, sizeof(kop))) {
      const int n = (kop[4] << 8 | kop[5]) - 2;
      if ((kop[0] << 8 | kop[1]) == nr && kop[2] == 0 && kop[3] == 0 && kop[6] == 1 && kop[7] == functie && n > 0 &&
          n <= max && ontvang_(data, n))
        return n;
    }
    sluit_();
    return -1;
  }
  void sluit_() {
    if (fd_ >= 0) close(fd_);
    fd_ = -1;
  }

  int fd_{-1};
  int timeout_ms_;
  uint16_t nr_{0};
};

class Batterij {
 public:
  Batterij(Opslag &opslag, void (*pauze)(uint32_t ms), uint16_t poort = 502, int timeout_ms = 5000)
      : opslag_(opslag), pauze_(pauze), poort_(poort), timeout_ms_(timeout_ms) {}

  // Voor de pagina en het logboek, vanuit een andere taak te lezen.
  std::atomic<Status> status{Status::UIT};
  std::atomic<uint32_t> ip{0};
  std::atomic<int> soc{-1};
  std::atomic<int> ontladen_w{0};
  std::atomic<int> grens{-1};  // laatst gelezen ontlaadstroom, 0,1 A
  std::atomic<uint32_t> gelezen_op{0};  // wanneer soc en ontladen_w gelezen zijn (nu van stap())
  std::atomic<int> open_poorten{0};     // bij het laatste zoeken: toestellen met poort 502 open
  std::atomic<bool> volg{false};        // elke minuut uitlezen in plaats van om de 15: tijdens een laadpauze

  // Elke paar seconden, vanuit een eigen taak. aan: de schakelaar; vast: de auto laadt; eigen_ip: van het bordje, 0
  // zonder netwerk; nu: ms sinds de start.
  void stap(bool aan, bool vast, uint32_t eigen_ip, uint32_t nu) {
    const bool terugzetten = opslag_.oude_waarde() >= 0;
    if (!aan && !terugzetten) {
      status = Status::UIT;
      begonnen_ = false;
      return;
    }
    if (eigen_ip == 0) return;
    if (!begonnen_ || vast != vast_ || aan != aan_) {  // iets veranderd: meteen aan de slag
      begonnen_ = true;
      vast_ = vast;
      aan_ = aan;
      pogingen_ = 0;
      volgende_ = nu;
    }
    if ((int32_t) (nu - volgende_) < 0) return;

    if (ip == 0) ip = opslag_.ip();
    std::unique_ptr<Modbus> verbinding;
    if (ip == 0 || fouten_ >= 6) {
      if (status != Status::TERUGZETTEN_MISLUKT) status = Status::ZOEKT;
      uint32_t gevonden = 0;
      verbinding = zoek_(eigen_ip, gevonden);
      fouten_ = 0;
      if (gevonden == 0) {
        status = terugzetten ? Status::TERUGZETTEN_MISLUKT : Status::NIET_GEVONDEN;
        volgende_ = nu + (vast || terugzetten ? 2 : 10) * MINUUT;
        return;
      }
      if (gevonden != ip) opslag_.bewaar_ip(gevonden);
      ip = gevonden;
    }

    if (!verbinding) verbinding = std::make_unique<Modbus>(ip, poort_, timeout_ms_);
    Modbus &m = *verbinding;
    uint16_t nu_ingesteld;
    if (!lees_batterij_(m) || !m.lees(3, REG_MAX_ONTLADEN, 1, &nu_ingesteld)) {
      // Steeds langer wachten (20 s, 40 s, ... 5 min): een vastgelopen poort komt na enkele minuten vanzelf terug. Pas
      // na 6 keer, een kwartier, opnieuw zoeken: dan heeft de datalogger misschien een ander IP.
      if (terugzetten && !(aan && vast)) status = Status::TERUGZETTEN_MISLUKT;
      const uint32_t wachten = 20000u << fouten_++;
      volgende_ = nu + (wachten < 5 * MINUUT ? wachten : 5 * MINUUT);
      return;
    }
    fouten_ = 0;
    grens = nu_ingesteld;
    gelezen_op = nu;
    if (aan && vast)
      houd_vast_(m, nu_ingesteld, nu);
    else if (terugzetten)
      zet_terug_(m, nu_ingesteld, nu);
    else
      klaar_(nu);
  }

 private:
  static constexpr uint32_t MINUUT = 60000;

  void klaar_(uint32_t nu) {
    status = aan_ ? Status::KLAAR : Status::UIT;
    volgende_ = nu + (volg ? 1 : 15) * MINUUT;
  }

  void houd_vast_(Modbus &m, uint16_t ingesteld, uint32_t nu) {
    if (ingesteld == 0) {
      if (opslag_.oude_waarde() < 0)
        status = Status::STAAT_AL_OP_0;
      else if (nu - geschreven_op_ < 50000 && status == Status::VASTGEHOUDEN)
        ;  // de omvormer even tijd geven
      else
        status = ontladen_w > LEVERT_W ? Status::LEVERT_TOCH : Status::VASTGEHOUDEN;
      volgende_ = nu + 5 * MINUUT;
      return;
    }
    // Hoogstens 2 pogingen per laadbeurt: een omvormer die niet luistert, niet blijven beschrijven.
    if (pogingen_ >= 2) {
      status = Status::SCHRIJVEN_MISLUKT;
      volgende_ = nu + 15 * MINUUT;
      return;
    }
    // Ook als er al een oude waarde bewaard is: wat er nu staat, is wat de bewoner of de omvormer het laatst koos.
    if (opslag_.oude_waarde() != ingesteld && !opslag_.bewaar_oude_waarde(ingesteld)) {
      status = Status::SCHRIJVEN_MISLUKT;
      volgende_ = nu + 5 * MINUUT;
      return;
    }
    pogingen_++;
    const bool gelukt = schrijf_en_controleer_(m, 0);
    geschreven_op_ = nu;
    status = gelukt ? Status::VASTGEHOUDEN : Status::SCHRIJVEN_MISLUKT;
    volgende_ = nu + MINUUT;
  }

  void zet_terug_(Modbus &m, uint16_t ingesteld, uint32_t nu) {
    // Staat er geen 0 meer, dan heeft iemand anders ze gewijzigd (of is het vasthouden nooit gelukt): zo laten.
    if (ingesteld != 0 || schrijf_en_controleer_(m, opslag_.oude_waarde())) {
      if (opslag_.bewaar_oude_waarde(-1)) return klaar_(nu);
    }
    status = Status::TERUGZETTEN_MISLUKT;
    // Blijven proberen, maar steeds minder vaak: 1, 2, 4, 8 en dan om de 15 minuten.
    volgende_ = nu + (pogingen_ < 4 ? 1u << pogingen_ : 15u) * MINUUT;
    pogingen_++;
  }

  bool schrijf_en_controleer_(Modbus &m, uint16_t waarde) {
    // Ook zonder antwoord teruglezen: de opdracht kan toch aangekomen zijn.
    m.schrijf(REG_MAX_ONTLADEN, waarde);
    for (int i = 0; i < 3; i++) {
      pauze_(2000);
      uint16_t terug;
      bool gelezen = m.open() && m.lees(3, REG_MAX_ONTLADEN, 1, &terug);
      if (!gelezen) {
        Modbus opnieuw(ip, poort_, timeout_ms_);
        gelezen = opnieuw.lees(3, REG_MAX_ONTLADEN, 1, &terug);
      }
      if (gelezen) {
        grens = terug;
        if (terug == waarde) return true;
      }
    }
    return false;
  }

  bool lees_batterij_(Modbus &m) {
    uint16_t r[AANTAL_BATTERIJ];
    if (!m.lees(4, REG_BATTERIJ, AANTAL_BATTERIJ, r)) return false;
    if (r[0] > 1 || r[4] > 100) return false;  // geen Solis met batterij
    soc = r[4];
    const int32_t w = int32_t(uint32_t(r[14]) << 16 | r[15]);
    ontladen_w = r[0] == 1 ? std::abs(w) : 0;
    return true;
  }

  // Elk adres van het eigen netwerk (/24) op poort 502 proberen, 6 tegelijk, en kijken of er een Solis antwoordt.
  // Geeft de verbinding terug waarmee hij gevonden is, zodat er niet meteen een tweede nodig is.
  std::unique_ptr<Modbus> zoek_(uint32_t eigen_ip, uint32_t &gevonden) {
    const uint32_t eigen = ntohl(eigen_ip), net = eigen & 0xFFFFFF00;
    int gezien = 0;
    for (uint32_t van = 1; van < 255; van += 6) {
      pollfd p[6];
      uint32_t adres[6];
      int n = 0;
      for (uint32_t h = van; h < van + 6 && h < 255; h++) {
        if ((net | h) == eigen) continue;
        const int fd = Modbus::open_(htonl(net | h), poort_);
        if (fd < 0) continue;
        adres[n] = htonl(net | h);
        p[n++] = {fd, POLLOUT, 0};
      }
      pauze_(800);  // wifi in slaapstand en ARP kosten soms meer dan 400 ms
      if (n > 0) poll(p, n, 0);
      std::unique_ptr<Modbus> open[6];
      for (int i = 0; i < n; i++) {
        if ((p[i].revents & POLLOUT) && Modbus::verbonden_(p[i].fd))
          open[i] = std::make_unique<Modbus>(p[i].fd, timeout_ms_), gezien++;
        else
          close(p[i].fd);
      }
      for (int i = 0; i < n; i++) {
        uint16_t w;
        if (open[i] && lees_batterij_(*open[i]) && open[i]->lees(3, REG_MAX_ONTLADEN, 1, &w)) {
          gevonden = adres[i];
          open_poorten = gezien;
          return std::move(open[i]);
        }
      }
    }
    open_poorten = gezien;
    return nullptr;
  }

  Opslag &opslag_;
  void (*pauze_)(uint32_t);
  uint16_t poort_;
  int timeout_ms_;
  bool begonnen_{false}, vast_{false}, aan_{false};
  int pogingen_{0}, fouten_{0};
  uint32_t volgende_{0}, geschreven_op_{0};
};

}  // namespace solis
