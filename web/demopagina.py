#!/usr/bin/env python3
"""De demo (https://cgilis.github.io/tesla-charge/) als één losse webpagina: python3 web/demopagina.py demo.html

Dezelfde bestanden als in de firmware (web/demo.js, de pagina van de scheduler, web/ui.js en de stijl), in één HTML-bestand.
Met --upstream <map> komt de pagina van de scheduler uit een lokale kopie in plaats van GitHub.
"""

import argparse
import json
import re
import urllib.request
from pathlib import Path

HIER = Path(__file__).resolve().parent
REPO = "https://github.com/cgilis/tesla-charge"
# Wat Instellingen in de demo aanbiedt, zoals GET /settings/options het geeft: alleen België
OPTIES = {
    "areas": {"BE": {"vat": 6, "zones": ["Europe/Brussels"], "currency": "EUR"}},
    "plans": [
        [f"be/fluvius-{naam.lower().replace(' ', '-')}", f"Fluvius {naam}"]
        for naam in ("Antwerpen", "Halle-Vilvoorde", "Imewo", "Kempen", "Limburg", "Midden-Vlaanderen", "West", "Zenne-Dijle")
    ],
}
OMSCHRIJVING = (
    "Demo van Tesla Charge: een laadregelaar die een Tesla laadt op de goedkoopste uren en het huis onder een maximale piek "
    "houdt. Bekijk uurprijzen en planning, start het laden, wijzig de laadlimiet en de piek. Alles met voorbeeldgegevens."
)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("uit")
    parser.add_argument("--upstream")
    args = parser.parse_args()
    versie = re.search(r"^  version: (v[0-9.]+)", (HIER.parent / "firmware.yaml").read_text(), re.M)[1]

    def upstream(naam):
        if args.upstream:
            return (Path(args.upstream) / naam).read_text()
        basis = "https://raw.githubusercontent.com/zygimantas/esphome-tesla-ble-scheduler"
        with urllib.request.urlopen(f"{basis}/{versie}/web/{naam}") as antwoord:
            return antwoord.read().decode()

    css = upstream("web_ui.css") + "\n" + (HIER / "ui.css").read_text()
    scripts = [
        f"window.p1Demopagina = {json.dumps({'opties': OPTIES}, ensure_ascii=False)};",
        (HIER / "demo.js").read_text(),
        upstream("web_ui.js"),
        (HIER / "ui.js").read_text().replace("__REPO_URL__", REPO),
    ]
    js = "\n".join(scripts).replace("</script", "<\\/script")
    Path(args.uit).write_text(
        '<!DOCTYPE html>\n<html lang="nl">\n<head>\n<meta charset="utf-8">\n<title>Tesla Charge demo</title>\n'
        f'<meta name="claude:search" content="{OMSCHRIJVING}">\n'
        '<meta name="viewport" content="width=device-width, initial-scale=1">\n'
        f"<style>\n{css}\n</style>\n</head>\n<body>\n<script>\n{js}\n</script>\n</body>\n</html>\n"
    )


if __name__ == "__main__":
    main()
