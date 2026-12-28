#include "../logboek.h"

#include <cstdlib>

using namespace logboek;
static int fouten = 0;
#define CHECK(x) do { if (!(x)) { fouten++; std::printf("FOUT regel %d: %s\n", __LINE__, #x); } } while (0)

struct Flash : Opslag {
  std::map<int, std::string> b;
  int schrijven = 0;
  bool stuk = false;
  std::string lees(int i) override { return b.count(i) ? b[i] : ""; }
  bool schrijf(int i, const std::string &s) override {
    if (stuk) return false;
    schrijven++;
    b[i] = s;
    return true;
  }
};
static std::string alles(Logboek &l) {
  std::string s;
  l.lees([&](const std::string &d) { s += d; });
  return s;
}

int main() {
  CHECK(zonder_gegevens("op 192.168.0.158: 25.0 A") == "op [ip]: 25.0 A");
  CHECK(zonder_gegevens("4;10.0.0.7;64;0;25.0") == "4;[ip];64;0;25.0");
  CHECK(zonder_gegevens("auto 5YJ3E1EA6KF000000 weg\n") == "auto [vin] weg ");
  CHECK(zonder_gegevens("versie 7.0.1-p1.19 en 4.82 kW") == "versie 7.0.1-p1.19 en 4.82 kW");
  Flash f;
  {
    Logboek l;
    l.regel("+1s", "voor het begin");
    l.begin(&f);
    l.regel("a", "een");
    l.volg("b", "status", "laadt");
    l.volg("c", "status", "laadt");
    l.volg("d", "status", "");
    CHECK(alles(l) == "+1s voor het begin\na een\nb status: laadt\nd status: -\n");
    l.bewaar(1000);
    CHECK(f.schrijven == 0);
    l.bewaar(400000);
    l.bewaar(900000);
    CHECK(f.schrijven == 1);  // niets nieuws: niet opnieuw schrijven
  }
  {  // na een herstart loopt het door
    Logboek l;
    l.regel("+0s", "herstart");
    l.begin(&f);
    CHECK(alles(l).find("d status: -\n+0s herstart\n") != std::string::npos);
    // rond: de oudste blokken verdwijnen, de volgorde blijft
    for (int i = 0; i < 5000; i++) l.regel("t", "regel " + std::to_string(i) + " met wat tekst erachter");
    const std::string s = alles(l);
    CHECK(s.size() > (Logboek::BLOKKEN - 2) * 3700 && s.size() <= Logboek::BLOKKEN * Logboek::BLOK);
    CHECK(s.substr(s.size() - 40).find("regel 4999") != std::string::npos);
    int vorige = -1, fout = 0;
    for (size_t p = s.find("regel "); p != std::string::npos; p = s.find("regel ", p + 1)) {
      const int n = std::atoi(s.c_str() + p + 6);
      if (vorige >= 0 && n != vorige + 1) fout++;
      vorige = n;
    }
    CHECK(fout == 0);
    l.bewaar(0, true);
    Logboek m;
    m.begin(&f);
    CHECK(alles(m) == s);
  }
  {  // flash stuk: het logboek werkt nog, met alleen het laatste blok
    Flash g;
    g.stuk = true;
    Logboek l;
    l.begin(&g);
    for (int i = 0; i < 500; i++) l.regel("t", "regel " + std::to_string(i));
    CHECK(alles(l).find("regel 499") != std::string::npos);
  }
  {
    Logboek l;
    l.volg_traag(0, 60000, "a", "ble", "aan");
    l.volg_traag(60000, 60000, "b", "ble", "aan");
    l.volg_traag(70000, 60000, "c", "ble", "uit");
    l.volg_traag(90000, 60000, "d", "ble", "aan");
    l.volg_traag(200000, 60000, "e", "ble", "aan");
    CHECK(alles(l) == "b ble: aan\n");
  }
  {
    Kwartier k;
    CHECK(k.sluit() == "geen P1-meting");
    k.meting(0, 1000, 0);
    k.meting(30000, 5000, 8);
    k.meting(60000, 5000, 5);
    CHECK(k.sluit() == "net gem 3.00 kW, max 5.00 kW, auto 5-8 A");
    k.meting(90000, 0, 0);
    CHECK(k.sluit() == "net gem 5.00 kW, max 5.00 kW");
  }
  // update: gelukt, teruggezet door te weinig spanning (9), en een tweede poging die wel lukt
  CHECK(update_na_start(0, false, false, 1) == 0);
  CHECK(update_na_start(1, true, false, 3) == 1);
  CHECK(update_na_start(1, false, false, 3) == 0);
  CHECK(update_na_start(1, false, true, 9) == 109);
  CHECK(update_na_start(109, false, true, 3) == 109);  // een gewone herstart nadien
  CHECK(update_na_start(1, false, true, 4) == 104);    // opnieuw geprobeerd, nu een crash
  CHECK(update_na_start(109, false, false, 3) == 0);
  CHECK(update_na_start(0, false, true, 3) == 100);    // van voor deze versie: reden onbekend
  // meldingen van de logger
  melding(1000, "10:00:00", false, "\033[0;32m[I][solis:622]: Thuisbatterij: omvormer gevonden\033[0m");
  melding(2000, "10:00:01", false, "[I][solis:622]: Thuisbatterij: omvormer gevonden");
  melding(3000, "10:00:02", false, "[I][p1:700]: Afname 4.00 kW, laadstroom 5 -> 6 A");
  melding(4000, "10:00:03", true, "[W][p1:314]: Geen HomeWizard P1-meter gevonden op het netwerk");
  std::string alles;
  boek.lees([&](const std::string &d) { alles += d; });
  CHECK(alles == "10:00:00 > Thuisbatterij: omvormer gevonden\n10:00:03 ! Geen HomeWizard P1-meter gevonden op het netwerk\n");
  std::printf(fouten ? "%d fout\n" : "logboek in orde\n", fouten);
  return fouten != 0;
}
