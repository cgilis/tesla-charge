# Context voor Claude

Eigen build van de [ESPHome Tesla BLE Scheduler](https://github.com/zygimantas/esphome-tesla-ble-scheduler)
(v7.0.1) met P1-lastbeheer, voor de installatie van een vriend van Stoffel.

## De installatie

- Bordje: ESP32-S3 N16R8, bij de auto, hostnaam `tesla.local`.
- Laadpaal zonder eigen lastbeheer; Tesla laadt op 3 fasen (3 x 400 V + N).
- Digitale meter (Siconia T211) met HomeWizard P1-meter; zonnepanelen (injectie).
- Dynamisch contract, Fluvius Imewo. De leverancier rekent per uur af; de scheduler
  rekent per kwartier. Bewust zo gelaten (klein verschil).

## Wat deze repo toevoegt (firmware.yaml)

- Max piek (kW), number "Max piek": het bordje houdt `active_power_w` (afname; injectie
  telt als 0) onder die piek door de laadstroom te regelen. Omlaag meteen, omhoog
  max 2 A per 30 s, nooit onder 3 A op 3 fasen (~2,1 kW) of 5 A op 1 fase. Onder 5 A stuurt
  `piek::Laadstroom` alles twee keer en telt wat er gevraagd is: de auto weigert de eerste keer vaak en meldt soms 5 A
  (vehicle-command #256, esphome-tesla-ble #77).
- Laadpauze (`piek.h`, test `test/piek_test.cpp`): zit de auto op zijn minimum en is het gemiddelde van 2 min nog boven de piek,
  dan stopt het laden via `controller().stop_charging()`; de oude stand (planning of nu laden) staat in
  `p1_pauze_mode` (flash) en komt terug met `restore_mode()`. Hervatten na minstens 10 min, als huis + thuisbatterij +
  auto op zijn minimum onder de piek past. Kiest de bewoner zelf iets, dan vervalt de pauze. 1 fase kan het bordje niet kiezen.
- Prijsgrenzen (`patches/prijsgrenzen.patch` op de scheduler, test `test/prijs_test.cpp`): numbers "Max prijs" en
  "Automatisch laden onder" (c/kWh marktprijs, zoals de grafiek en de vensters op de pagina; de planner zelf kiest op `total_price()`), elk met een schakelaar, standaard uit. Boven de
  max plant en laadt het bordje niet, ook niet zonder prijzen of batterijstand; Nu laden en een start in de Tesla-app gaan
  voor. De tweede grens telt alleen zonder planning (een planning neemt altijd de goedkoopste kwartieren): dan start en stopt het
  zelf (`held_mode()` blijft 2, de pagina krijgt stand "now"). Zelf stoppen geldt tot die lage prijs voorbij is. Tijdens een
  laadpauze staat dat stil (`suspend_auto`).
- Mislukte update: de bootloader zet de vorige versie terug als een nieuwe niet meteen een minuut blijft draaien, vaak door te
  weinig stroom (brownout). `update_na_start()` in `logboek.h` onthoudt de reden (NVS `p1_log`/`update`); text_sensor "Update
  mislukt", de kaart Update beschikbaar en het logboek tonen ze.
- De scheduler komt uit `upstream/` (niet in git): `git clone -b <version>` en `git -C upstream apply ../patches/*.patch`, zoals
  de workflow doet. Past de patch niet op een nieuwe versie, dan faalt de bouw.
- Meldingen van de ESPHome-logger opvangen: via `logger: on_message`. `add_log_callback()` uit een lambda reserveert geen plaats
  en wordt stil genegeerd als de lijst vol is.
- Logboek (`logboek.h`, test `test/logboek_test.cpp`): regels in 24 blokken in NVS (namespace `p1_log`), om de 5 min bewaard,
  goed voor ongeveer een week. `GET /logboek`; op de pagina bij Instellingen. Er staat in: herstart met reden, status, stand,
  planning, stekker, instellingen, laadpauze, verbindingen, meldingen van scheduler/p1/solis en per kwartier het gemiddelde
  net-verbruik. VIN en IP-adressen worden gefilterd. `on_boot` staat zonder priority: ESPHome voegt het samen met die van de
  scheduler (800, zet het VIN). Bij een vraag van de vriend: laat het logboek downloaden en doorsturen.
- HomeWizard: eigen FreeRTOS-taak leest `http://<ip>/api/v1/data` (lokale API v1, geen
  knop nodig) om de 5 s tijdens het laden, anders om de 30 s (alleen om te tonen), time-out 3 s. Niet via `http_request`, om de
  scheduler (ntfy, prijzen) niet te storen.
- IP: text "HomeWizard IP"; automatisch gezocht via mDNS `_hwenergy._tcp` met
  `product_type` HWE-P1, in een eigen taak. Opnieuw zoeken bij 30 s geen meting.
- Vangnet: 30 s geen meting tijdens het laden -> laadstroom naar 6 A.
- Pagina: `web/ui.js` en `web/ui.css` (nieuwe stijl, alles in het Nederlands, tandwiel
  rechtsboven, kaarten Piekbegrenzing en Uurprijzen, koffieknop weg). De workflow plakt ze
  achter upstream `web_ui.js`/`web_ui.css` (tag uit `version:`) tot `web/combined.*`, die via
  `js_include`/`css_include` in de firmware gaan (niet in git). Vertaling via MutationObserver
  op de Engelse teksten van upstream: na een upstream-update de teksten nakijken.
- Demo: https://cgilis.github.io/tesla-charge/ (branch `gh-pages`), niet op het bordje. `web/demopagina.py` maakt ze uit
  `web/demo.js` (nagebootst bordje), upstream en `web/ui.*`; de workflow zet ze bij elke release online. De knoppen op het
  bordje openen ze met `?terug=<adres>`. Alles wat op de pagina bijkomt, moet ook in de demo werken: nieuwe entiteiten in
  `standen()` zetten, knoppen in `doe()`.
- Afrekening: switch "Afrekening per uur" (uit = per kwartier). Per uur zet het bordje elk
  volledig uur op het gemiddelde van zijn vier kwartierprijzen en plant opnieuw. Een switch en
  geen `select`: de ESPHome-component `select` botst met POSIX `select()` in de scheduler.
- Updates: `update` + `ota: http_request` op de manifest van deze repo; de pagina toont
  dan "Update available". Geen ondertekening (de originele scheduler doet dat wel).

## Solis-batterij (solis.h, nog niet op de echte omvormer getest)

Omvormer Solis S6-EH3P10K2-H, datalogger S2-WL-ST: vast in de firmware, de gebruiker geeft niets in.
Switch "Batterij vasthouden" (standaard uit) zet tijdens het laden de max. ontlaadstroom
(holding 43118, 0,1 A) op 0 en daarna de oude waarde terug, via Modbus TCP poort 502.

- `get_ip_addresses()` geeft altijd 5 vakjes terug, de meeste leeg, en zonder IPv6 is `is_ip4()` ook voor een leeg vakje waar:
  altijd `is_set()` controleren. Tot p1.21 kreeg `stap()` daardoor adres 0 en zocht het bordje nooit.
- Datalogger zelf gezocht: het /24-netwerk op poort 502, en alleen als de batterijregisters
  (input 33135-33150) en 43118 kloppen. IP en oude waarde staan in NVS (namespace `p1_solis`).
- Alleen schrijven bij begin en einde van het laden (functie 6), oude waarde eerst in NVS,
  altijd teruglezen. Hoogstens 2 pogingen per laadbeurt.
- "Setup opnieuw starten" terwijl de batterij vastgehouden wordt, kan NVS wissen: dan is de oude waarde
  weg en moet ze in de Solis-app hersteld worden. De pagina meldt dan "stond al op 0 A".
- Bewust niet via 43110 (werkmodus) + 43024 (reserve-SOC) zoals evcc: SolisCloud overschreef die
  (evcc #35098). 43118 = 0 hield bij anderen wel (evcc #27675), op verwante modellen.
- SolisCloud: Solis AI / Smart Strategy / EMS moet volledig uit. Oude stickfirmware verliest de cloud
  tijdens Modbus; vanaf 100121cf / 100141xx gaan ze samen.
- Sluiten en meteen opnieuw verbinden kan poort 502 van de stick enkele minuten blokkeren (gemeld bij firmware
  1001318c): daarom één verbinding per klus, en bij fouten steeds langer wachten.
- Bij de vriend: firmware stick 100171b6 (Modbus daar nog niet nagekeken), batterij 191 V, BMS max 20 A ontladen,
  omvormer op Modbus-adres 1, in SolisCloud een label "SolisCloud Dispatch" (kan onze instelling overschrijven).
- Test: `g++ -std=c++17 -pthread test/solis_test.cpp -o /tmp/t && /tmp/t` (loopt ook in de workflow).
- In solis.h `poll()` uit `<sys/poll.h>` en `::socket()`: ESPHome heeft een eigen namespace `socket`.

## Valkuilen

- ESP-IDF vast op 5.5.6: de scheduler gebruikt tesla-ble v5.2.0, die niet compileert met
  ESP-IDF 6 (standaard sinds ESPHome 2026.12).
- Charge limit en Ready by zijn op de pagina vergrendeld zolang er een schema is: zo
  bedoeld door de scheduler (Delete schedule -> kiezen -> Create schedule).
- `http_request` buffers groter (rx 4096, tx 2048): anders faalt de updatecheck op de lange
  omleiding van GitHub met "HTTP_CLIENT: Out of buffer". Was het geval tot en met p1.3.
- Geen OTA-sleutel in deze publieke repo: de workflow geeft een wegwerpsleutel mee.

## Release

Publieke repo. Elke push naar main bouwt de firmware en publiceert ze als release van deze
repo (versie `<scheduler>-p1.<run_number>`); de bordjes halen de manifest van de laatste
release. Nieuwe versie van de scheduler: `version` (met v) en `scheduler_versie` (zonder v) in
`firmware.yaml` samen aanpassen. De projectversie op het bordje moet exact gelijk zijn aan
de versie in manifest.json, anders blijft het bordje altijd "Update available" tonen.
Logboek: `web_server.log: true`, dus via `http://tesla.local/events` te lezen.
