// ---------------------------------------------------------------------------------------------------------------------
// Demo: de pagina met voorbeeldgegevens, op https://cgilis.github.io/tesla-charge/ en niet op het bordje. Dit vervangt
// fetch() en EventSource door een bordje dat alleen in deze browser bestaat: geen echt bordje, auto of omvormer.
//
// web/demopagina.py plakt dit vóór web_ui.js van de scheduler in één losse webpagina; de workflow zet ze online bij elke
// release. De knoppen op het bordje openen ze met ?terug=<adres van het bordje>, waar "Demo afsluiten" naartoe gaat.
// ---------------------------------------------------------------------------------------------------------------------
(() => {
  const los = window.p1Demopagina; // { opties }
  document.documentElement.classList.add("p1-demo");
  window.confirm = () => true; // een ingebedde pagina mag geen vensters tonen

  // Alleen terug naar een bordje op het eigen netwerk, nooit naar een ander adres dat iemand in de link zet
  function terugAdres() {
    try {
      const u = new URL(new URLSearchParams(location.search).get("terug"));
      const lokaal = /^([a-z0-9-]+\.local|10(\.\d+){3}|192\.168(\.\d+){2}|172\.(1[6-9]|2\d|3[01])(\.\d+){2})$/;
      return u.protocol === "http:" && lokaal.test(u.hostname) ? `${u.origin}/` : null;
    } catch {
      return null;
    }
  }
  const terug = terugAdres();

  const UUR = 3600;
  const nu = () => Math.floor(Date.now() / 1000);
  const twee = (n) => String(n).padStart(2, "0");
  const klok = (s) => `${twee(new Date(s * 1000).getHours())}:${twee(new Date(s * 1000).getMinutes())}`;

  // Marktprijs in c/kWh per uur van de dag: 's nachts laag, 's middags zon, 's avonds duur.
  const DAG = [9.1, 8.4, 7.9, 7.6, 7.8, 8.9, 12.4, 15.8, 16.2, 12.7, 8.8, 5.9, 4.2, 3.6, 4.4, 7.1, 11.9, 17.6, 21.3, 20.4, 16.8, 13.5, 11.2, 10.1];
  const prijs = (s) => DAG[new Date(s * 1000).getHours()] + (new Date(s * 1000).getDate() % 3) * 0.6;
  const totaal = (s) => (prijs(s) + 1) * 1.06 + 11; // met marge, btw en nettarief, in cent
  const alles = (s) => (totaal(s) / 100).toFixed(3);

  const b = {
    batterij: 46, limiet: 80, klaarOm: "07:00:00", eenmalig: "2000-01-01 00:00:00", stand: "schedule", vensters: [],
    laadt: false, pauze: false, huis: 0.9, auto: 0, piek: 5, ip: "192.168.1.20", perUur: true, vast: true, start: Date.now(),
    maxAan: false, max: 30, autoAan: false, onder: 18, gestopt: false,
    besparing: "EUR;245000,4165,5390,6370;2650000,47700,60950,71550",
    instellingen:
      "market:\n  area: BE\n  margin: 0.01\n  vat: 0.06\ngrid:\n  plan: be/fluvius-imewo\n" +
      "tesla_battery_kwh: 75\ntesla_charging_kw: 11\ntesla_vin: 5YJ3E1EA6KF000000\ntimezone: Europe/Brussels\n",
  };

  const teDuur = (s) => b.maxAan && totaal(s) > b.max;
  const goedkoop = (s) => b.autoAan && totaal(s) < b.onder && !teDuur(s);
  const autoNu = () => b.stand === "none" && goedkoop(nu()) && !b.gestopt && b.batterij < b.limiet;

  // De goedkoopste uren tot Klaar om, aaneengesloten uren samen in één venster. Zoals het bordje: nooit boven de max prijs,
  // en uren onder de grens voor automatisch laden eerst.
  function plan() {
    const nodig = Math.ceil((((b.limiet - b.batterij) / 100) * 75) / 11);
    const eerste = nu() - (nu() % UUR) + UUR;
    const [u, m] = b.klaarOm.split(":").map(Number);
    const klaar = new Date();
    klaar.setHours(u, m, 0, 0);
    if (klaar <= Date.now()) klaar.setDate(klaar.getDate() + 1);
    let einde = klaar.getTime() / 1000;
    const eenmalig = new Date(b.eenmalig.replace(" ", "T")).getTime() / 1000;
    if (eenmalig > nu()) einde = eenmalig;
    const uren = [];
    for (let s = eerste; s + UUR <= einde; s += UUR) uren.push(s);
    if (nodig > 0 && !uren.length) uren.push(eerste);
    if (goedkoop(nu())) uren.unshift(eerste - UUR);
    const rang = (s) => (goedkoop(s) ? b.onder : totaal(s));
    const gekozen = uren.sort((x, y) => rang(x) - rang(y) || x - y).slice(0, Math.max(0, nodig)).filter((s) => !teDuur(s)).sort((x, y) => x - y);
    b.vensters = [];
    for (const s of gekozen) {
      const vorig = b.vensters.at(-1);
      if (vorig && vorig[1] === s) vorig[1] = s + UUR;
      else b.vensters.push([s, s + UUR]);
    }
  }

  // Zoals het bordje: te weinig ruimte voor de auto op zijn minimum is een laadpauze (hier zonder wachttijd)
  const AUTO_MIN = 3.45;

  function status() {
    if (b.pauze) return "No schedule";
    if (b.stand === "none") return b.laadt ? "Charging" : "No schedule";
    if (b.batterij >= b.limiet) return "Charged";
    if (b.laadt) return b.stand === "now" ? "Charging now" : "Charging";
    const volgende = b.vensters.find((v) => v[1] > nu());
    return volgende ? `Charges at ${klok(volgende[0])}` : b.maxAan ? "Price above maximum" : "Waiting";
  }

  // Alles wat het bordje meldt, met dezelfde namen als het echte
  function standen() {
    const h0 = nu() - (nu() % UUR);
    const overmorgen = new Date();
    overmorgen.setHours(48, 0, 0, 0);
    const reeks = [];
    for (let s = h0; s < overmorgen / 1000; s += UUR) reeks.push(prijs(s).toFixed(1));
    const bekend = reeks.map((_, i) => totaal(h0 + i * UUR));
    const grens = [Math.min(...bekend), Math.max(...bekend)];
    const gepland = b.stand === "schedule" && !b.pauze ? b.vensters.filter((v) => v[1] > nu()) : [];
    const lijst = {
      "text_sensor/Charging status": status(),
      "text_sensor/Laadpauze": b.pauze ? "1" : "0",
      "text_sensor/Charging mode": b.pauze ? "none" : autoNu() ? "now" : b.stand,
      "text_sensor/Charge windows": gepland.length ? `EUR;${gepland.map(([s, e]) => `${s},${e},${alles(s)}`).join(";")}` : "",
      "text_sensor/Price warning": "",
      "text_sensor/Prices until": String(overmorgen / 1000),
      "text_sensor/Savings": b.besparing,
      "text_sensor/Release": "demo",
      "text_sensor/Charging": b.laadt ? "Charging" : b.batterij >= b.limiet ? "Complete" : "Stopped",
      "text_sensor/Uurprijzen": `${h0};${reeks.join(",")}`,
      "text_sensor/Prijsgrenzen": [nu(), ...grens].map((x, i) => (i ? x : totaal(x)).toFixed(1)).join(";") + (autoNu() && b.laadt ? ";1" : ";0"),
      "text_sensor/Solis": b.vast ? `${b.laadt ? 4 : 3};192.168.1.40;64;0;${b.laadt ? "0.0" : "25.0"}` : "0;0.0.0.0;-1;0;-0.1",
      "sensor/WiFi Signal": [-58, "dBm"],
      "sensor/BLE Signal": [-62, "dBm"],
      "sensor/Uptime": [Math.round((Date.now() - b.start) / 1000), "s"],
      "sensor/Battery": [Math.floor(b.batterij), "%"],
      "sensor/Charger Power": [b.laadt ? Math.round(b.auto) : 0, "kW"],
      "sensor/Huis afname": [Number((b.huis + (b.laadt ? b.auto : 0)).toFixed(2)), "kW"],
      "number/Charging Limit": String(b.limiet),
      "number/Max piek": String(b.piek),
      "number/Max prijs": String(b.max),
      "number/Automatisch laden onder": String(b.onder),
      "text/HomeWizard IP": b.ip,
      "time/Ready by": b.klaarOm,
      "datetime/Ready by once": b.eenmalig,
      "binary_sensor/Asleep": false,
      "binary_sensor/Charger": true,
      "switch/Afrekening per uur": b.perUur,
      "switch/Batterij vasthouden": b.vast,
      "switch/Max prijs aan": b.maxAan,
      "switch/Automatisch laden": b.autoAan,
      "update/Firmware": "demo",
    };
    return Object.entries(lijst).map(([id, w]) => {
      if (Array.isArray(w)) return { id, value: w[0], state: w[0] === null ? "NA" : `${w[0]} ${w[1]}` };
      if (typeof w === "boolean") return { id, value: w, state: w ? "ON" : "OFF" };
      return { id, value: w, state: id === "update/Firmware" ? "NO UPDATE" : w };
    });
  }

  // Een voorbeeld van het logboek, van een nacht laden met een laadpauze
  function logboek() {
    const d = new Date(Date.now() - 24 * UUR * 1000);
    const dag = `${twee(d.getDate())}/${twee(d.getMonth() + 1)}`;
    const regels = [
      "22:41:05 Stekker: in",
      "22:41:05 Auto: Stopped",
      "22:41:10 Status: Charges at 23:00",
      `22:41:10 Planning: ${dag} 23:00-23:45 23.9c`,
      "22:45:00 Kwartier: net gem 0.61 kW, max 0.94 kW, batterij auto 46%, prijs 24.0 c",
      "23:00:05 > Start charging (Starting)",
      "23:00:25 Auto: Charging",
      "23:15:00 Kwartier: net gem 4.62 kW, max 4.98 kW, auto 5-6 A, batterij auto 47%, prijs 23.9 c",
      "23:21:35 > Afname 6.31 kW met de auto op 5 A: laadpauze",
      "23:21:35 Laadpauze: ja",
      "23:21:40 Auto: Stopped",
      "23:32:10 > Laadpauze voorbij: weer ruimte onder de max piek",
      "23:32:10 Laadpauze: nee",
      "23:32:30 Auto: Charging",
    ];
    return `Tesla Charge demo\n${regels.map((r) => `${dag} ${r}`).join("\n")}\n`;
  }

  // Een knop, schakelaar of veld van de pagina
  function doe(domein, naam, actie, waarde) {
    if (domein === "button") {
      if (naam === "Create schedule") {
        b.stand = "schedule";
        plan();
      } else if (naam === "Start charging now") b.stand = "now";
      else if (naam === "Stop charging" || naam === "Laadpauze stoppen") {
        b.gestopt = b.laadt || b.pauze; // zelf gestopt: pas bij de volgende lage prijs weer automatisch
        b.stand = "none";
      }
      else if (naam === "Reset savings") b.besparing = "EUR;0,0,0,0;0,0,0,0";
      else if (/^Restart/.test(naam)) b.start = Date.now();
    } else if (domein === "switch") {
      if (naam === "Afrekening per uur") b.perUur = actie === "turn_on";
      if (naam === "Batterij vasthouden") b.vast = actie === "turn_on";
      if (naam === "Max prijs aan") b.maxAan = actie === "turn_on";
      if (naam === "Automatisch laden") b.autoAan = actie === "turn_on";
    } else if (naam === "Charging Limit") b.limiet = Number(waarde);
    else if (naam === "Max piek") b.piek = Number(waarde);
    else if (naam === "Max prijs") b.max = Number(waarde);
    else if (naam === "Automatisch laden onder") b.onder = Number(waarde);
    else if (naam === "HomeWizard IP") b.ip = waarde || "192.168.1.20";
    else if (naam === "Ready by") b.klaarOm = waarde;
    else if (naam === "Ready by once") b.eenmalig = waarde;
    if (/prijs|Automatisch/.test(naam)) plan();
    tik(0);
  }

  // Het verloop: het huis verbruikt wat, de auto krijgt wat er onder de piek overblijft, de batterij loopt (versneld) vol.
  const stromen = new Set();
  function tik(stap = 1) {
    if (!goedkoop(nu())) b.gestopt = false;
    const inVenster = b.vensters.some(([s, e]) => s <= nu() && nu() < e);
    if (b.laadt && stap) b.batterij = Math.min(b.limiet, b.batterij + 0.2);
    const wil = b.batterij < b.limiet && (b.stand === "now" || autoNu() || (b.stand === "schedule" && inVenster));
    if (stap) b.huis = Math.min(1.4, Math.max(0.4, b.huis + (Math.random() - 0.5) * 0.5));
    b.pauze = wil && b.huis + AUTO_MIN > b.piek;
    b.laadt = wil && !b.pauze;
    b.auto = Math.min(11, Math.max(AUTO_MIN, b.piek - 0.1 - b.huis));
    for (const s of stromen) s.meld();
  }
  plan();
  tik(0);
  setInterval(tik, 3000);

  window.EventSource = class extends EventTarget {
    static CONNECTING = 0;
    static OPEN = 1;
    static CLOSED = 2;
    readyState = 0;
    gemeld = {};
    constructor() {
      super();
      setTimeout(() => {
        if (this.readyState === 2) return;
        this.readyState = 1;
        stromen.add(this);
        this.onopen?.();
        this.ping();
        this.klok = setInterval(() => this.ping(), 10000);
        this.meld();
      }, 50);
    }
    stuur(soort, data) {
      this.dispatchEvent(new MessageEvent(soort, { data: JSON.stringify(data) }));
    }
    ping() {
      this.stuur("ping", { title: "tesla", uptime: Math.floor((Date.now() - b.start) / 1000) });
    }
    meld() {
      for (const s of standen()) {
        const tekst = JSON.stringify(s);
        if (this.gemeld[s.id] === tekst) continue;
        this.gemeld[s.id] = tekst;
        this.stuur("state", s);
      }
    }
    close() {
      this.readyState = 2;
      clearInterval(this.klok);
      stromen.delete(this);
    }
  };

  window.fetch = async (wat, init = {}) => {
    const url = new URL(wat instanceof Request ? wat.url : wat, "http://demo");
    const pad = decodeURIComponent(url.pathname);
    if (url.host !== "demo" && url.origin !== location.origin) return new Response("{}"); // ook geen testmelding naar ntfy
    if (pad === "/settings/options") return Response.json(los.opties);
    if (pad === "/settings") {
      if ((init.method ?? "GET") === "GET") return new Response(b.instellingen);
      b.instellingen = init.body;
      return new Response("saved");
    }
    if (pad === "/logboek") return new Response(logboek());
    const [, domein, naam, actie] = pad.split("/");
    if (actie) {
      doe(domein, naam, actie, url.searchParams.get("value"));
      return new Response("");
    }
    const stand = standen().find((s) => s.id === `${domein}/${naam}`);
    return stand ? Response.json(stand) : new Response("", { status: 404 });
  };

  // De balk onderaan, altijd in beeld: het is een demo, en zo sluit je ze af.
  setTimeout(() => {
    const balk = document.createElement("div");
    balk.id = "p1-demo-bar";
    balk.setAttribute("role", "region");
    balk.setAttribute("aria-label", "Demo");
    balk.innerHTML = "<span><b>Demo</b> met voorbeeldgegevens</span>";
    if (terug) {
      const stop = document.createElement("button");
      stop.type = "button";
      stop.textContent = "Demo afsluiten";
      stop.addEventListener("click", () => location.assign(terug));
      balk.append(stop);
    }
    document.body.append(balk);
  });
})();
