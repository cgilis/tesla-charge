// Test solis.h tegen een nagebootste omvormer: g++ -std=c++17 -pthread test/solis_test.cpp -o /tmp/t && /tmp/t
#include "../solis.h"

#include <cstring>

#include <cstdio>
#include <thread>

using solis::Status;
static int fouten = 0;
#define CHECK(x) do { if (!(x)) { fouten++; printf("FOUT regel %d: %s\n", __LINE__, #x); } } while (0)

struct NepOmvormer {
  std::atomic<int> grens{500}, schrijfacties{0}, richting{1}, vermogen{0}, soc{60}, verbindingen{0};
  std::atomic<bool> negeert{false}, stil{false}, geen_antwoord_op_schrijven{false}, geen_blok{false}, eerste_dicht{false}, ander_nr{false};
  int fd, poort;
  NepOmvormer() {
    fd = socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in a = {};
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = inet_addr("127.0.0.77");
    bind(fd, (sockaddr *) &a, sizeof(a));
    socklen_t l = sizeof(a);
    getsockname(fd, (sockaddr *) &a, &l);
    poort = ntohs(a.sin_port);
    listen(fd, 8);
    std::thread([this] {
      for (;;) {
        int c = accept(fd, nullptr, nullptr);
        verbindingen++;
        uint8_t v[12];
        while (recv(c, v, 12, MSG_WAITALL) == 12) {
          if (stil || (eerste_dicht && verbindingen == 1)) break;
          int f = v[7], adres = v[8] << 8 | v[9], w = v[10] << 8 | v[11];
          if (ander_nr) v[0] ^= 0x55;
          uint8_t u[80] = {v[0], v[1], 0, 0, 0, 0, 1, (uint8_t) f};
          int n = 0;
          if (f == 6 && adres == 43118) {
            schrijfacties++;
            if (!negeert) grens = w;
            if (geen_antwoord_op_schrijven) break;
            memcpy(u + 8, v + 8, 4);
            n = 4;
          } else if ((f == 3 && adres == 43118 && w == 1) || (f == 4 && adres == 33135 && w == 16 && !geen_blok)) {
            u[8] = 2 * w;
            n = 1 + 2 * w;
            auto zet = [&](int i, int x) { u[9 + 2 * i] = x >> 8; u[10 + 2 * i] = x; };
            if (f == 3) zet(0, grens);
            else { zet(0, richting); zet(4, soc); zet(15, vermogen); }
          } else if (geen_blok && f == 4 && w <= 2) {
            u[8] = 2 * w;
            n = 1 + 2 * w;
            u[8 + 2 * w] = adres == 33135 ? richting : adres == 33139 ? soc : vermogen;
          } else {
            u[7] |= 0x80;
            u[8] = 2;
            n = 1;
          }
          u[5] = n + 2;
          send(c, u, 8 + n, MSG_NOSIGNAL);
        }
        close(c);
      }
    }).detach();
  }
};

struct NepOpslag : solis::Opslag {
  int oud = -1;
  uint32_t adres = 0;
  bool vol = false;
  int oude_waarde() override { return oud; }
  bool bewaar_oude_waarde(int w) override { return vol ? false : (oud = w, true); }
  uint32_t ip() override { return adres; }
  void bewaar_ip(uint32_t i) override { adres = i; }
};

int main() {
  const uint32_t IK = inet_addr("127.0.0.9");
  auto pauze = [](uint32_t ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms > 1000 ? 5 : ms / 10)); };
  const uint32_t MIN = 60000;
  auto maak = [&](NepOpslag &o, NepOmvormer &n) { return new solis::Batterij(o, pauze, n.poort, 300); };
  {  // uit: raakt niets aan
    NepOmvormer &n = *new NepOmvormer; NepOpslag o; auto &b = *maak(o, n);
    b.stap(false, true, IK, 0);
    CHECK(b.status == Status::UIT && n.schrijfacties == 0 && o.adres == 0);
  }
  {  // zoeken, vasthouden, terugzetten: precies 2 schrijfacties
    NepOmvormer &n = *new NepOmvormer; NepOpslag o; auto &b = *maak(o, n);
    b.stap(true, false, IK, 0);
    CHECK(b.status == Status::KLAAR && o.adres == inet_addr("127.0.0.77") && b.grens == 500 && b.soc == 60);
    CHECK(n.schrijfacties == 0 && n.verbindingen == 1);  // zoeken en uitlezen in één verbinding
    uint32_t t = 5000;
    b.stap(true, true, IK, t);
    CHECK(b.status == Status::VASTGEHOUDEN && n.grens == 0 && o.oud == 500);
    for (; t < 60 * MIN; t += 5000) b.stap(true, true, IK, t);
    CHECK(b.status == Status::VASTGEHOUDEN && n.schrijfacties == 1);
    n.vermogen = 900;
    for (; t < 70 * MIN; t += 5000) b.stap(true, true, IK, t);
    CHECK(b.status == Status::LEVERT_TOCH && n.schrijfacties == 1);
    b.stap(true, false, IK, t);
    CHECK(b.status == Status::KLAAR && n.grens == 500 && o.oud == -1 && n.schrijfacties == 2);
  }
  {  // schakelaar uit tijdens het laden: terugzetten
    NepOmvormer &n = *new NepOmvormer; NepOpslag o; auto &b = *maak(o, n);
    b.stap(true, true, IK, 0);
    CHECK(n.grens == 0);
    b.stap(false, true, IK, 5000);
    CHECK(n.grens == 500 && o.oud == -1);
    b.stap(false, true, IK, 10000);
    CHECK(b.status == Status::UIT);
  }
  {  // herstart tijdens het laden: de oude waarde overleeft en wordt teruggezet
    NepOmvormer &n = *new NepOmvormer; NepOpslag o;
    maak(o, n)->stap(true, true, IK, 0);
    CHECK(n.grens == 0 && o.oud == 500);
    auto &b = *maak(o, n);
    b.stap(true, true, IK, 0);
    CHECK(o.oud == 500 && n.schrijfacties == 1);
    b.stap(true, false, IK, 5000);
    CHECK(n.grens == 500 && o.oud == -1);
  }
  {  // omvormer negeert het: hoogstens 2 pogingen, en niets terug te schrijven
    NepOmvormer &n = *new NepOmvormer; n.negeert = true; NepOpslag o; auto &b = *maak(o, n);
    uint32_t t = 0;
    for (; t < 120 * MIN; t += 5000) b.stap(true, true, IK, t);
    CHECK(b.status == Status::SCHRIJVEN_MISLUKT && n.schrijfacties == 2);
    b.stap(true, false, IK, t);
    CHECK(b.status == Status::KLAAR && o.oud == -1 && n.schrijfacties == 2);
  }
  {  // stond al op 0: niet van ons
    NepOmvormer &n = *new NepOmvormer; n.grens = 0; NepOpslag o; auto &b = *maak(o, n);
    b.stap(true, true, IK, 0);
    CHECK(b.status == Status::STAAT_AL_OP_0 && o.oud == -1);
    b.stap(true, false, IK, 5000);
    CHECK(n.grens == 0 && n.schrijfacties == 0);
  }
  {  // flash vol: dan ook niet schrijven
    NepOmvormer &n = *new NepOmvormer; NepOpslag o; o.vol = true; auto &b = *maak(o, n);
    b.stap(true, true, IK, 0);
    CHECK(b.status == Status::SCHRIJVEN_MISLUKT && n.schrijfacties == 0);
  }
  {  // geen antwoord op de schrijfopdracht, maar ze kwam aan
    NepOmvormer &n = *new NepOmvormer; n.geen_antwoord_op_schrijven = true; NepOpslag o; auto &b = *maak(o, n);
    b.stap(true, true, IK, 0);
    CHECK(b.status == Status::VASTGEHOUDEN && n.grens == 0 && n.schrijfacties == 1);
  }
  {  // logger valt weg bij het einde van het laden: blijven proberen tot het lukt
    NepOmvormer &n = *new NepOmvormer; NepOpslag o; auto &b = *maak(o, n);
    b.stap(true, true, IK, 0);
    n.stil = true;
    uint32_t t = 5000;
    for (; t < 10 * MIN; t += 5000) b.stap(true, false, IK, t);
    CHECK(b.status == Status::TERUGZETTEN_MISLUKT && o.oud == 500 && n.grens == 0);
    n.stil = false;
    for (; t < 30 * MIN; t += 5000) b.stap(true, false, IK, t);
    CHECK(b.status == Status::KLAAR && n.grens == 500 && o.oud == -1);
  }
  {  // ander Modbus-toestel op poort 502: niet aanraken
    NepOmvormer &n = *new NepOmvormer; n.soc = 5000; NepOpslag o; auto &b = *maak(o, n);
    b.stap(true, true, IK, 0);
    CHECK(b.status == Status::NIET_GEVONDEN && n.schrijfacties == 0);
    CHECK(b.open_poorten >= 1 && strstr(b.verslag, ".77 geen batterijgegevens (1/5000)"));
  }
  {  // weigert een blok registers: stuk voor stuk lezen, op dezelfde verbinding
    NepOmvormer &n = *new NepOmvormer; n.geen_blok = true; n.vermogen = 90; NepOpslag o; auto &b = *maak(o, n);
    b.stap(true, false, IK, 0);
    CHECK(b.status == Status::KLAAR && b.soc == 60 && b.ontladen_w == 90 && n.verbindingen == 1);
  }
  {  // verbreekt de eerste verbinding: nog één keer proberen
    NepOmvormer &n = *new NepOmvormer; n.eerste_dicht = true; NepOpslag o; auto &b = *maak(o, n);
    b.stap(true, false, IK, 0);
    CHECK(b.status == Status::KLAAR && n.verbindingen == 2);
  }
  {  // blijft verbreken, of antwoordt vreemd: dat komt in het verslag
    NepOmvormer &n = *new NepOmvormer; n.stil = true; NepOpslag o; auto &b = *maak(o, n);
    b.stap(true, false, IK, 0);
    CHECK(b.status == Status::NIET_GEVONDEN && strstr(b.verslag, ".77 verbreekt de verbinding"));
    NepOmvormer &m = *new NepOmvormer; m.ander_nr = true; NepOpslag q; auto &c = *maak(q, m);
    c.stap(true, true, IK, 0);
    CHECK(c.status == Status::NIET_GEVONDEN && strstr(c.verslag, ".77 vreemd antwoord") && m.schrijfacties == 0);
    printf("%s | %s\n", b.verslag, c.verslag);
  }
  {  // laadpauze: elke minuut lezen wat de batterij levert, zonder te schrijven
    NepOmvormer &n = *new NepOmvormer; NepOpslag o; auto &b = *maak(o, n);
    b.volg = true;
    b.stap(true, false, IK, 0);
    n.vermogen = 1200;
    for (uint32_t t = 5000; t <= MIN; t += 5000) b.stap(true, false, IK, t);
    CHECK(b.ontladen_w == 1200 && b.gelezen_op == MIN && n.schrijfacties == 0);
  }
  printf(fouten ? "%d fouten\n" : "alles in orde\n", fouten);
  return fouten != 0;
}
