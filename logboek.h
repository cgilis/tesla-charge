#pragma once
// Logboek: wat het bordje deed en waarom, om achteraf na te kijken wat er gebeurde. De pagina haalt het op via /logboek.
//
// Tekstregels in een ring van blokken in flash. Alleen het laatste blok staat in het geheugen; het gaat om de paar minuten naar
// flash, dus na een stroompanne ontbreken hoogstens die minuten. Gewone C++ zonder ESPHome (test/logboek_test.cpp).
// Het logboek wordt doorgestuurd: VIN en IP-adressen gaan er hier uit.

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <mutex>
#include <string>
#include <utility>

namespace logboek {

struct Opslag {
  virtual ~Opslag() = default;
  virtual std::string lees(int blok) = 0;  // leeg als het er niet is
  virtual bool schrijf(int blok, const std::string &inhoud) = 0;
};

// Vervangt een VIN (17 letters en cijfers, met een cijfer erin) en IP-adressen.
inline std::string zonder_gegevens(const std::string &tekst) {
  std::string uit;
  for (size_t i = 0; i < tekst.size();) {
    size_t j = i;
    int punten = 0, cijfers = 0, letters = 0;
    while (j < tekst.size() && (std::isalnum(static_cast<unsigned char>(tekst[j])) || (tekst[j] == '.' && letters == 0))) {
      const unsigned char c = tekst[j++];
      if (c == '.') punten++;
      else if (std::isdigit(c)) cijfers++;
      else letters++;
    }
    if (j == i) {
      const char c = tekst[i++];
      uit += c == '\n' || c == '\r' ? ' ' : c;
      continue;
    }
    std::string woord = tekst.substr(i, j - i);
    int a, b, c, d;
    if (letters == 0 && punten >= 3 && std::sscanf(woord.c_str(), "%d.%d.%d.%d", &a, &b, &c, &d) == 4) woord = "[ip]";
    else if (j - i == 17 && punten == 0 && cijfers > 0 && letters > 0) woord = "[vin]";
    uit += woord;
    i = j;
  }
  return uit;
}

class Logboek {
 public:
  static constexpr int BLOKKEN = 24;        // samen zo'n 90 kB: ruim een week
  static constexpr size_t BLOK = 3800;      // bytes tekst per blok
  static constexpr uint32_t BEWAAR = 300000;  // zo vaak naar flash, als er iets bij kwam

  // Verder waar het voor de herstart stopte.
  void begin(Opslag *opslag) {
    std::lock_guard<std::mutex> slot(slot_);
    opslag_ = opslag;
    uint32_t hoogste = 0;
    std::string laatste;
    for (int i = 0; i < BLOKKEN; i++) {
      std::string b = opslag->lees(i);
      const uint32_t n = nummer_van_(b);
      if (n > hoogste && static_cast<int>(n % BLOKKEN) == i) hoogste = n, laatste = b.substr(4);
    }
    nummer_ = std::max<uint32_t>(hoogste, 1);
    tekst_ = laatste + tekst_;
  }

  void regel(const std::string &tijd, const std::string &tekst) {
    const std::string r = (tijd + " " + zonder_gegevens(tekst)).substr(0, 300) + "\n";
    std::lock_guard<std::mutex> slot(slot_);
    if (tekst_.size() + r.size() > BLOK) {
      bewaar_();
      nummer_++;
      tekst_.clear();
    }
    tekst_ += r;
    nieuw_ = true;
  }

  // Alleen als `waarde` anders is dan de vorige keer voor deze naam.
  void volg(const std::string &tijd, const std::string &naam, const std::string &waarde) {
    auto it = vorige_.find(naam);
    if (it != vorige_.end() && it->second == waarde) return;
    vorige_[naam] = waarde;
    regel(tijd, naam + ": " + (waarde.empty() ? "-" : waarde));
  }

  // Zoals volg(), voor iets wat vaak even wegvalt: pas als het `na` ms zo blijft.
  void volg_traag(uint32_t nu, uint32_t na, const std::string &tijd, const std::string &naam, const std::string &waarde) {
    auto &w = wacht_[naam];
    if (w.first != waarde) w = {waarde, nu};
    if (nu - w.second >= na) volg(tijd, naam, waarde);
  }

  void bewaar(uint32_t nu, bool meteen = false) {
    std::lock_guard<std::mutex> slot(slot_);
    if (!nieuw_ || (!meteen && nu - bewaard_op_ < BEWAAR)) return;
    bewaard_op_ = nu;
    bewaar_();
  }

  // Alles, van oud naar nieuw, blok per blok. `stuur` draait zonder slot: een trage telefoon houdt het bordje niet op.
  void lees(const std::function<void(const std::string &)> &stuur) {
    uint32_t laatste;
    {
      std::lock_guard<std::mutex> slot(slot_);
      laatste = nummer_;
    }
    for (uint32_t n = laatste >= BLOKKEN ? laatste - BLOKKEN + 1 : 1; n <= laatste; n++) {
      std::string deel;
      {
        std::lock_guard<std::mutex> slot(slot_);
        if (n == nummer_) {
          deel = tekst_;
        } else if (opslag_ != nullptr) {
          deel = opslag_->lees(n % BLOKKEN);
          deel = nummer_van_(deel) == n ? deel.substr(4) : "";
        }
      }
      if (!deel.empty()) stuur(deel);
    }
  }

 private:
  static uint32_t nummer_van_(const std::string &b) {
    uint32_t n = 0;
    if (b.size() >= 4) std::memcpy(&n, b.data(), 4);
    return n;
  }
  void bewaar_() {
    if (opslag_ == nullptr) return;
    std::string b(4, '\0');
    std::memcpy(&b[0], &nummer_, 4);
    if (opslag_->schrijf(nummer_ % BLOKKEN, b + tekst_)) nieuw_ = false;
  }

  std::mutex slot_;
  Opslag *opslag_{nullptr};
  uint32_t nummer_{1};
  std::string tekst_;
  bool nieuw_{false};
  uint32_t bewaard_op_{0};
  // alleen vanuit de hoofdlus
  std::map<std::string, std::string> vorige_;
  std::map<std::string, std::pair<std::string, uint32_t>> wacht_;
};

// Het verbruik per kwartier, zoals het capaciteitstarief rekent: gemiddeld over de tijd, met de hoogste meting.
class Kwartier {
 public:
  void meting(uint32_t nu, float watt, float ampere) {
    if (metingen_ > 0 && nu - laatste_ < 60000) {
      som_ += static_cast<double>(watt_) * (nu - laatste_);
      duur_ += nu - laatste_;
    }
    laatste_ = nu;
    watt_ = watt;
    hoogste_ = metingen_ == 0 ? watt : std::max(hoogste_, watt);
    metingen_++;
    if (ampere > 0) {
      laag_a_ = laag_a_ == 0 ? ampere : std::min(laag_a_, ampere);
      hoog_a_ = std::max(hoog_a_, ampere);
    }
  }
  // De samenvatting; daarna begint een nieuw kwartier.
  std::string sluit() {
    char buf[96];
    if (duur_ == 0) std::snprintf(buf, sizeof(buf), "geen P1-meting");
    else std::snprintf(buf, sizeof(buf), "net gem %.2f kW, max %.2f kW", som_ / duur_ / 1000, hoogste_ / 1000);
    std::string uit = buf;
    if (hoog_a_ > 0) {
      std::snprintf(buf, sizeof(buf), ", auto %.0f-%.0f A", laag_a_, hoog_a_);
      uit += buf;
    }
    const uint32_t laatste = laatste_;
    const float watt = watt_;
    const bool door = metingen_ > 0;
    *this = Kwartier();
    if (door) laatste_ = laatste, watt_ = watt, hoogste_ = watt, metingen_ = 1;
    return uit;
  }

 private:
  double som_{0};
  uint32_t duur_{0}, laatste_{0};
  float watt_{0}, hoogste_{0}, laag_a_{0}, hoog_a_{0};
  int metingen_{0};
};

// Of de laatste update mislukt is. De bootloader zet de vorige versie terug als een nieuwe niet meteen een minuut blijft draaien.
// De vlag staat in flash: 0 = niets, 1 = herstart met een nieuwe versie, 100 + reden (esp_reset_reason) = teruggezet.
// `proef`: deze versie draait haar eerste minuut nog. `ongeldig`: in de andere helft van het flash staat een teruggezette versie.
inline int update_na_start(int vlag, bool proef, bool ongeldig, int reden) {
  if (proef) return vlag;
  if (!ongeldig) return 0;
  return vlag >= 100 ? vlag : 100 + (vlag == 1 ? reden : 0);
}

inline Logboek boek;
inline std::string (*klok)() = nullptr;  // de tijd voor een regel; leeg tot het logboek loopt

// Een regel van de ESPHome-logger ("[I][p1:123]: tekst", met kleurcodes) in het logboek zetten.
inline void melding(uint32_t nu, const std::string &tijd, bool waarschuwing, const std::string &regel) {
  static std::mutex slot;
  static std::string vorige;
  static uint32_t vorige_op = 0;
  const size_t p = regel.find("]: ");
  std::string s = p == std::string::npos ? regel : regel.substr(p + 3);
  s = s.substr(0, s.find('\033'));
  if (s.find("laadstroom") != std::string::npos) return;  // te vaak: staat in de samenvatting per kwartier
  {
    std::lock_guard<std::mutex> l(slot);
    if (s == vorige && nu - vorige_op < 900000) return;
    vorige = s;
    vorige_op = nu;
  }
  boek.regel(tijd, (waarschuwing ? "! " : "> ") + s);
}
inline Kwartier kwartier;

}  // namespace logboek
