// Test piek.h: g++ -std=c++17 test/piek_test.cpp -o /tmp/p && /tmp/p
#include "../piek.h"

#include <cstdio>

using piek::Actie;
static int fouten = 0;
#define CHECK(x) do { if (!(x)) { fouten++; printf("FOUT regel %d: %s\n", __LINE__, #x); } } while (0)

int main() {
  constexpr uint32_t S = 1000;
  constexpr float PIEK = 5000, AUTO = 3450;
  for (uint32_t t0 : {0u, 0xFFFFFFFFu - 200 * S}) {  // ook als millis() overloopt
    piek::Laadpauze p;
    uint32_t t = t0;
    // niet op het minimum: nooit pauzeren
    for (int i = 0; i < 100; i++, t += 5 * S) CHECK(p.laadt(t, 9000, false, PIEK) == Actie::NIETS);
    // een waterkoker van een minuut: niet pauzeren
    for (int i = 0; i < 100; i++, t += 5 * S)
      CHECK(p.laadt(t, i >= 50 && i < 62 ? 5900 : 4000, true, PIEK) == Actie::NIETS);
    // een oven: na ruim 2 minuten pauzeren
    p.laadt(t, 0, false, PIEK);
    uint32_t begin = t;
    while (p.laadt(t, 6500, true, PIEK) == Actie::NIETS && t - begin < 1000 * S) t += 5 * S;
    CHECK(t - begin >= 120 * S && t - begin <= 150 * S);
    p.begin(t);
    // het huis vraagt nog te veel: blijven wachten, ook na de wachttijd
    begin = t;
    for (; t - begin < 1200 * S; t += 5 * S) CHECK(p.pauze(t, 3000, 0, AUTO, PIEK) == Actie::NIETS);
    // de batterij neemt het huis over: het net lijkt leeg, maar dat telt niet als ruimte
    for (int i = 0; i < 100; i++, t += 5 * S) CHECK(p.pauze(t, 0, 3000, AUTO, PIEK) == Actie::NIETS);
    // weer ruimte
    begin = t;
    while (p.pauze(t, 800, 0, AUTO, PIEK) == Actie::NIETS && t - begin < 1000 * S) t += 5 * S;
    CHECK(t - begin <= 150 * S);
    p.einde();
    CHECK(!p.bezig());
    // meteen ruimte: toch minstens 10 minuten pauze
    p.begin(t);
    begin = t;
    while (p.pauze(t, 500, 0, AUTO, PIEK) == Actie::NIETS && t - begin < 2000 * S) t += 5 * S;
    CHECK(t - begin >= 600 * S && t - begin <= 610 * S);
    // de meter valt weg: na de wachttijd verder laden
    p.begin(t);
    begin = t;
    while (p.wacht(t) == Actie::NIETS && t - begin < 2000 * S) t += 5 * S;
    CHECK(t - begin == 600 * S);
    // de meter valt pas laat weg: 5 minuten na de laatste meting
    p.begin(t);
    begin = t;
    for (; t - begin < 900 * S; t += 5 * S) CHECK(p.pauze(t, 4000, 0, AUTO, PIEK) == Actie::NIETS);
    while (p.wacht(t) == Actie::NIETS && t - begin < 3000 * S) t += 5 * S;
    CHECK(t - begin == 1195 * S);
    // een lage piek kan alleen met zonneoverschot
    p.begin(t);
    for (int i = 0; i < 200; i++, t += 5 * S) CHECK(p.pauze(t, 100, 0, AUTO, 3000) == Actie::NIETS);
    Actie a = Actie::NIETS;
    for (int i = 0; i < 40; i++, t += 5 * S) a = p.pauze(t, -1500, 0, AUTO, 3000);
    CHECK(a == Actie::HERVAT);
  }
  // Laadstroom met een nagebootste auto op 3 fasen. weigert_eerst: een waarde onder 5 A pas de tweede keer aannemen;
  // meldt_5: dan toch 5 A melden; nooit_lager: helemaal niet onder 5 A gaan.
  struct Auto {
    bool weigert_eerst, meldt_5, nooit_lager;
    int echt = 8, vorige = 0;
    void zet(int a) {
      echt = a >= 5 ? a : nooit_lager || (weigert_eerst && vorige != a) ? 5 : a;
      vorige = a;
    }
    int gemeld() const { return meldt_5 && echt < 5 ? 5 : echt; }
  };
  auto speel = [&](Auto auto_, float huis, float piek, int sec, int &commandos, int *pauze_na) {
    piek::Laadstroom l;
    piek::Laadpauze p;
    commandos = 0;
    for (int s = 0; s < sec; s += 5) {
      const uint32_t t = 0xFFFFFFFFu - 60000 + s * S;
      const float net = huis + auto_.echt * 690;
      const int a = l.kies(t, auto_.gemeld(), auto_.gemeld(), net, piek, 3);
      if (pauze_na && *pauze_na < 0 && p.laadt(t, net, l.op_minimum(), piek) == Actie::PAUZEER) *pauze_na = s;
      if (a) auto_.zet(a), commandos++;
    }
    return auto_.echt;
  };
  int n, na;
  for (bool eerst : {false, true})
    for (bool vijf : {false, true}) {
      // de thuisbatterij laadt (3,23 kW met het huis erbij), max piek 6 kW: traag verder laden, geen pauze
      na = -1;
      int a = speel({eerst, vijf, false}, 3230, 6000, 1800, n, &na);
      CHECK((a == 3 || a == 4) && 3230 + a * 690 <= 6000 && na == -1 && n <= 6);
      // daarna is er weer plaats
      CHECK(speel({eerst, vijf, false, 3}, 250, 6000, 600, n, nullptr) == 8);
      // te veel, ook voor 3 A: wel pauzeren
      na = -1;
      speel({eerst, vijf, false}, 4500, 6000, 600, n, &na);
      CHECK(na >= 140 && na <= 240);
    }
  // een auto die niet onder 5 A gaat: pauzeren zoals vroeger, zonder hem te bestoken
  na = -1;
  CHECK(speel({false, true, true}, 3230, 6000, 180, n, &na) == 5 && na >= 140 && na <= 180 && n <= 9);
  // op 1 fase blijft 5 A het minimum
  piek::Laadstroom een;
  CHECK(een.kies(0, 8, 8, 9000, 5000, 1) == 5);
  printf(fouten ? "%d fouten\n" : "alles in orde\n", fouten);
  return fouten != 0;
}
