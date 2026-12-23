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
- Pagina: `web/p1-card.js` voegt de kaart "P1 meter" toe boven Settings, verbergt de
  koffieknop en laat "what's new" naar deze repo wijzen. Gaat als base64 in `js_url`,
  want ESPHome zet `js_url` onbewerkt in een HTML-attribuut (aanhalingstekens braken het).
- Updates: `update` + `ota: http_request` op de manifest van deze repo; de pagina toont
  dan "Update available". Geen ondertekening (de originele scheduler doet dat wel).

## Valkuilen

- ESP-IDF vast op 5.5.6: de scheduler gebruikt tesla-ble v5.2.0, die niet compileert met
  ESP-IDF 6 (standaard sinds ESPHome 2026.12).
- Charge limit en Ready by zijn op de pagina vergrendeld zolang er een schema is: zo
  bedoeld door de scheduler (Delete schedule -> kiezen -> Create schedule).
- Geen OTA-sleutel in deze publieke repo: de workflow geeft een wegwerpsleutel mee.

## Release

Deze repo is privé. Elke push naar main bouwt de firmware en publiceert ze in de publieke
repo `cgilis/tesla-charge-releases` (secret `RELEASES_TOKEN`, fine-grained token met
Contents read/write op die repo). Versie: `<scheduler>-p1.<run_number>`. De bordjes halen
de manifest daar; een privé-repo kunnen ze niet lezen zonder sleutel in de firmware.
Nieuwe versie van de scheduler: `version` in `firmware.yaml` aanpassen.
