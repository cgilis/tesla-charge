# Tesla Scheduler P1

De [ESPHome Tesla BLE Scheduler](https://github.com/zygimantas/esphome-tesla-ble-scheduler)
met **P1-lastbeheer via een HomeWizard P1-meter**: het bordje houdt de afname van het
huis, de auto inbegrepen, onder een maximale piek in kW (capaciteitstarief).

## Wat het toevoegt

- **Max piek (kW):** instelbaar op de pagina van het bordje, kaart *P1 meter*.
- **HomeWizard zoeken:** het bordje vindt de P1-meter zelf op het netwerk (mDNS) en
  zoekt opnieuw als het IP verandert. Het IP kan ook met de hand.
- **Vangnet:** antwoordt de HomeWizard 30 s niet tijdens het laden, dan zakt de
  laadstroom naar 6 A.
- **Thuisbatterij vasthouden:** optioneel ontlaadt de thuisbatterij niet terwijl de auto laadt
  (Solis S6-EH3P10K2-H met datalogger S2-WL-ST, Modbus TCP). Zet Solis AI / Smart Strategy
  uit in de Solis-app.
- **Prijsgrenzen:** optioneel nooit laden boven een maximumprijs, en zonder planning automatisch laden onder een
  lage prijs. Een planning kiest altijd de goedkoopste uren. In € per kWh marktprijs, zoals in de grafiek: zonder btw, marge en nettarief.
- **Voeding:** gebruik een USB-adapter van 5 V en minstens 2 A met een korte kabel. Bij te weinig stroom mislukt een update; de
  pagina meldt dat dan.
- **Logboek:** wat het bordje de laatste week deed en waarom, te bekijken en te downloaden bij *Instellingen*. Zonder VIN,
  wifi of IP-adres, maar met laadtijden en verbruik: stuur het alleen naar wie je helpt.
- **Demo:** <https://cgilis.github.io/tesla-charge/>, met voorbeeldgegevens en zonder bordje. Ook te openen met *Eerst een
  demo bekijken* in de setup of *Demo bekijken* bij Instellingen; *Demo afsluiten* gaat terug naar het bordje.
- **Updates vanop afstand:** een nieuwe release verschijnt op de pagina als
  *Update available*.

Vereist: ESP32-S3 N16R8, HomeWizard P1-meter met **lokale API aan** in de app.

## Eerste installatie (USB)

1. Download `tesla-scheduler-p1.bin` uit de [laatste release](https://github.com/cgilis/tesla-charge/releases/latest).
2. Steek het bordje met de poort **COM** in een computer en open
   [web.esphome.io](https://web.esphome.io) in Chrome: Connect, Install, kies het bestand.
3. Geef de wifi in en volg de setup op `http://tesla.local`.
4. Zet de max piek in de kaart *P1 meter* (op 3 fasen minstens 5 kW: een Tesla laadt
   niet onder 3 A per fase, of 5 A op één fase). Vraagt het huis te veel, dan pauzeert het laden tot er weer ruimte is.

## Een nieuwe versie uitbrengen

Elke push naar `main` bouwt de firmware en publiceert ze als release; de bordjes tonen
dan *Update available*. Met de hand kan
ook: Actions -> **Release** -> Run workflow. Nieuwe versie van de originele scheduler:
pas `version` en `scheduler_versie` samen aan in `firmware.yaml`.

## Licentie

AGPL-3.0, zoals de originele scheduler.
