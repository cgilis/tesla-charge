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
  printf(fouten ? "%d fouten\n" : "alles in orde\n", fouten);
  return fouten != 0;
}
