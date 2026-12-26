// Max prijs en automatisch laden (patches/prijsgrenzen.patch), met de echte code van de scheduler. Bouwen vanuit de map met
// de gepatchte scheduler: zie de workflow.
#include "scheduler/charger.h"

#include <cmath>
#include <cstdio>
#include <vector>
using namespace esphome::scheduler;

static int fouten = 0;
#define CHECK(x) \
  do { \
    if (!(x)) { \
      fouten++; \
      std::printf("FOUT regel %d: %s (%s)\n", __LINE__, #x, w.d.status.c_str()); \
    } \
  } while (0)

// Een dag met een prijs per uur (in euro), zonder btw, marge of nettarief. Uur 0 = middernacht in Brussel (winter).
struct Wereld {
  static constexpr int64_t NUL = 1798066800;  // 2026-12-24 00:00 in Brussel
  Controller c;
  Settings s;
  CarState car;
  Decision d;
  float max = NAN, onder = NAN;
  int starts = 0;

  explicit Wereld(std::vector<float> uren, float soc = 40, bool prijzen = true) {
    s.battery_kwh = 75;
    s.charging_kw = 11;
    s.ready_by_minutes = 7 * 60;
    s.standard_offset = 3600;
    uren.resize(48, 0.30f);
    if (prijzen)
      for (int i = 0; i < 48 * 4; i++) c.prices.set(NUL + i * 900, uren[i / 4]);
    car.now = NUL;
    car.plugged = false;
    car.charging_state = "Disconnected";
    car.soc = soc;
    car.limit = 80;
    tik();
    car.plugged = true;
    car.charging_state = "Stopped";
    tik();
  }
  void tik() {
    c.set_price_limits(max, onder);
    d = c.tick(car, s);
    if (d.command == Command::START_CHARGING) car.charging_state = "Charging", starts++;
    if (d.command == Command::STOP_CHARGING) car.charging_state = "Stopped";
  }
  void tot(float uur) {
    while (car.now < NUL + static_cast<int64_t>(uur * 3600)) car.now += 30, tik();
  }
  bool laadt() const { return car.charging_state == "Charging"; }
};

int main() {
  const std::vector<float> nacht = {.30f, .20f, .10f, .25f, .22f, .28f, .35f};
  {  // zonder grenzen: zoals de scheduler zelf, alle goedkoopste uren tot 7 u
    Wereld w(nacht);
    w.tot(2.5f);
    CHECK(w.laadt());
    w.tot(4.5f);
    CHECK(w.laadt());
  }
  {  // max prijs: alleen de uren eronder, ook al raakt de auto niet vol
    Wereld w(nacht);
    w.max = .21f;
    w.tot(.5f);
    CHECK(!w.laadt());
    CHECK(w.c.schedule().windows.size() == 1 && w.c.schedule().dear_slots > 0);
    w.tot(1.5f);
    CHECK(w.laadt());
    w.tot(2.5f);
    CHECK(w.laadt());
    for (float u = 3.25f; u < 7; u += .5f) {
      w.tot(u);
      CHECK(!w.laadt());
    }
    CHECK(w.d.status == "Price above maximum" || w.d.status == "Waiting for prices");
  }
  {  // btw, marge en nettarief tellen niet mee voor de grenzen, en de pagina toont de marktprijs
    Wereld w(nacht);
    Tariff t;
    t.vat = .06f;
    t.margin = .15f;
    w.c.set_tariff(t);
    w.max = .21f;
    w.tot(1.5f);
    CHECK(w.laadt() && w.c.schedule().windows.size() == 1);
    const Window &v = w.c.schedule().windows[0];
    CHECK(v.market_price > .10f && v.market_price < .20f && std::fabs(v.avg_price - (v.market_price * 1.06f + .15f)) < 1e-4f);
    CHECK(w.c.market_at(w.car.now) == .20f);
    w.max = NAN;
    w.onder = .15f;
    w.c.stop_charging();
    w.tot(1.9f);
    CHECK(!w.laadt());
    w.tot(2.2f);
    CHECK(w.laadt() && w.c.auto_charging());
  }
  {  // precies de max prijs mag nog
    Wereld w(nacht);
    w.max = .20f;
    w.tot(1.5f);
    CHECK(w.laadt());
  }
  {  // alles te duur
    Wereld w(nacht);
    w.max = .05f;
    w.tot(6.5f);
    CHECK(w.starts == 0 && w.d.windows.find(';') == std::string::npos);
    w.c.charge_now();  // zelf kiezen gaat voor
    w.tik();
    CHECK(w.laadt());
  }
  {  // een auto die bij het insteken zelf begint, stopt boven de max prijs
    Wereld w(nacht);
    w.max = .15f;
    w.car.charging_state = "Charging";
    w.tot(.1f);
    CHECK(!w.laadt() && w.c.held_mode() == 0);
  }
  {  // geen prijzen: zonder max laadt de scheduler gewoon, met een max niet
    Wereld w({}, 40, false), v({}, 40, false);
    v.max = .25f;
    w.tot(1);
    v.tot(1);
    CHECK(w.laadt());
    CHECK(!v.laadt() && v.d.status == "Waiting for prices");
  }
  {  // batterijstand onbekend: ook dan de max prijs
    Wereld w(nacht, NAN);
    w.max = .21f;
    w.tot(.9f);
    CHECK(!w.laadt());
    w.tot(1.5f);
    CHECK(w.laadt());
    w.tot(3.2f);
    CHECK(!w.laadt());
  }
  {  // automatisch laden zonder planning, en vanzelf weer stoppen
    Wereld w(nacht);
    w.onder = .15f;
    w.c.stop_charging();
    w.tot(1.9f);
    CHECK(!w.laadt() && w.d.mode == "none");
    w.tot(2.1f);
    CHECK(w.laadt() && w.d.mode == "now" && w.c.auto_charging() && w.c.held_mode() == 2);
    w.tot(3.1f);
    CHECK(!w.laadt() && w.d.mode == "none" && w.c.held_mode() == 2 && w.starts == 1);
  }
  {  // een laadpaal die even stopt, maakt er geen "nu laden" van
    Wereld w(nacht);
    w.onder = .15f;
    w.c.stop_charging();
    w.tot(2.3f);
    w.car.charging_state = "Stopped";
    w.tik();
    w.car.charging_state = "Charging";
    w.tik();
    CHECK(w.c.held_mode() == 2);
    w.tot(3.1f);
    CHECK(!w.laadt());
  }
  {  // zelf stoppen geldt tot de lage prijs voorbij is; de volgende lage prijs telt weer
    Wereld w({.30f, .10f, .10f, .30f, .10f, .30f, .30f});
    w.onder = .15f;
    w.c.stop_charging();
    w.tot(1.5f);
    CHECK(w.laadt());
    w.c.stop_charging();
    w.tik();
    w.tot(2.9f);
    CHECK(!w.laadt());
    w.tot(4.2f);
    CHECK(w.laadt());
  }
  {  // met een planning tellen de goedkoopste uren, niet het eerste uur onder de grens
    Wereld w({.14f, .30f, .05f, .05f, .05f, .30f, .30f}, 55);
    w.tot(.2f);
    CHECK(!w.laadt());
    w.onder = .15f;
    w.tot(1.9f);
    CHECK(w.starts == 0);
    w.tot(2.2f);
    CHECK(w.laadt());
  }
  {  // een volle auto start niet, en de max prijs gaat voor op automatisch laden
    Wereld w(nacht, 80), v(nacht);
    w.onder = .50f;
    w.c.stop_charging();
    w.tot(3);
    CHECK(w.starts == 0);
    v.onder = .50f;
    v.max = .15f;
    v.c.stop_charging();
    v.tot(1.5f);
    CHECK(!v.laadt());
    v.tot(2.5f);
    CHECK(v.laadt());
  }
  {  // laadpauze tijdens automatisch laden: niet meteen herbeginnen, daarna wel
    Wereld w(nacht);
    w.onder = .15f;
    w.c.stop_charging();
    w.tot(2.2f);
    CHECK(w.laadt());
    w.c.suspend_auto(true);
    w.c.stop_charging();
    w.tot(2.4f);
    CHECK(!w.laadt() && w.c.held_mode() == 2);
    w.c.suspend_auto(false);
    w.c.restore_mode(2);
    w.c.reschedule();
    w.tik();
    w.tot(2.6f);
    CHECK(w.laadt());
  }
  {  // starten in de Tesla-app gaat voor, ook boven de max prijs
    Wereld w(nacht);
    w.max = .15f;
    w.tot(.5f);
    w.car.charging_state = "Charging";
    w.tot(1);
    CHECK(w.laadt() && w.c.held_mode() == 1);
  }
  std::printf(fouten ? "%d fout\n" : "prijsgrenzen in orde\n", fouten);
  return fouten != 0;
}
