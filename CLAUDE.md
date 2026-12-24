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
  max 2 A per 30 s, nooit onder 5 A (Tesla-minimum; op 3 fasen ~3,5 kW).
- HomeWizard: eigen FreeRTOS-taak leest `http://<ip>/api/v1/data` (lokale API v1, geen
  knop nodig) om de 5 s tijdens het laden, time-out 3 s. Niet via `http_request`, om de
  scheduler (ntfy, prijzen) niet te storen.
- IP: text "HomeWizard IP"; automatisch gezocht via mDNS `_hwenergy._tcp` met
  `product_type` HWE-P1, in een eigen taak. Opnieuw zoeken bij 30 s geen meting.
- Vangnet: 30 s geen meting tijdens het laden -> laadstroom naar 6 A.
- Pagina: `web/ui.js` en `web/ui.css` (nieuwe stijl, alles in het Nederlands, tandwiel
  rechtsboven, kaarten Piekbegrenzing en Uurprijzen, koffieknop weg). De workflow plakt ze
  achter upstream `web_ui.js`/`web_ui.css` (tag uit `version:`) tot `web/combined.*`, die via
  `js_include`/`css_include` in de firmware gaan (niet in git). Vertaling via MutationObserver
  op de Engelse teksten van upstream: na een upstream-update de teksten nakijken.
- Afrekening: switch "Afrekening per uur" (uit = per kwartier). Per uur zet het bordje elk
  volledig uur op het gemiddelde van zijn vier kwartierprijzen en plant opnieuw. Een switch en
  geen `select`: de ESPHome-component `select` botst met POSIX `select()` in de scheduler.
- Updates: `update` + `ota: http_request` op de manifest van deze repo; de pagina toont
  dan "Update available". Geen ondertekening (de originele scheduler doet dat wel).

## Gepland, nog niet gebouwd: Solis-batterij

Omvormer Solis S6-EH3P10K2-H, datalogger S2-WL-ST (op maat ingesteld, niet door de gebruiker).
Idee: toggle "Batterij vasthouden tijdens laden" via Modbus TCP op de logger (poort 502).
Eerst registers uitlezen en nagaan of de logger dan nog met SolisCloud verbonden blijft.
Alleen schrijven bij start en einde van het laden (EEPROM).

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
