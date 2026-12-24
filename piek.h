#pragma once
// Pauzeren als het huis te veel verbruikt: een auto die al op zijn minimumstroom laadt, kan niet trager, dus dan moet
// hij stoppen om onder de max piek te blijven.
//
// Het capaciteitstarief rekent met het gemiddelde per kwartier, dus een korte uitschieter mag: er telt een gemiddelde
// van 2 minuten. Gewone C++ zonder ESPHome, zodat het op een computer te testen is (test/piek_test.cpp).

#include <cmath>
#include <cstdint>
#include <deque>
#include <utility>

namespace piek {

enum class Actie { NIETS, PAUZEER, HERVAT };

class Laadpauze {
 public:
  static constexpr uint32_t VENSTER = 120000;        // het gemiddelde dat telt
  static constexpr uint32_t INREGELEN = 15000;       // tijd die de auto krijgt om echt op zijn minimum te zitten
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

inline Laadpauze laadpauze;  // die van het bordje; een ESPHome-global kan niet, die staat vóór de includes

}  // namespace piek
