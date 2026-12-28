// ---------------------------------------------------------------------------------------------------------------------
// Tesla Scheduler P1: wat deze repo aan de pagina van de scheduler toevoegt. De workflow plakt dit na web_ui.js van de
// scheduler (zie .github/workflows/release.yml), dus het draait in de browser van de telefoon, niet op het bordje.
//
// - Nederlandse teksten: vertaalt de Engelse teksten van de scheduler terwijl de pagina ze tekent.
// - Kop: een tandwiel rechtsboven opent Instellingen; de koffieknop is weg.
// - Prijs per uur: een kaart met de marktprijs per uur, groen waar de auto laadt, paars waar het duur is.
// - Prijsgrenzen: nooit laden boven een prijs, automatisch laden onder een prijs zonder planning.
// - Piekbegrenzing: de HomeWizard-meting tegenover de max piek, en die piek wijzigen.
// - Thuisbatterij: vasthouden terwijl de auto laadt, met wat het bordje bij de omvormer ziet.
// - Demo (web/demo.js): een knop in de setup en in Instellingen.
// - Instellingen: Afrekening per kwartier of per uur, Opslaan naast Annuleren, Setup opnieuw starten apart.
// ---------------------------------------------------------------------------------------------------------------------
(() => {
  const REPO = "__REPO_URL__";
  // De demo staat online (web/demo.js); "Demo afsluiten" brengt je terug naar dit bordje
  const openDemo = () => location.assign(`https://cgilis.github.io/tesla-charge/?terug=${encodeURIComponent(location.origin)}`);
  const $id = (id) => document.getElementById(id);
  const ent = (domain, name) => `/${domain}/${encodeURIComponent(name)}`;
  const PIEK = ent("number", "Max piek");
  const AFNAME = ent("sensor", "Huis afname");
  const IP = ent("text", "HomeWizard IP");
  const ZOEK = ent("button", "Zoek HomeWizard");
  const PER_UUR = ent("switch", "Afrekening per uur");
  const UURPRIJZEN = ent("text_sensor", "Uurprijzen");
  const VENSTERS = ent("text_sensor", "Charge windows");
  const BATTERIJ = ent("switch", "Batterij vasthouden");
  const SOLIS = ent("text_sensor", "Solis");
  const GRENZEN = ent("text_sensor", "Prijsgrenzen");
  const LAADPAUZE = ent("text_sensor", "Laadpauze");
  const UPDATE_MISLUKT = ent("text_sensor", "Update mislukt");
  const PAUZE_STOPPEN = ent("button", "Laadpauze stoppen");
  const get = (url) => fetch(url).then((r) => r.json());
  const post = (url) =>
    fetch(url, { method: "POST", body: "" }).then((r) => {
      if (!r.ok) throw new Error(r.status);
    });
  const komma = (n, d) => n.toFixed(d).replace(".", ",");
  // Prijzen per kWh staan overal in euro, met 2 cijfers na de komma. Het bordje rekent zelf in cent.
  const euro = (n) => komma(Math.round(n * 100) / 100 || 0, 2);

  // --- Vertaling -------------------------------------------------------------------------------------------------
  const WOORDEN = {
    "Update available": "Update beschikbaar",
    Update: "Bijwerken",
    Later: "Later",
    "what's new": "wat is er nieuw",
    "is out, and the board runs": "is uit, en het bordje draait",
    ". The board downloads it and restarts, in about a minute.":
      ". Het bordje downloadt ze en herstart, in ongeveer een minuut.",
    Release: "Versie",
    "Connecting …": "Verbinden …",
    "No grid plan selected": "Geen netbeheerder gekozen",
    "You can select one in Settings, below.": "Kies er een bij Instellingen.",
    "Above warning price": "Boven de waarschuwingsprijs",
    "The car still charges: Delete schedule, below, stops it.":
      "De auto laadt toch: Planning verwijderen, hieronder, stopt dat.",
    Schedule: "Planning",
    "Charge limit": "Laadlimiet",
    "Ready by": "Klaar om",
    "Create schedule": "Planning maken",
    "Start charging now": "Nu laden",
    "Delete schedule": "Planning verwijderen",
    "Stop charging": "Laden stoppen",
    Savings: "Besparing",
    "Last 30 days": "Laatste 30 dagen",
    "Last 12 months": "Laatste 12 maanden",
    "Reset savings": "Besparing op nul zetten",
    Setup: "Instellen",
    "Setup: prices": "Prijzen",
    "Setup: your car": "Je auto",
    "Setup: charging key": "Laadsleutel",
    Choose: "Kies",
    "Not listed": "Staat er niet bij",
    "Looking for the car …": "Auto zoeken …",
    "Waiting for the car …": "Wachten op de auto …",
    "Try again": "Opnieuw proberen",
    "Create key": "Sleutel aanmaken",
    "17 letters and digits": "17 letters en cijfers",
    "QR code": "QR-code",
    "About the country or area": "Over het land of de zone",
    "About the grid plan": "Over de netbeheerder",
    "About the contract type": "Over het soort contract",
    "About the supplier's margin": "Over de marge van de leverancier",
    "About the supplier's part": "Over de prijs van de leverancier",
    "About the VIN": "Over het VIN",
    "About the battery": "Over de batterij",
    "About the charging power": "Over het laadvermogen",
    "About phone messages": "Over meldingen op je telefoon",
    "About the warning price": "Over de waarschuwingsprijs",
    "If your plan is a standard one that other customers have too,":
      "Is je tariefplan een standaardplan dat andere klanten ook hebben,",
    "ask for it": "vraag het aan",
    "add it yourself": "voeg het zelf toe",
    ", and choose it here once a release brings it. If not, create a custom plan in":
      ", en kies het hier zodra een nieuwe versie het meebrengt. Zo niet, maak dan een eigen plan in",
    "the plans' format": "het formaat van de plannen",
    "and upload it below, now or later.": "en laad het hieronder op, nu of later.",
    "No grid plans here yet. If your plan is a standard one that other customers have too,":
      "Hier nog geen netbeheerders. Is je tariefplan een standaardplan dat andere klanten ook hebben,",
    Austria: "Oostenrijk", Belgium: "België", Bulgaria: "Bulgarije", Croatia: "Kroatië", Czechia: "Tsjechië",
    Estonia: "Estland", Finland: "Finland", France: "Frankrijk", Germany: "Duitsland", Hungary: "Hongarije",
    Ireland: "Ierland", "Italy (north)": "Italië (noord)", Latvia: "Letland", Lithuania: "Litouwen",
    Luxembourg: "Luxemburg", Netherlands: "Nederland", Poland: "Polen", Portugal: "Portugal",
    Romania: "Roemenië", Slovakia: "Slowakije", Slovenia: "Slovenië", Spain: "Spanje", Switzerland: "Zwitserland",
    "Country / Area": "Land / zone",
    "Grid plan": "Netbeheerder",
    "My plan isn't listed": "Mijn netbeheerder staat er niet bij",
    "No grid plans here yet.": "Hier nog geen netbeheerders.",
    "Upload custom plan": "Eigen tariefplan opladen",
    "Reset custom plan": "Eigen tariefplan wissen",
    "Contract type": "Soort contract",
    "Dynamic (spot, exchange)": "Dynamisch (beursprijs)",
    "Fixed (or a monthly average)": "Vast (of maandgemiddelde)",
    "Supplier's margin": "Marge leverancier",
    "Supplier's part": "Deel leverancier",
    Continue: "Verder",
    "Continue here": "Hier verdergaan",
    "Or open": "Of open",
    "on your phone.": "op je telefoon.",
    VIN: "VIN",
    "Battery (kWh)": "Batterij (kWh)",
    "Charging power (kW)": "Laadvermogen (kW)",
    "I am in the car with my Tesla key card": "Ik zit in de auto met mijn Tesla-sleutelkaart",
    "Tap your key card on the console": "Tik met je sleutelkaart op de middenconsole",
    ", then confirm on the car's screen.": " en bevestig op het scherm van de auto.",
    "Create key": "Sleutel maken",
    OK: "OK",
    Settings: "Instellingen",
    "Ntfy topic": "Ntfy-onderwerp",
    "Warning price": "Waarschuwingsprijs",
    Uptime: "Actief sinds",
    Version: "Versie",
    Save: "Opslaan",
    "Send test message": "Testmelding sturen",
    "Pair key": "Sleutel opnieuw koppelen",
    "Restart board": "Bordje herstarten",
    "Restart setup": "Setup opnieuw starten",
    Cancel: "Annuleren",
    none: "geen",
    or: "of",
    // de status, van het bordje
    "Starting up": "Opstarten",
    "Waiting for car": "Wacht op de auto",
    "Checking the car": "Auto nakijken",
    "Not paired": "Niet gekoppeld",
    "Reading battery": "Batterij uitlezen",
    "Getting prices": "Prijzen ophalen",
    Unplugged: "Niet aangesloten",
    "Charging now": "Laadt nu",
    "No schedule": "Geen planning",
    "Charging (battery unknown)": "Laadt (batterij onbekend)",
    "Charging (no prices)": "Laadt (geen prijzen)",
    Charging: "Laadt",
    Charged: "Opgeladen",
    "Charger has no power": "Laadpaal heeft geen stroom",
    "Can't start charging": "Kan niet beginnen laden",
    Starting: "Begint te laden",
    "Waiting for prices": "Wacht op prijzen",
    Waiting: "Wacht",
    "Price above maximum": "Prijs boven je maximum",
    // meldingen onderaan
    "Charging now until you unplug": "Laadt nu tot je de stekker uittrekt",
    "Make or type a topic first": "Maak of typ eerst een onderwerp",
    "Schedule deleted": "Planning verwijderd",
    "Charging stopped": "Laden gestopt",
    "Savings reset": "Besparing op nul gezet",
    "Settings saved": "Instellingen opgeslagen",
    "Settings saved: the board restarts": "Instellingen opgeslagen: het bordje herstart",
    "The update didn't install. Try again later.": "De update is niet gelukt. Probeer later opnieuw.",
    "Test message sent": "Testmelding verstuurd",
    "New topic copied: paste it in the ntfy app": "Nieuw onderwerp gekopieerd: plak het in de ntfy-app",
    "New topic: copy it, then paste it in the ntfy app": "Nieuw onderwerp: kopieer het en plak het in de ntfy-app",
    // uitleg achter de vraagtekens
    "Phone messages come through the ntfy app. The button in the field makes a new topic and copies it: subscribe to it in the app by pasting it, and press Save. Anyone who knows the topic can read the messages.":
      "Meldingen op je telefoon komen via de ntfy-app. De knop in het veld maakt een nieuw onderwerp en kopieert het: abonneer je erop in de app door het te plakken, en druk op Opslaan. Wie het onderwerp kent, kan de meldingen lezen.",
    "A schedule that would average this much or more per kWh, with the grid fees, brings a warning here and in its phone message. The car still charges, unless you delete the schedule. Empty for no warning.":
      "Kost een planning gemiddeld zoveel of meer per kWh, met de nettarieven erbij, dan krijg je hier en op je telefoon een waarschuwing. De auto laadt toch, tenzij je de planning verwijdert. Leeg: geen waarschuwing.",
    "The battery's usable size tells the board how much to charge. A new board guesses it from the car's model: about 60 kWh for a standard range Model 3 or Y, 75 to 79 for a Long Range, 95 to 100 for a Model S or X.":
      "De bruikbare grootte van de batterij zegt het bordje hoeveel het moet laden. Een nieuw bordje schat ze op basis van het model: ongeveer 60 kWh voor een Model 3 of Y Standard Range, 75 tot 79 voor een Long Range, 95 tot 100 voor een Model S of X.",
    "The board needs your car's VIN to find it over Bluetooth and talk to it. It's on the car's screen under Controls → Software, and at the bottom of the Tesla app's home screen. It stays on the board.":
      "Het bordje heeft het VIN van je auto nodig om hem via Bluetooth te vinden. Je vindt het op het scherm van de auto onder Bediening → Software, en onderaan het startscherm van de Tesla-app. Het blijft op het bordje.",
    "What the Tesla app shows while the car charges at home, like 11 kW on three phases or 7.4 kW on one. With the battery's size, it tells the board how long charging takes.":
      "Wat de Tesla-app toont terwijl de auto thuis laadt, zoals 11 kW op drie fasen of 7,4 kW op één. Samen met de batterij weet het bordje zo hoe lang laden duurt.",
    "What your contract with the supplier says: Dynamic if its price follows the exchange or spot price by the hour, Fixed for a fixed price or one set by the month's average.":
      "Wat je contract met de leverancier zegt: Dynamisch als de prijs de beursprijs volgt, Vast voor een vaste prijs of een maandgemiddelde.",
    "What your supplier adds per kWh on top of the exchange price, as your contract says. It doesn't change when the car charges, only the costs the page shows.":
      "Wat je leverancier per kWh bovenop de beursprijs rekent, zoals in je contract staat. Het verandert niet wanneer de auto laadt, alleen de kosten die de pagina toont.",
    "Your supplier's own price per kWh, without the grid fees, as on its line of the bill. It doesn't change when the car charges, only the costs the page shows.":
      "De eigen prijs per kWh van je leverancier, zonder nettarieven, zoals op zijn lijn van de factuur. Het verandert niet wanneer de auto laadt, alleen de kosten die de pagina toont.",
    "Where you buy electricity: your country, or in Sweden, Norway and Denmark your price area, which your contract names. It sets the market prices, the VAT, the time zone and the grid plans to choose from.":
      "Waar je stroom koopt: je land, of in Zweden, Noorwegen en Denemarken je prijszone uit je contract. Dat bepaalt de marktprijzen, de btw, de tijdzone en de netbeheerders om uit te kiezen.",
    "Your grid operator's plan, the part of your bill for bringing the electricity, which your bill names: a plan, a package or a tariff group. Its hours make some times cheaper, and the board charges when the grid fee and the supplier's price together cost the least.":
      "Het tariefplan van je netbeheerder, het deel van je factuur voor het transport van de stroom. Daardoor zijn sommige uren goedkoper, en het bordje laadt wanneer nettarief en leveranciersprijs samen het minst kosten.",
    "The next steps are easier in the car. Scan this code with your phone, unplug the board from the computer, and plug it into a phone charger in the garage, or wherever the car charges. Then sit in the car with":
      "De volgende stappen gaan makkelijker in de auto. Scan deze code met je telefoon, trek het bordje uit de computer en steek het in een telefoonlader in de garage, of waar de auto laadt. Ga dan in de auto zitten met",
    "your Tesla key card": "je Tesla-sleutelkaart",
    "The board adds its own key to the car, like a phone key. It can only charge: it":
      "Het bordje voegt een eigen sleutel toe aan de auto, zoals een telefoonsleutel. Het kan alleen laden: het",
    "can't unlock or drive the car": "kan de auto niet openen of besturen",
    "The setup is done: the board charges when it's cheapest. To open this page like an app, add it to your home screen: on an iPhone, Share → Add to Home Screen; on Android, the browser's menu → Add to Home screen.":
      "De setup is klaar: het bordje laadt wanneer het het goedkoopst is. Om deze pagina als app te openen, zet je ze op je beginscherm: op een iPhone via Deel → Zet op beginscherm, op Android via het menu van de browser → Toevoegen aan startscherm.",
  };
  const DAGEN = { Mon: "ma", Tue: "di", Wed: "wo", Thu: "do", Fri: "vr", Sat: "za", Sun: "zo" };
  const DAGEN_LANG = {
    Monday: "maandag", Tuesday: "dinsdag", Wednesday: "woensdag", Thursday: "donderdag",
    Friday: "vrijdag", Saturday: "zaterdag", Sunday: "zondag", Today: "vandaag", Tomorrow: "morgen",
  };
  const dagen = (s) =>
    s.replace(/\b(Monday|Tuesday|Wednesday|Thursday|Friday|Saturday|Sunday|Today|Tomorrow)\b/g, (d) => DAGEN_LANG[d])
      .replace(/\b(Mon|Tue|Wed|Thu|Fri|Sat|Sun)\b/g, (d) => DAGEN[d]);
  const geld = (s) =>
    s.replace(/(-?\d+(?:\.\d+)?)[\u00a0 ]EUR\/kWh/g, (_, p) => `${euro(Number(p))}\u00a0€/kWh`)
      .replace(/(-?\d+)\.(\d{2})[\u00a0 ]EUR\b/g, "€\u00a0$1,$2");
  const eenheid = (e) =>
    e.replace("EUR with VAT per kWh", "€ incl. btw per kWh").replace(", without grid fees", ", zonder nettarieven");
  const PATRONEN = [
    [/^Supplier's margin \((.+)\)$/, (m) => `Marge leverancier (${eenheid(m[1])})`],
    [/^Supplier's part \((.+)\)$/, (m) => `Prijs leverancier (${eenheid(m[1])})`],
    [/^Warning price \((.+)\)$/, (m) => `Waarschuwingsprijs (${eenheid(m[1])})`],
    [/^From (\S+) to (\S+) (EUR.+)$/, (m) => `Van ${m[1].replace(".", ",")} tot ${m[2].replace(".", ",")} ${eenheid(m[3])}`],
    [/^A VIN has 17 letters and digits, and this one has (\d+)\.$/, (m) => `Een VIN heeft 17 letters en cijfers, dit heeft er ${m[1]}.`],
    [/^(Denmark|Norway|Sweden), (\w+)$/, (m) => `${{ Denmark: "Denemarken", Norway: "Noorwegen", Sweden: "Zweden" }[m[1]]}, ${m[2]}`],
    [/^(.+), digital meter$/, (m) => `${m[1]}, digitale meter`],
    [/^(.+), (one|two|three) rates?$/, (m) => `${m[1]}, ${{ one: "één tarief", two: "twee tarieven", three: "drie tarieven" }[m[2]]}`],
    [/^(.+?) ·\s([\d.]+)\skW$/, (m) => `${WOORDEN[m[1]] ?? m[1]} ·\u00a0${m[2].replace(".", ",")}\u00a0kW`],
    [/^Charges at (.+)$/, (m) => `Laadt om ${dagen(m[1])}`],
    [/^Schedule: (\d+)% by (.+)$/, (m) => `Planning: ${m[1]}% tegen ${dagen(m[2])}`],
    [/^Didn't work \(no answer\)\. Try again\.$/, () => "Lukte niet (geen antwoord). Probeer opnieuw."],
    [/^Didn't work \((.+)\)\. Try again\.$/, (m) => `Lukte niet (${m[1]}). Probeer opnieuw.`],
    [/^ntfy didn't take it \(HTTP (\d+)\)$/, (m) => `ntfy weigerde het (HTTP ${m[1]})`],
    [
      /^Compared with the day's average price: (\d+) kWh for (.+?) in the last (30 days|12 months)\. Compared with charging at once on plug-in: (.+?) saved\.$/,
      (m) =>
        `Tegenover de gemiddelde dagprijs: ${m[1]} kWh voor ${geld(m[2])} in de laatste ${m[3] === "30 days" ? "30 dagen" : "12 maanden"}. ` +
        `Tegenover meteen laden bij het insteken: ${geld(m[4])} bespaard.`,
    ],
  ];
  function vertaal(tekst) {
    const kern = tekst.trim();
    if (!kern) return tekst;
    let uit = WOORDEN[kern];
    if (uit === undefined)
      for (const [re, f] of PATRONEN) {
        const m = kern.match(re);
        if (m) {
          uit = f(m);
          break;
        }
      }
    if (uit === undefined) uit = geld(dagen(kern));
    return uit === kern ? tekst : tekst.replace(kern, uit);
  }
  const EIGEN = "#p1-card, #p1-prices, #p1-heading, .p1-seg, #p1-battery, #p1-limits, #p1-log";
  function vertaalKnoop(n) {
    if (n.nodeType === Node.TEXT_NODE) {
      const p = n.parentElement;
      if (!p || p.closest("script, style, textarea") || p.closest(EIGEN)) return;
      const t = vertaal(n.nodeValue);
      if (t !== n.nodeValue) n.nodeValue = t;
      return;
    }
    if (n.nodeType !== Node.ELEMENT_NODE || n.closest(EIGEN)) return;
    for (const attr of ["placeholder", "aria-label", "title"]) {
      const v = n.getAttribute(attr);
      if (v) {
        const t = vertaal(v);
        if (t !== v) n.setAttribute(attr, t);
      }
    }
    for (const c of n.childNodes) vertaalKnoop(c);
  }

  // --- Opbouw, zodra de pagina van de scheduler er staat -------------------------------------------------------
  const ICOON =
    '<svg width="20" height="20" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M4 6h10M18 6h2M4 12h4M12 12h8M4 18h12"></path><circle cx="16" cy="6" r="2"></circle><circle cx="10" cy="12" r="2"></circle><circle cx="18" cy="18" r="2"></circle></svg>';

  const STEKKER_SVG = (px) =>
    `<svg width="${px}" height="${px}" viewBox="0 0 24 24" fill="none" stroke="#a86e12" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M9 2v4M15 2v4"></path><path d="M7 6h10v4a5 5 0 0 1-10 0z"></path><path d="M12 15v2a3 3 0 0 0 3 3h3"></path></svg>`;

  function bouw() {
    const settings = $id("settings-card");
    const bar = document.querySelector("header.bar");
    if (!settings || !bar || $id("p1-card")) return false;
    document.documentElement.lang = "nl";

    // Kop: tandwiel naar Instellingen
    const knop = document.createElement("button");
    knop.id = "p1-settings-btn";
    knop.type = "button";
    knop.setAttribute("aria-label", "Instellingen");
    knop.innerHTML = ICOON;
    knop.addEventListener("click", () => {
      if (!settings.classList.contains("open")) settings.querySelector(".title").click();
      else settings.scrollIntoView({ behavior: "smooth" });
    });
    bar.appendChild(knop);
    // Ons logo linksboven: de stekker in amber, met de naam. Het logo van de scheduler verdwijnt (CSS).
    const merk = document.createElement("div");
    merk.id = "p1-brand";
    merk.innerHTML = `<span>${STEKKER_SVG(18)}</span><b>Tesla Charge</b>`;
    bar.prepend(merk);
    // Tijdens de setup toont de scheduler geen Instellingen: dan ook geen knop die niets doet.
    const toonKnop = () => {
      knop.hidden = settings.hidden || getComputedStyle(settings).display === "none";
    };
    new MutationObserver(toonKnop).observe(settings, { attributes: true, attributeFilter: ["hidden", "class", "style"] });
    toonKnop();

    // Titel boven de kaarten
    const main = document.querySelector("main");
    const kop = document.createElement("div");
    kop.id = "p1-heading";
    kop.innerHTML = "<h1>Laden</h1><p>Laadt wanneer stroom het goedkoopst is en houdt het huis onder de piek.</p>";
    main.prepend(kop);

    // Prijs per uur, na de status
    const prijzen = document.createElement("section");
    prijzen.id = "p1-prices";
    prijzen.className = "card";
    prijzen.hidden = true;
    prijzen.innerHTML =
      '<div class="title">Prijs per uur<span class="p1-legend"><span><i style="background:var(--green)"></i>laden</span><span><i style="background:var(--purple)"></i>duur</span></span></div>' +
      '<p class="p1-sub" id="p1-prices-sub">Marktprijs, zonder btw en kosten</p><div id="p1-bars"></div><div id="p1-axis"></div>';
    $id("status-card").after(prijzen);

    // Een update die mislukte: het bordje draait dan weer de vorige versie, en biedt de nieuwe opnieuw aan
    const mislukt = document.createElement("p");
    mislukt.id = "p1-update-fout";
    mislukt.className = "note fout";
    mislukt.setAttribute("role", "status");
    $id("update").before(mislukt);

    // Laadpauze: in plaats van de status van de scheduler, die dan "geen planning" zegt
    const pauze = document.createElement("div");
    pauze.id = "p1-pauze";
    pauze.setAttribute("role", "status");
    pauze.innerHTML =
      '<strong>Gepauzeerd</strong><p class="note">Het huis verbruikt te veel. De auto laadt vanzelf verder zodra er genoeg ruimte is onder de max piek.</p>' +
      '<button type="button" id="p1-pauze-stop">Niet meer hervatten</button>';
    $id("status-card").append(pauze);
    $id("p1-pauze-stop").addEventListener("click", () =>
      post(`${PAUZE_STOPPEN}/press`)
        .then(() => document.documentElement.classList.remove("p1-gepauzeerd"))
        .catch(() => {}),
    );

    // Piekbegrenzing, voor Instellingen
    const piek = document.createElement("section");
    piek.id = "p1-card";
    piek.className = "card";
    piek.innerHTML =
      '<div class="title">Piekbegrenzing</div>' +
      '<p class="p1-sub" id="p1-meter-sub">HomeWizard P1 zoeken …</p>' +
      '<div class="p1-tiles"><div class="p1-tile"><span>Nu van het net</span><strong id="p1-grid">–</strong> <small>kW</small></div>' +
      '<div class="p1-tile"><span>Max piek</span><strong id="p1-peak-now">–</strong> <small>kW</small></div></div>' +
      '<div class="p1-meter"><div id="p1-fill"></div></div>' +
      '<p class="note">Huis en auto samen blijven onder de piek. Verbruikt het huis meer, dan laadt de auto trager. Is dat niet genoeg, dan pauzeert hij. Op drie fasen laadt de auto minstens zo’n 2 kW: zet de piek daar ruim boven.</p>' +
      '<div id="p1-edit" hidden>' +
      '<label class="row"><span>Max piek (kW)</span><input id="p1-peak" inputmode="decimal" placeholder="5,0"></label>' +
      '<label class="row"><span>HomeWizard IP</span><input id="p1-ip" inputmode="decimal" placeholder="zoeken"></label>' +
      '<p class="note" id="p1-note"></p>' +
      '<button id="p1-save" class="primary">Opslaan</button><button id="p1-find">HomeWizard opnieuw zoeken</button></div>' +
      '<button id="p1-open">Piek wijzigen</button>';
    settings.before(piek);
    settings.before($id("savings-card")); // klein en onder de rest: niet zo belangrijk

    // Prijsgrenzen, voor Piekbegrenzing. Alles wordt meteen bewaard.
    const grenzen = document.createElement("section");
    grenzen.id = "p1-limits";
    grenzen.className = "card";
    const grensRij = (g) =>
      `<div class="row"><span id="p1-${g.id}-label">${g.label}</span><span class="p1-grens"><input id="p1-${g.id}" inputmode="text" autocomplete="off" aria-label="${g.label}, in euro per kWh"><small>€/kWh</small>` +
      `<button type="button" class="p1-switch" id="p1-${g.id}-switch" role="switch" aria-checked="false" aria-labelledby="p1-${g.id}-label"><i></i></button></span></div>` +
      `<p class="note">${g.uitleg}</p>`;
    grenzen.innerHTML =
      '<div class="title">Prijsgrenzen</div><p class="p1-sub" id="p1-limits-sub">Prijzen ophalen …</p>' +
      PRIJSGRENZEN.map(grensRij).join("") +
      '<p class="note" id="p1-limits-note" role="status"></p>' +
      '<p class="note">Dit zijn marktprijzen, zoals in de grafiek en de planning: zonder btw, marge en nettarief.</p>';
    piek.before(grenzen);
    for (const g of PRIJSGRENZEN) {
      $id(`p1-${g.id}-switch`).addEventListener("click", (e) =>
        bewaarGrens(g, e.currentTarget.getAttribute("aria-checked") !== "true"),
      );
      $id(`p1-${g.id}`).addEventListener("change", () => bewaarGrens(g));
    }

    // Instellingen: Afrekening na Soort contract
    const contract = $id("set-price")?.closest(".row");
    if (contract) {
      const rij = document.createElement("div");
      rij.className = "row";
      rij.innerHTML =
        '<span>Afrekening</span><div class="p1-seg" role="radiogroup" aria-label="Afrekening">' +
        '<button type="button" role="radio" data-optie="Per kwartier" aria-checked="false">Per kwartier</button>' +
        '<button type="button" role="radio" data-optie="Per uur" aria-checked="false">Per uur</button></div>';
      contract.after(rij);
      const uitleg = document.createElement("p");
      uitleg.className = "note";
      uitleg.id = "p1-afrekening-note";
      uitleg.textContent = "Zoals je leverancier afrekent. Per uur: de planning kiest de goedkoopste hele uren. Wordt meteen bewaard.";
      rij.after(uitleg);
      for (const b of rij.querySelectorAll("button"))
        b.addEventListener("click", async () => {
          try {
            await post(`${PER_UUR}/${b.dataset.optie === "Per uur" ? "turn_on" : "turn_off"}`);
            toonAfrekening(b.dataset.optie);
            laadPrijzen();
          } catch {
            uitleg.textContent = "Kon de afrekening niet bewaren. Probeer opnieuw.";
          }
        });
    }

    // Planning: Nu laden naast Planning verwijderen, zodat je niet eerst de planning moet wissen. Het bordje laadt dan
    // meteen, met dezelfde knop als de scheduler toont wanneer er geen planning is.
    const verwijderen = $id("delete-schedule");
    const duo = document.createElement("div");
    duo.id = "p1-plan-actions";
    const nuLaden = document.createElement("button");
    nuLaden.id = "p1-charge-now";
    nuLaden.type = "button";
    nuLaden.textContent = "Nu laden";
    nuLaden.addEventListener("click", () => $id("charge-now").click());
    verwijderen.before(duo);
    duo.append(nuLaden, verwijderen);

    // Instellingen: thuisbatterij. Omvormer en stick liggen vast in de firmware, hier alleen ter info.
    const batterij = document.createElement("div");
    batterij.id = "p1-battery";
    batterij.innerHTML =
      '<div class="p1-group">Thuisbatterij</div>' +
      '<div class="row"><span>Omvormer</span><span class="p1-vast">Solis S6-EH3P10K2-H<br>stick S2-WL-ST</span></div>' +
      '<div class="row"><span id="p1-battery-label">Batterij vasthouden tijdens laden</span>' +
      '<button type="button" id="p1-battery-switch" class="p1-switch" role="switch" aria-checked="false" aria-labelledby="p1-battery-label"><i></i></button></div>' +
      '<p class="note">De auto laadt dan van het net en de zon, niet uit de thuisbatterij. Wordt meteen bewaard.</p>' +
      '<p class="note" id="p1-battery-status" role="status"></p>';
    $id("save-settings").before(batterij);
    $id("p1-battery-switch").addEventListener("click", async (e) => {
      const aan = e.currentTarget.getAttribute("aria-checked") !== "true";
      try {
        await post(`${BATTERIJ}/${aan ? "turn_on" : "turn_off"}`);
        await laadBatterij();
      } catch {
        $id("p1-battery-status").textContent = "Kon dit niet bewaren. Probeer opnieuw.";
      }
    });

    // Instellingen: Opslaan naast Annuleren, Setup opnieuw starten apart
    const opslaan = $id("save-settings");
    const annuleren = $id("cancel-settings");
    const acties = document.createElement("div");
    acties.id = "p1-actions";
    opslaan.before(acties);
    acties.append(opslaan, annuleren);
    const bordje = document.createElement("div");
    bordje.className = "p1-group";
    bordje.textContent = "Bordje";
    $id("pair-key").before(bordje);
    const demo = document.createElement("button");
    demo.id = "p1-demo-open";
    demo.type = "button";
    demo.textContent = "Demo bekijken";
    demo.addEventListener("click", openDemo);
    $id("pair-key").before(demo);
    // Logboek: bekijken, of als bestand opslaan om door te sturen
    const log = document.createElement("div");
    log.id = "p1-log";
    log.innerHTML =
      '<div class="p1-group">Logboek</div><p class="note">Wat het bordje deed en waarom, van ongeveer de laatste week. Is er iets misgegaan? Download het en stuur het door. Er staat in wanneer de auto laadde en hoeveel stroom het huis verbruikte, maar geen VIN, wifi of IP-adres.</p>' +
      '<pre id="p1-log-tekst" tabindex="0" aria-label="Logboek" hidden></pre><p class="note fout" id="p1-log-fout" role="status"></p>' +
      '<button type="button" id="p1-log-save">Logboek downloaden</button><button type="button" id="p1-log-open">Logboek bekijken</button>';
    $id("pair-key").before(log);
    const haalLogboek = async () => {
      $id("p1-log-fout").textContent = "";
      const r = await fetch("/logboek");
      if (!r.ok) throw new Error(r.status);
      return r.text();
    };
    const logFout = () => void ($id("p1-log-fout").textContent = "Kon het logboek niet ophalen. Probeer opnieuw.");
    $id("p1-log-open").addEventListener("click", async () => {
      const pre = $id("p1-log-tekst");
      try {
        if (pre.hidden) pre.textContent = (await haalLogboek()).trimEnd().split("\n").slice(-200).join("\n");
        pre.hidden = !pre.hidden;
        $id("p1-log-open").textContent = pre.hidden ? "Logboek bekijken" : "Logboek sluiten";
        pre.scrollTop = pre.scrollHeight; // het nieuwste staat onderaan
      } catch {
        logFout();
      }
    });
    $id("p1-log-save").addEventListener("click", async () => {
      try {
        const url = URL.createObjectURL(new Blob([await haalLogboek()], { type: "text/plain;charset=utf-8" }));
        const a = document.createElement("a");
        const d = new Date();
        a.href = url;
        a.download = `tesla-charge-logboek-${d.getFullYear()}-${String(d.getMonth() + 1).padStart(2, "0")}-${String(d.getDate()).padStart(2, "0")}.txt`;
        a.click();
        setTimeout(() => URL.revokeObjectURL(url), 60000);
      } catch {
        logFout();
      }
    });
    const gevaar = document.createElement("div");
    gevaar.id = "p1-danger";
    gevaar.innerHTML =
      '<div class="p1-group">Opgelet</div><p class="note">Wist alle instellingen en de sleutel van de auto. Je begint de setup opnieuw.</p>';
    gevaar.append($id("restart-setup"));
    settings.querySelector(".body").append(gevaar);

    // Piekbegrenzing: wijzigen
    const edit = $id("p1-edit");
    $id("p1-open").addEventListener("click", () => {
      edit.hidden = !edit.hidden;
      $id("p1-open").textContent = edit.hidden ? "Piek wijzigen" : "Sluiten";
      laadPiek(true);
    });
    $id("p1-save").addEventListener("click", async () => {
      const n = $id("p1-note");
      const v = parseFloat(String($id("p1-peak").value).replace(",", "."));
      const a = String($id("p1-ip").value).trim();
      if (!(v >= 2.5 && v <= 25)) return void (n.textContent = "Kies een piek tussen 2,5 en 25 kW.");
      if (a && !/^\d{1,3}(\.\d{1,3}){3}$/.test(a)) return void (n.textContent = "Een IP-adres ziet eruit als 192.168.1.50.");
      try {
        await post(`${PIEK}/set?value=${v}`);
        await post(`${IP}/set?value=${encodeURIComponent(a)}`);
        n.textContent = "Opgeslagen.";
        laadPiek(true);
      } catch {
        n.textContent = "Kon niet opslaan. Probeer opnieuw.";
      }
    });
    $id("p1-find").addEventListener("click", async () => {
      const n = $id("p1-note");
      n.textContent = "Het netwerk doorzoeken …";
      try {
        await post(`${ZOEK}/press`);
        setTimeout(() => {
          laadPiek(true);
          n.textContent = "";
        }, 6000);
      } catch {
        n.textContent = "Kon niet zoeken. Probeer opnieuw.";
      }
    });

    vertaalKnoop(document.body);
    new MutationObserver((lijst) => {
      for (const m of lijst) {
        if (m.type === "characterData") vertaalKnoop(m.target);
        for (const n of m.addedNodes) vertaalKnoop(n);
        if (m.type === "attributes") vertaalKnoop(m.target);
      }
      for (const a of document.querySelectorAll('#update-card a[href*="/releases"]')) a.href = `${REPO}/releases`;
    }).observe(document.body, {
      subtree: true,
      childList: true,
      characterData: true,
      attributes: true,
      attributeFilter: ["placeholder", "aria-label", "title"],
    });

    laadPiek(true);
    laadPrijzen();
    laadAfrekening();
    laadBatterij().catch(() => {});
    setInterval(() => laadBatterij().catch(() => {}), 10000);
    setInterval(() => laadPiek(false), 10000);
    laadGrenzen(true);
    setInterval(() => laadGrenzen(false), 10000);
    laadPauze();
    laadUpdateFout();
    setInterval(laadUpdateFout, 30000);
    setInterval(laadPauze, 5000);
    setInterval(laadPrijzen, 60000);
    return true;
  }

  // --- Gegevens ------------------------------------------------------------------------------------------------
  function toonAfrekening(optie) {
    for (const b of document.querySelectorAll(".p1-seg button"))
      b.setAttribute("aria-checked", String(b.dataset.optie === optie));
    const sub = $id("p1-prices-sub");
    if (sub) sub.textContent = optie === "Per uur" ? "Marktprijs per uur, zonder btw en kosten" : "Marktprijs, uurgemiddelde van de kwartieren, zonder btw en kosten";
  }
  const laadAfrekening = () =>
    get(PER_UUR).then((j) => toonAfrekening(j.value === true || j.state === "ON" ? "Per uur" : "Per kwartier")).catch(() => {});

  // De status van de Solis, in de volgorde van enum Status in solis.h
  async function laadBatterij() {
    const [s, t] = await Promise.all([get(BATTERIJ), get(SOLIS)]);
    const aan = s.value === true || s.state === "ON";
    const [status, ip, soc, watt, ampere, open] = String(t.value || "0").split(";");
    const stand = `batterij ${soc}%, mag ${komma(Number(ampere), 1)} A ontladen`;
    const TEKST = [
      aan ? "Nog niet nagekeken. Na een herstart duurt dat enkele minuten." : "",
      "De omvormer zoeken op het netwerk …",
      Number(open) > 0
        ? "Omvormer niet gevonden. Er is wel een toestel met Modbus TCP, maar het antwoordt niet zoals een Solis. Wat het wel antwoordt, staat in het logboek."
        : "Omvormer niet gevonden: geen enkel toestel op dit netwerk staat open voor Modbus TCP. Zet dat aan op de stick, en hang die op hetzelfde netwerk als het bordje.",
      `Omvormer gevonden op ${ip}: ${stand}.`,
      `De batterij wordt nu vastgehouden (${soc}%).`,
      `Opgelet: de ontlaadstroom staat op 0, maar de batterij levert nog ${watt} W. Staat Solis AI of Smart Strategy uit in de Solis-app?`,
      "De ontlaadstroom stond al op 0 A in de omvormer. Het bordje laat dat zo: zet ze zelf juist in de Solis-app.",
      "De omvormer nam het niet aan: de batterij wordt niet vastgehouden. Zet Solis AI of Smart Strategy uit in de Solis-app.",
      "Opgelet: de ontlaadstroom is nog niet teruggezet. Het bordje blijft proberen.",
    ];
    $id("p1-battery-switch").setAttribute("aria-checked", String(aan));
    const p = $id("p1-battery-status");
    p.textContent = TEKST[Number(status)] ?? "";
    p.classList.toggle("fout", [2, 5, 6, 7, 8].includes(Number(status)));
  }

  // --- Prijsgrenzen --------------------------------------------------------------------------------------------
  const PRIJSGRENZEN = [
    {
      id: "max", label: "Nooit laden boven", getal: ent("number", "Max prijs"), schakel: ent("switch", "Max prijs aan"),
      uitleg: "Is het tot Klaar om te duur, dan raakt de auto misschien niet vol. Kies je zelf Nu laden, dan laadt hij wel.",
    },
    {
      id: "auto", label: "Automatisch laden onder", getal: ent("number", "Automatisch laden onder"), schakel: ent("switch", "Automatisch laden"),
      uitleg: "Zonder planning, tot aan de laadlimiet. Stopt vanzelf als de prijs weer stijgt. Met een planning kiest het bordje de goedkoopste uren.",
    },
  ];
  const leesPrijs = (g) => {
    const t = $id(`p1-${g.id}`).value.trim().replace(",", ".");
    return /^-?\d+(\.\d+)?$/.test(t) ? Math.round(Number(t) * 100) : NaN;
  };
  const staatAan = (g) => $id(`p1-${g.id}-switch`).getAttribute("aria-checked") === "true";

  async function bewaarGrens(g, aan = staatAan(g)) {
    const p = $id("p1-limits-note");
    const fout = (tekst) => {
      p.textContent = tekst;
      p.classList.add("fout");
    };
    const [max, auto] = PRIJSGRENZEN;
    const v = leesPrijs(g);
    if (!(v >= -50 && v <= 100)) return fout("Kies een prijs tussen -0,50 en 1,00 €/kWh.");
    const ander = g === max ? auto : max;
    if (aan && staatAan(ander) && !(leesPrijs(auto) < leesPrijs(max)))
      return fout("Niet bewaard: ‘automatisch laden onder’ moet lager zijn dan ‘nooit laden boven’.");
    try {
      await post(`${g.getal}/set?value=${v}`);
      await post(`${g.schakel}/${aan ? "turn_on" : "turn_off"}`);
      p.textContent = "Bewaard.";
      p.classList.remove("fout");
      await laadGrenzen(true);
    } catch {
      fout("Kon dit niet bewaren. Probeer opnieuw.");
    }
  }

  async function laadGrenzen(velden) {
    try {
      if (velden)
        for (const g of PRIJSGRENZEN) {
          const [n, s] = await Promise.all([get(g.getal), get(g.schakel)]);
          $id(`p1-${g.id}`).value = euro(parseFloat(n.value) / 100);
          $id(`p1-${g.id}-switch`).setAttribute("aria-checked", String(s.value === true || s.state === "ON"));
        }
      const [nu, laag, hoog, bezig] = String((await get(GRENZEN)).value || "").split(";").map(Number);
      $id("p1-limits-sub").textContent =
        laag === undefined
          ? "Nog geen prijzen"
          : `Nu ${euro(nu / 100)} €/kWh · tot nu bekend: ${euro(laag / 100)} tot ${euro(hoog / 100)}${bezig ? " · laadt nu automatisch" : ""}`;
    } catch {}
  }

  const laadUpdateFout = () =>
    get(UPDATE_MISLUKT)
      .then((j) => {
        const reden = String(j.value ?? "");
        $id("p1-update-fout").textContent = !/^\d+$/.test(reden)
          ? ""
          : reden === "9"
            ? "De vorige poging is mislukt: het bordje kreeg te weinig stroom. Gebruik een andere USB-adapter (5 V, minstens 2 A) en een korte kabel, en probeer opnieuw."
            : "De vorige poging is mislukt. Het bordje draait weer op de oude versie. Probeer opnieuw, en download het logboek als het niet lukt.";
      })
      .catch(() => {});

  const laadPauze = () =>
    get(LAADPAUZE)
      .then((j) => document.documentElement.classList.toggle("p1-gepauzeerd", String(j.value) === "1"))
      .catch(() => {});

  async function laadPiek(velden) {
    try {
      const [p, a, ip] = await Promise.all([get(PIEK), get(AFNAME), get(IP)]);
      const piek = parseFloat(p.value);
      const afname = parseFloat(a.value);
      $id("p1-peak-now").textContent = isNaN(piek) ? "–" : komma(piek, 1);
      $id("p1-grid").textContent = isNaN(afname) ? "–" : komma(afname, 2);
      $id("p1-fill").style.width = isNaN(afname) || isNaN(piek) ? "0" : `${Math.min(100, (afname / piek) * 100)}%`;
      $id("p1-meter-sub").textContent = ip.value
        ? `HomeWizard P1 op ${ip.value}${isNaN(afname) ? " · nog geen meting" : ""}`
        : "HomeWizard P1 niet gevonden: zet de lokale API aan in de HomeWizard-app";
      if (velden) {
        $id("p1-peak").value = isNaN(piek) ? "" : komma(piek, 1);
        $id("p1-ip").value = ip.value || "";
      }
    } catch {}
  }

  async function laadPrijzen() {
    const kaart = $id("p1-prices");
    try {
      const [u, w] = await Promise.all([get(UURPRIJZEN), get(VENSTERS).catch(() => ({ value: "" }))]);
      const [start, reeks] = String(u.value || "").split(";");
      const prijzen = (reeks || "").split(",").map((x) => (x === "" ? NaN : Number(x)));
      if (!start || prijzen.filter((x) => !isNaN(x)).length < 2) return void (kaart.hidden = true);
      const vensters = String(w.value || "")
        .split(";")
        .slice(1)
        .map((x) => x.split(",").map(Number));
      const t0 = Number(start);
      const geldig = prijzen.filter((x) => !isNaN(x));
      const min = Math.min(0, ...geldig);
      const max = Math.max(...geldig);
      const duur = min + (max - min) * 0.7;
      const balken = $id("p1-bars");
      balken.textContent = "";
      prijzen.forEach((p, i) => {
        const b = document.createElement("div");
        const van = t0 + i * 3600;
        const laadt = vensters.some(([s, e]) => s < van + 3600 && e > van);
        if (laadt) b.className = "charge";
        else if (p >= duur) b.className = "dear";
        if (i === 0) b.classList.add("now");
        b.style.height = isNaN(p) ? "0" : `${Math.max(3, ((p - min) / (max - min || 1)) * 100)}%`;
        const u = new Date(van * 1000).getHours();
        b.title = `${u}u: ${isNaN(p) ? "onbekend" : euro(p / 100) + " €/kWh"}${laadt ? " · laden" : ""}`;
        balken.appendChild(b);
      });
      const as = $id("p1-axis");
      as.textContent = "";
      const stap = Math.max(1, Math.ceil(prijzen.length / 5));
      for (let i = 0; i < prijzen.length; i += stap) {
        const s = document.createElement("span");
        const u = new Date((t0 + i * 3600) * 1000).getHours();
        s.textContent = i === 0 ? `nu ${u}u` : `${u}u`;
        as.appendChild(s);
      }
      kaart.hidden = false;
    } catch {
      kaart.hidden = true;
    }
  }

  const wacht = setInterval(() => {
    if (bouw()) clearInterval(wacht);
  }, 200);

  // Icoon van de pagina (tabblad, beginscherm): ons logo, de stekker in amber op zijn lichte vlak,
  // in plaats van dat van de scheduler. Getekend nadat de scheduler het zijne zette.
  async function icoon() {
    const logo = new Image();
    logo.src = `data:image/svg+xml,${encodeURIComponent(
      STEKKER_SVG(24).replace("<svg ", '<svg xmlns="http://www.w3.org/2000/svg" '),
    )}`;
    await logo.decode();
    const doek = Object.assign(document.createElement("canvas"), { width: 180, height: 180 });
    const d = doek.getContext("2d");
    d.fillStyle = "#fbf1e0";
    d.fillRect(0, 0, 180, 180);
    d.drawImage(logo, 30, 30, 120, 120);
    const url = doek.toDataURL();
    for (const l of document.querySelectorAll('link[rel="icon"], link[rel="apple-touch-icon"]')) l.remove();
    document.head.insertAdjacentHTML(
      "beforeend",
      `<link rel="icon" href="${url}"><link rel="apple-touch-icon" href="${url}">`,
    );
    document.querySelector('meta[name="theme-color"]')?.setAttribute("content", "#f5f6f8");
    document.querySelector('meta[name="apple-mobile-web-app-title"]')?.setAttribute("content", "Tesla Charge");
  }
  // Naam in het tabblad: de scheduler zet de zijne bij het laden, deze komt erna.
  document.title = "Tesla Charge";
  new MutationObserver(() => {
    if (document.title !== "Tesla Charge") document.title = "Tesla Charge";
  }).observe(document.head, { childList: true, subtree: true, characterData: true });

  let icoonGezet = false;
  const zetIcoon = () => {
    const l = document.querySelector('link[rel="apple-touch-icon"]');
    if (icoonGezet || !l) return false; // wacht tot de scheduler het zijne zette
    icoonGezet = true;
    void icoon();
    return true;
  };
  // Vragen van de scheduler (confirm) in het Nederlands.
  const VRAGEN = {
    "Restart the board?": "Het bordje herstarten?",
    "Reset the savings? They start again from zero today.": "Besparing op nul zetten? Ze begint vandaag opnieuw bij nul.",
    "Sit in the car with your Tesla key card. After OK, tap the card on the console and confirm on the car's screen.":
      "Ga in de auto zitten met je Tesla-sleutelkaart. Tik na OK met de kaart op de middenconsole en bevestig op het scherm van de auto.",
    "Restart the setup? The board forgets its settings, its key and Ready by, and keeps its Wi-Fi and the savings.":
      "Opnieuw beginnen? Het bordje vergeet zijn instellingen, zijn sleutel en Klaar om. De wifi en de besparing blijven.",
  };
  const vraag = window.confirm.bind(window);
  window.confirm = (t) => vraag(VRAGEN[t] ?? vertaal(String(t ?? "")));

  // Setup: de kop toont de stap, met een balk (prijzen, auto, sleutel).
  const STAPPEN = [["prices-step"], ["phone-step", "car-step"], ["key-step"], ["done-step"]];
  function setupKop() {
    const kop = $id("p1-heading");
    const kaart = $id("setup-card");
    if (!kop || !kaart) return;
    const zichtbaar = (id) => $id(id) && !$id(id).hidden;
    const stap = kaart.hidden ? -1 : STAPPEN.findIndex((ids) => ids.some(zichtbaar));
    const sleutel = stap < 0 ? "gewoon" : `stap${stap}`;
    if (kop.dataset.stand === sleutel) return;
    kop.dataset.stand = sleutel;
    if (stap < 0) {
      if ($id("p1-restart")) $id("p1-restart").hidden = true;
      kop.innerHTML = "<h1>Laden</h1><p>Laadt wanneer stroom het goedkoopst is en houdt het huis onder de piek.</p>";
      return;
    }
    const klaar = stap === 3;
    // Bij elke stap: opnieuw beginnen, van nul (de knop "Setup opnieuw starten" van de scheduler).
    let opnieuw = $id("p1-restart");
    if (!opnieuw) {
      opnieuw = document.createElement("button");
      opnieuw.id = "p1-restart";
      opnieuw.type = "button";
      opnieuw.textContent = "Opnieuw beginnen";
      opnieuw.addEventListener("click", () => $id("restart-setup")?.click());
      kaart.appendChild(opnieuw);
      const demo = document.createElement("button");
      demo.id = "p1-demo-setup";
      demo.type = "button";
      demo.textContent = "Eerst een demo bekijken";
      demo.addEventListener("click", openDemo);
      opnieuw.before(demo);
    }
    opnieuw.hidden = klaar;
    $id("p1-demo-setup").hidden = klaar;
    kop.innerHTML =
      `<p class="p1-stap">${klaar ? "Klaar" : `Stap ${stap + 1} van 3`}</p>` +
      `<h1>${klaar ? "Alles staat klaar" : "Instellen"}</h1>` +
      `<p>${klaar ? "Het bordje laadt voortaan wanneer stroom het goedkoopst is." : "Een paar gegevens, en het bordje laadt de auto wanneer stroom het goedkoopst is."}</p>` +
      `<div id="p1-steps">${[0, 1, 2].map((i) => `<span class="${i <= stap || klaar ? "klaar" : ""}"></span>`).join("")}</div>`;
  }
  const wachtSetup = setInterval(() => {
    const kaart = $id("setup-card");
    if (!kaart || !$id("p1-heading")) return;
    clearInterval(wachtSetup);
    new MutationObserver(setupKop).observe(kaart, { attributes: true, attributeFilter: ["hidden"], subtree: true });
    setupKop();
  }, 200);

  // Wifi en Bluetooth: streepjes zoals op een telefoon in plaats van dBm. Het getal staat nog in de tooltip.
  function signaal(id, naam, grenzen) {
    const getal = $id(id);
    if (!getal) return false;
    const pil = getal.parentElement;
    const streepjes = document.createElement("span");
    streepjes.className = "p1-signaal";
    streepjes.setAttribute("role", "img");
    streepjes.innerHTML = "<i></i><i></i><i></i><i></i>";
    getal.after(streepjes);
    const toon = () => {
      const dbm = parseFloat(getal.textContent);
      const n = isNaN(dbm) ? 0 : 1 + grenzen.filter((g) => dbm >= g).length;
      const tekst = `${naam}: ${["geen verbinding", "zwak", "matig", "goed", "zeer goed"][n]}`;
      streepjes.dataset.n = n;
      streepjes.setAttribute("aria-label", tekst);
      pil.title = n ? `${tekst} (${getal.textContent})` : tekst;
    };
    toon();
    new MutationObserver(toon).observe(getal, { childList: true, characterData: true, subtree: true });
    return true;
  }
  const wachtSignaal = setInterval(() => {
    if (signaal("wifi", "Wifi", [-75, -67, -60]) && signaal("ble", "Bluetooth met de auto", [-85, -75, -65])) clearInterval(wachtSignaal);
  }, 200);

  const wachtIcoon = setInterval(() => {
    if (zetIcoon()) clearInterval(wachtIcoon);
  }, 200);
})();
