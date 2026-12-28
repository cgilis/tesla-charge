#pragma once
// Pauzeren als het huis te veel verbruikt: een auto die al op zijn minimumstroom laadt, kan niet trager, dus dan moet
// hij stoppen om onder de max piek te blijven.
//
// Het capaciteitstarief rekent met het gemiddelde per kwartier, dus een korte uitschieter mag: er telt een gemiddelde
// van 2 minuten. Gewone C++ zonder ESPHome, zodat het op een computer te testen is (test/piek_test.cpp).

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <deque>
#include <utility>

namespace piek {

enum class Actie { NIETS, PAUZEER, HERVAT };

class Laadpauze {
 public:
  static constexpr uint32_t VENSTER = 120000;        // het gemiddelde dat telt
  static constexpr uint32_t INREGELEN = 30000;       // tijd die de auto krijgt om echt op zijn minimum te zitten
  static constexpr uint32_t MINSTENS = 600000;       // zo lang duurt een pauze zeker: niet blijven starten en stoppen
  static constexpr uint32_t ZONDER_METING = 300000;  // zo lang geen meting: verder laden, zoals zonder P1-meter
  static constexpr float MARGE_W = 100;

  bool bezig() const { return bezig_; }

  // Ook na een herstart van het bordje tijdens een pauze: de wachttijd begint dan opnieuw.
  void begin(uint32_t nu) {
    bezig_ = true;
    sinds_ = laatste_ = nu;
    wis_();
  }
  // De pauze is voorbij, of de bewoner koos zelf iets anders.
  void einde() {
    bezig_ = false;
    wis_();
  }

  // Tijdens het laden, bij elke meting. net_w: afname van het net (injectie negatief); op_minimum: trager kan niet.
  Actie laadt(uint32_t nu, float net_w, bool op_minimum, float piek_w) {
    if (bezig_) return Actie::NIETS;
    if (!op_minimum) {
      wis_();
      return Actie::NIETS;
    }
    if (!op_minimum_) {
      op_minimum_ = true;
      minimum_sinds_ = nu;
    }
    if (nu - minimum_sinds_ < INREGELEN) return Actie::NIETS;
    voeg_toe_(nu, net_w);
    return vol_() && gemiddelde_() > piek_w ? Actie::PAUZEER : Actie::NIETS;
  }

  // Tijdens een pauze, bij elke meting. batterij_w: wat de thuisbatterij levert en straks, vastgehouden, niet meer;
  // auto_w: wat de auto op zijn minimum vraagt.
  Actie pauze(uint32_t nu, float net_w, float batterij_w, float auto_w, float piek_w) {
    if (!bezig_) return Actie::NIETS;
    laatste_ = nu;
    voeg_toe_(nu, net_w + batterij_w);
    return nu - sinds_ >= MINSTENS && vol_() && gemiddelde_() + auto_w <= piek_w - MARGE_W ? Actie::HERVAT
                                                                                            : Actie::NIETS;
  }
  // Tijdens een pauze, ook zonder meting.
  Actie wacht(uint32_t nu) const {
    return bezig_ && nu - sinds_ >= MINSTENS && nu - laatste_ >= ZONDER_METING ? Actie::HERVAT : Actie::NIETS;
  }

 private:
  void wis_() {
    metingen_.clear();
    op_minimum_ = false;
  }
  void voeg_toe_(uint32_t nu, float w) {
    if (!metingen_.empty() && nu - metingen_.back().first > 30000) metingen_.clear();  // een gat: opnieuw beginnen
    metingen_.push_back({nu, w});
    while (metingen_.size() > 2 && nu - metingen_[1].first >= VENSTER) metingen_.pop_front();
  }
  bool vol_() const { return metingen_.back().first - metingen_.front().first >= VENSTER; }
  float gemiddelde_() const {
    float som = 0;
    for (auto &m : metingen_) som += m.second;
    return som / metingen_.size();
  }

  bool bezig_{false}, op_minimum_{false};
  uint32_t sinds_{0}, laatste_{0}, minimum_sinds_{0};
  std::deque<std::pair<uint32_t, float>> metingen_;
};

// Kiest de laadstroom van de auto (A per fase), zodat het huis onder de max piek blijft.
//
// De Tesla-app gaat niet onder 5 A, de auto wel. Twee eigenaardigheden: hij neemt een waarde onder 5 A vaak pas aan als ze
// een tweede keer gestuurd wordt, en meldt dan soms toch 5 A. Daarom telt onder 5 A wat er gevraagd is, niet wat hij meldt.
// Luistert hij niet, dan blijft de afname te hoog en volgt de laadpauze zoals anders.
class Laadstroom {
 public:
  static constexpr uint32_t HERHAAL = 5000;    // de tweede keer sturen
  static constexpr uint32_t OPNIEUW = 30000;   // en zo vaak nog eens, zolang de afname te hoog blijft
  static constexpr uint32_t OMHOOG = 30000;    // hoogstens zo vaak omhoog, met 2 A per keer
  static constexpr float MARGE_W = 100;
  static constexpr int MAX = 32;

  // Op 3 fasen 3 A (2,1 kW): nog lager gaat te veel verloren aan wat de auto zelf verbruikt. Op 1 fase is 5 A al laag.
  static int minimum(int fasen) { return fasen == 1 ? 5 : 3; }

  // Wat de auto nu vraagt. gemeld: de ingestelde stroom volgens de auto.
  int nu(int gemeld) const { return gevraagd_ > 0 && gevraagd_ < 5 && gemeld <= 5 ? gevraagd_ : gemeld; }

  // Bij elke meting tijdens het laden. stroom: de gemeten stroom volgens de auto. Geeft de te sturen stroom, of 0.
  int kies(uint32_t t, int gemeld, float stroom, float net_w, float piek_w, int fasen) {
    const int nu_a = nu(gemeld), min = minimum(fasen);
    if (nu_a != gemeld || nu_a < 5) stroom = nu_a;
    const auto past = [&](float w) {
      const int a = static_cast<int>(std::floor(stroom + (w - net_w) / (230.0f * fasen)));
      return a < min ? min : a > MAX ? MAX : a;
    };
    int doel = past(piek_w);
    if (doel > nu_a) doel = std::max(nu_a, past(piek_w - MARGE_W));  // omhoog met wat marge: niet blijven wisselen
    op_minimum_ = nu_a <= min && doel <= min;
    if (nu_a == gevraagd_ && nu_a < 5 && keer_ < 2) return herhaal_(t, nu_a, false);  // eerst de tweede keer sturen
    if (doel > nu_a) {
      if (t - verhoogd_op_ < OMHOOG) return herhaal_(t, nu_a, false);
      verhoogd_op_ = t;
      return stuur_(t, doel < nu_a + 2 ? doel : nu_a + 2);
    }
    if (doel < nu_a) return stuur_(t, doel);
    return herhaal_(t, nu_a, net_w > piek_w);
  }
  bool op_minimum() const { return op_minimum_; }

  // Een stroom die buiten kies() om gestuurd wordt; 0: de auto laadt niet meer.
  void gestuurd(uint32_t t, int a) {
    if (a > 0) stuur_(t, a);
    else gevraagd_ = keer_ = 0;
  }

 private:
  int stuur_(uint32_t t, int a) {
    keer_ = a == gevraagd_ ? keer_ + 1 : 1;
    gevraagd_ = a;
    gestuurd_op_ = t;
    return a;
  }
  int herhaal_(uint32_t t, int nu_a, bool te_hoog) {
    if (gevraagd_ == 0 || gevraagd_ >= 5 || nu_a != gevraagd_) return 0;
    const uint32_t geleden = t - gestuurd_op_;
    return (keer_ < 2 && geleden >= HERHAAL) || (te_hoog && geleden >= OPNIEUW) ? stuur_(t, gevraagd_) : 0;
  }

  int gevraagd_{0}, keer_{0};
  uint32_t gestuurd_op_{0}, verhoogd_op_{0};
  bool op_minimum_{false};
};

inline Laadstroom laadstroom;
inline Laadpauze laadpauze;  // die van het bordje; een ESPHome-global kan niet, die staat vóór de includes

}  // namespace piek
