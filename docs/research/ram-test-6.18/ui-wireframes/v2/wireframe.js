/* U02 disposable navigation wireframe. No device adapters or network access.
 * UI state and simulated playback are deliberately distinct. No persistence. */
"use strict";
const pages = {
  home: "Home",
  fm: "Radio · FM",
  dab: "Radio · DAB",
  web: "Radio · Web",
  cd: "Musica · CD",
  sd: "Musica · microSD",
  settings: "Impostazioni",
  display: "Display",
  audio: "Audio",
  wifi: "Wi-Fi",
  bluetooth: "Bluetooth",
  datetime: "Data e ora",
  diagnostics: "Diagnostica",
  catalog: "Catalogo Web",
  standby: "Standby",
  shutdown: "Arresto",
};
const sourceNames = { fm: "FM", web: "Web", cd: "CD", sd: "microSD" };
const stations = [
  { id: "fm1", name: "Radio Uno", detail: "87,9 MHz" },
  { id: "fm2", name: "Radio Due", detail: "95,2 MHz" },
  { id: "fm3", name: "Radio Tre", detail: "99,6 MHz" },
];
const tracks = {
  cd: [
    { id: "cd1", name: "Traccia 1", detail: "03:42" },
    { id: "cd2", name: "Traccia 2", detail: "04:08" },
    { id: "cd3", name: "Traccia 3", detail: "05:16" },
    { id: "cd4", name: "Traccia 4", detail: "02:54" },
  ],
  sd: [
    { id: "sd1", name: "Luce del mattino", detail: "Acustica / luce.mp3" },
    { id: "sd2", name: "Passeggiata", detail: "Viaggi / passeggiata.wav" },
    { id: "sd3", name: "Luce del mattino", detail: "Piano / luce.wav" },
    { id: "sd4", name: "Orizzonti", detail: "orizzonti.mp3" },
  ],
};
const initial = () => ({
  page: "home",
  scenario: "normal",
  radio: "fm",
  music: "cd",
  playing: null,
  focus: { fm: 0, web: 0, cd: 0, sd: 0 },
  scroll: {},
  output: "Speaker interni",
  volume: 16,
  muted: false,
  wifi: false,
  network: "Rete Casa",
  bt: false,
  bonded: false,
  brightness: 70,
  timeout: "60",
  repeat: "Disattiva",
  shuffle: false,
  manual: "87.9",
  date: "2026-09-30",
  time: "12:00",
  timeSet: false,
  catalog: [
    {
      id: "web1",
      name: "Radio Ambiente",
      url: "https://radio.example/ambiente.mp3",
    },
    { id: "web2", name: "Jazz di sera", url: "https://radio.example/jazz.mp3" },
    { id: "web3", name: "Notizie", url: "https://radio.example/notizie.mp3" },
  ],
});
let state = initial();
let modal = null,
  toastTimer = null,
  draft = null;
const $ = (id) => document.getElementById(id);
const esc = (value) =>
  String(value).replace(
    /[&<>"']/g,
    (c) =>
      ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;" })[
        c
      ],
  );
const button = (text, action, value = "", cls = "", extra = "") =>
  `<button class="${cls}" data-action="${action}" data-value="${esc(value)}" ${extra}>${text}</button>`;
const icon = (kind) =>
  `<svg viewBox="0 0 24 24" aria-hidden="true" fill="none" stroke="currentColor" stroke-width="1.6">${{ home: '<path d="m3 10 9-7 9 7v11h-7v-7h-4v7H3z"/>', radio: '<rect x="3" y="7" width="18" height="14" rx="2"/><path d="m5 7 14-4M6 11h12"/><circle cx="8" cy="16" r="2"/>', music: '<path d="M9 18V5l11-2v13M9 8l11-2"/><ellipse cx="6" cy="18" rx="3" ry="2"/><ellipse cx="17" cy="16" rx="3" ry="2"/>', settings: '<path d="M4 6h16M4 12h16M4 18h16"/><circle cx="9" cy="6" r="2"/><circle cx="16" cy="12" r="2"/><circle cx="8" cy="18" r="2"/>' }[kind]}</svg>`;
const notice = (text) => {
  clearTimeout(toastTimer);
  $("toast").textContent = text;
  toastTimer = setTimeout(() => {
    $("toast").textContent = "";
  }, 3500);
};
const activeSource = () =>
  ["fm", "dab", "web"].includes(state.page)
    ? "radio"
    : ["cd", "sd"].includes(state.page)
      ? "music"
      : state.page === "home"
        ? "home"
        : "settings";
function navigate(page) {
  state.scroll[state.page] = {
    content: $("content").scrollTop,
    list: $("content").querySelector(".list")?.scrollTop || 0,
  };
  state.page = page;
  if (["fm", "dab", "web"].includes(page)) state.radio = page;
  if (["cd", "sd"].includes(page)) state.music = page;
  modal = null;
  render();
  $("content").scrollTop = state.scroll[page]?.content || 0;
  const list = $("content").querySelector(".list");
  if (list) list.scrollTop = state.scroll[page]?.list || 0;
}
function tabs(group) {
  return `<div class="tabs">${(group === "radio" ? ["fm", "dab", "web"] : ["cd", "sd"]).map((p) => button(p === "dab" ? "DAB · WIP" : sourceNames[p], "navigate", p, state.page === p ? "active" : "", `aria-pressed="${state.page === p}"`)).join("")}</div>`;
}
function statePanel(title, detail, action = "retry", label = "Riprova") {
  return `<div class="state"><h2>${title}</h2><p class="muted">${detail}</p>${action ? button(label, action) : ""}</div>`;
}
function exceptional() {
  const p = state.page,
    s = state.scenario;
  if (
    s === "normal" ||
    p === "dab" ||
    ["home", "settings", "standby", "shutdown"].includes(p)
  )
    return "";
  const copy = {
    fm: {
      empty: [
        "Nessuna stazione salvata",
        "Avvia una scansione oppure usa la sintonia manuale.",
      ],
      loading: [
        "Ricerca in corso…",
        "La sintonia precedente può essere interrotta. Puoi terminare la ricerca.",
      ],
      error: [
        "Il tuner non risponde",
        "La riproduzione FM è ferma. Riprova senza cambiare uscita.",
      ],
      disconnected: [
        "Segnale non disponibile",
        "Non vengono mostrati nomi RDS della sintonia precedente.",
      ],
    },
    web: {
      empty: [
        "Il catalogo è vuoto",
        "Aggiungi il nome e l’indirizzo di una radio.",
      ],
      loading: [
        "Connessione e buffering…",
        "Attendi oppure interrompi. La navigazione resta disponibile.",
      ],
      error: [
        "Impossibile aprire lo stream",
        "Indirizzo irraggiungibile o formato non supportato.",
      ],
      disconnected: [
        "Connessione persa",
        "Riproduzione Web interrotta. Nessun cambio sorgente.",
      ],
    },
    cd: {
      empty: ["Inserisci un CD audio", "Il lettore è vuoto."],
      loading: ["Lettura del disco…", "Acquisizione dell’elenco tracce."],
      error: ["Disco non leggibile", "Prova un altro CD audio."],
      disconnected: [
        "Disco rimosso",
        "Riproduzione CD interrotta. Nessun cambio sorgente.",
      ],
    },
    sd: {
      empty: [
        "Nessun brano disponibile",
        "Inserisci una microSD con file MP3 o WAV.",
      ],
      loading: [
        "Ricerca dei brani…",
        "12 file trovati · elenco progressivo, supporto in sola lettura.",
      ],
      error: [
        "File non riproducibile",
        "File corrotto o formato non supportato. Scegli un altro brano.",
      ],
      disconnected: [
        "microSD rimossa",
        "Scansione e riproduzione interrotte. Nessun cambio sorgente.",
      ],
    },
    wifi: {
      empty: [
        "Nessuna rete trovata",
        "Avvicina la radio al punto di accesso e ripeti la ricerca.",
      ],
      loading: [
        "Connessione in corso…",
        "Associazione Wi-Fi e assegnazione indirizzo.",
      ],
      error: [
        "Connessione non riuscita",
        "Controlla la password e la disponibilità della rete.",
      ],
      disconnected: [
        "Wi-Fi disconnesso",
        "La rete non è disponibile. Puoi riprovare.",
      ],
    },
    bluetooth: {
      empty: [
        "Nessuna cuffia trovata",
        "Metti le cuffie in modalità associazione.",
      ],
      loading: [
        "Ricerca dispositivi…",
        "Vengono cercati dispositivi audio compatibili.",
      ],
      error: [
        "Associazione non riuscita",
        "Avvicina le cuffie e abilita la modalità associazione.",
      ],
      disconnected: [
        "Cuffie disconnesse",
        "L’audio non viene trasferito agli speaker.",
      ],
    },
    catalog: {
      empty: ["Il catalogo è vuoto", "Aggiungi la tua prima radio Web."],
      loading: ["Apertura catalogo…", "Attendi oppure torna alla radio."],
      error: [
        "Catalogo non leggibile",
        "Puoi tornare alla radio senza sovrascrivere i dati.",
      ],
      disconnected: [
        "Salvataggio non disponibile",
        "Le modifiche restano in questa sessione.",
      ],
    },
  };
  const pair = (copy[p] || {
    empty: [
      "Nessun dato disponibile",
      "Il valore resta sconosciuto fino alla conferma del servizio.",
    ],
    loading: [
      "Operazione in corso…",
      "Attendi oppure torna alle impostazioni.",
    ],
    error: [
      "Operazione non riuscita",
      "L’ultimo valore confermato resta invariato.",
    ],
    disconnected: [
      "Servizio non disponibile",
      "Nessun valore viene dichiarato confermato.",
    ],
  })[s];
  const action =
    s === "loading"
      ? "cancel-operation"
      : s === "empty" && ["web", "catalog"].includes(p)
        ? "add-station"
        : s === "empty" && p === "fm"
          ? "scan"
          : "retry";
  return statePanel(
    pair[0],
    pair[1],
    action,
    action === "cancel-operation"
      ? "Interrompi"
      : action === "add-station"
        ? "Aggiungi radio"
        : action === "scan"
          ? "Scansione"
          : "Riprova",
  );
}
function home() {
  return `<h2>Scegli una sorgente</h2><p class="muted">Tocca per esplorare</p><div class="home-grid"><section class="home-card">${button("Radio", "navigate", state.radio, "open-section")}<p class="muted">FM, DAB e Web</p><div class="row">${button("FM", "navigate", "fm")}${button("DAB · WIP", "navigate", "dab")}${button("Web", "navigate", "web")}</div></section><section class="home-card">${button("Musica", "navigate", state.music, "open-section")}<p class="muted">CD e microSD</p><div class="row">${button("CD", "navigate", "cd")}${button("microSD", "navigate", "sd")}</div></section></div><p class="screen-note">Aprire una sorgente non avvia la riproduzione.</p>`;
}
function radio() {
  if (state.page === "dab")
    return (
      tabs("radio") +
      statePanel(
        "DAB · in preparazione",
        "Ricezione e audio non ancora qualificati. Questa pagina non invia comandi al tuner.",
        "",
        "",
      )
    );
  const exceptionalView = exceptional();
  if (exceptionalView) return tabs("radio") + exceptionalView;
  const src = state.page,
    items = src === "fm" ? stations : state.catalog;
  if (!items.length)
    return (
      tabs("radio") +
      statePanel(
        "Il catalogo è vuoto",
        "Aggiungi una radio per iniziare.",
        "add-station",
        "Aggiungi radio",
      )
    );
  const focus = state.focus[src] % items.length;
  const cards = [-1, 0, 1]
    .map((delta) => {
      const idx = (focus + delta + items.length) % items.length,
        item = items[idx],
        playing = state.playing?.id === item.id;
      return button(
        `<strong>${esc(item.name)}</strong><small>${esc(item.detail || "Radio Web")}</small>${playing ? '<span class="badge">In ascolto</span>' : delta === 0 ? '<span class="hint">Tocca per ascoltare</span>' : ""}`,
        "play",
        `${src}:${idx}`,
        `station ${delta === 0 ? "focused" : ""}`,
      );
    })
    .join("");
  return (
    tabs("radio") +
    `<div class="carousel">${button("‹", "browse", "-1", "", 'aria-label="Esplora precedente"')}${cards}${button("›", "browse", "1", "", 'aria-label="Esplora successiva"')}</div><div class="radio-meta">${state.playing?.source === src ? (src === "fm" ? esc(state.playing.name) + " · RDS: Musica e notizie" : "Riproduzione simulata · nessuno stream aperto") : "La card centrale è esplorata, non è ancora in ascolto."}</div><div class="row radio-controls">${src === "fm" ? button("Cerca −", "seek-fm", "-1") + button("Sintonia", "manual") + button("Cerca +", "seek-fm", "1") + button("Scansione", "scan") : button("Gestisci catalogo", "navigate", "catalog")}</div>`
  );
}
const trackTime = (seconds) =>
  `${Math.floor(seconds / 60)}:${String(seconds % 60).padStart(2, "0")}`;
function music() {
  const bad = exceptional();
  if (bad) return tabs("music") + bad;
  const src = state.page,
    items = tracks[src],
    playing = state.playing?.source === src ? state.playing : null;
  const duration = playing
    ? src === "cd"
      ? playing.detail.split(":").reduce((m, n) => m * 60 + Number(n), 0)
      : 248
    : 0;
  return (
    tabs("music") +
    `<div class="music-grid"><div class="list" aria-label="Elenco brani">${items.map((item, i) => button(`<span>${esc(item.name)}<small>${esc(item.detail)}</small></span>${playing?.id === item.id ? '<span class="badge">In ascolto</span>' : ""}`, "play", `${src}:${i}`, state.focus[src] === i ? "active" : "")).join("")}</div><section class="panel player"><h3>${playing ? esc(playing.name) : "Seleziona una traccia"}</h3><p class="hint">${playing ? (playing.paused ? "In pausa" : "In ascolto") + " · " + sourceNames[src] : "Tocca un brano nell’elenco"}</p><label class="hint-progress">${trackTime(playing?.position || 0)} / ${trackTime(duration)}<input aria-label="Avanzamento" type="range" min="0" max="${duration}" value="${playing?.position || 0}" data-change="position" ${playing ? "" : "disabled"}></label><div class="row">${button("I‹", "track", "-1", "", 'aria-label="Traccia precedente" ' + (playing ? "" : "disabled"))}${button(playing?.paused ? "▶" : "Ⅱ", "pause", "", "", 'aria-label="' + (playing?.paused ? "Riprendi" : "Pausa") + '" ' + (playing ? "" : "disabled"))}${button("›I", "track", "1", "", 'aria-label="Traccia successiva" ' + (playing ? "" : "disabled"))}${button("■", "stop", "", "", 'aria-label="Stop traccia" ' + (playing ? "" : "disabled"))}</div><div class="row">${button("Ripeti: " + state.repeat, "repeat")}${button("Casuale", "shuffle", "", "", `aria-pressed="${state.shuffle}"`)}</div>${src === "cd" ? button("Espelli CD", "eject", "", "eject") : '<p class="hint">MP3 / WAV · supporto in sola lettura</p>'}</section></div>`
  );
}
const settingsRows = [
  ["display", "Display", "Luminosità e timeout"],
  ["datetime", "Data e ora", "Impostazione manuale"],
  ["audio", "Audio", () => state.output],
  ["wifi", "Wi-Fi", () => (state.wifi ? "Connesso" : "Non connesso")],
  [
    "bluetooth",
    "Bluetooth",
    () => (state.bt ? "Cuffie connesse" : "Nessun dispositivo connesso"),
  ],
  ["diagnostics", "Diagnostica", "Stato del sistema"],
];
function settings() {
  return `<div class="list settings-list">${settingsRows.map(([p, title, detail]) => button(`<span>${title}</span><small>${esc(typeof detail === "function" ? detail() : detail)} ›</small>`, "navigate", p)).join("")}</div>`;
}
function display() {
  return `<div class="stack"><label class="field">Luminosità · ${state.brightness}%<input aria-label="Luminosità" type="range" min="0" max="100" value="${state.brightness}" data-change="brightness"></label><label class="field">Attenua dopo<select data-change="timeout"><option value="30" ${state.timeout === "30" ? "selected" : ""}>30 secondi</option><option value="60" ${state.timeout === "60" ? "selected" : ""}>1 minuto</option><option value="300" ${state.timeout === "300" ? "selected" : ""}>5 minuti</option><option value="0" ${state.timeout === "0" ? "selected" : ""}>Mai</option></select></label><p class="hint">Al minimo il pannello resta acceso. Il timeout mantiene l’audio.</p><div class="row">${button("Salva", "save-display")}</div></div>`;
}
function audio() {
  return `<div class="stack"><div class="output-grid">${["Speaker interni", "Speaker esterni", "Cuffie cablate", "Bluetooth"].map((o) => button(`${o}<small>${o === "Bluetooth" ? (state.bt ? "Cuffie connesse" : "Collega cuffie") : "Selezione manuale"}</small>`, "output", o, o === state.output ? "active" : "")).join("")}</div><div class="row">${button(state.muted ? "Riattiva audio" : "Mute", "mute")}<label class="grow">Volume · ${state.volume}<input style="width:100%" aria-label="Volume" type="range" min="0" max="16" value="${state.volume}" data-change="volume"></label></div><p class="hint">Disponibilità per sorgente/uscita da qualificare. Nessun cambio uscita automatico.</p></div>`;
}
function wifi() {
  return `<div class="stack"><div class="row between"><h2>${state.wifi ? "Connesso a " + esc(state.network) : "Scegli una rete"}</h2>${button("Cerca reti", "search", "wifi")}</div><div class="list">${button("<span>Rete Casa<small>WPA2 · segnale buono</small></span><span>›</span>", "wifi-network", "Rete Casa")}${button("<span>Studio<small>WPA2 · segnale discreto</small></span><span>›</span>", "wifi-network", "Studio")}</div>${state.wifi ? `<div class="row"><p class="grow hint">IP e DNS disponibili · dati simulati</p>${button("Dimentica rete", "forget-wifi")}</div>` : '<p class="hint">Seleziona una rete per inserire la password.</p>'}</div>`;
}
function bluetooth() {
  return `<div class="stack"><div class="row between"><h2>Cuffie e dispositivi audio</h2>${button("Cerca", "search", "bluetooth")}</div><section class="panel stack"><div><h3>Cuffie Demo</h3><p class="muted">${state.bt ? "Connesse" : state.bonded ? "Associate, non connesse" : "Disponibili per associazione"} · Audio Sink</p></div><div class="row">${button(state.bt ? "Disconnetti" : state.bonded ? "Connetti" : "Associa", "bt-connect")}${state.bonded ? button("Dimentica", "forget-bt") : ""}${button("Scegli uscita", "navigate", "audio")}</div></section><p class="hint">Solo invio audio a cuffie. Nessuna ricezione dal telefono.</p></div>`;
}
function datetime() {
  return `<div class="stack"><p>${state.timeSet ? "Ora impostata manualmente" : "Ora non attendibile"} · nessuna retention RTC garantita</p><div class="fields"><label class="field">Data<input aria-label="Data" type="date" value="${state.date}" id="date-field"></label><label class="field">Ora<input aria-label="Ora" type="time" value="${state.time}" id="time-field"></label></div><div class="row">${button("Imposta data e ora", "set-time")}${button("Annulla", "navigate", "settings")}</div><p class="hint">Dopo perdita di alimentazione potrebbe essere necessario regolarla di nuovo.</p></div>`;
}
function diagnostics() {
  return `<div class="stack"><h2>Radio4G · wireframe U02</h2><p class="muted">Simulazione PC · nessuna sonda hardware</p><div class="panel"><p>Display e controlli: dati simulati</p><p>Audio: ${state.playing ? "riproduzione simulata" : "fermo"} · ${esc(state.output)}</p><p>Rete: ${state.wifi ? "connessa (simulata)" : "non connessa"}</p><p>Bluetooth: ${state.bt ? "connesso (simulato)" : "disconnesso"}</p><p>Ultimo errore: nessuno</p></div><p class="hint">Nell’app reale appariranno soltanto stati confermati dai servizi.</p></div>`;
}
function catalog() {
  return `<div class="stack"><div class="row between"><h2>Le tue radio Web</h2>${button("Aggiungi radio", "add-station")}</div><div class="list">${state.catalog.map((s, i) => `<div class="catalog-row">${button(`${esc(s.name)}<small>${esc(s.url)}</small>`, "edit-station", String(i), "entry")}${button("Elimina", "delete-station", String(i))}</div>`).join("")}</div><p class="hint">Catalogo locale · indirizzi dimostrativi .example, nessun download</p></div>`;
}
function render() {
  $("page-select").value = state.page;
  $("scenario-select").value = state.scenario;
  const back = ![
    "home",
    "fm",
    "dab",
    "web",
    "cd",
    "sd",
    "settings",
    "standby",
    "shutdown",
  ].includes(state.page);
  $("header").innerHTML =
    `<div class="header-left">${back ? button("‹", "navigate", state.page === "catalog" ? "web" : "settings", "", 'aria-label="Indietro"') : ""}<h1>${state.page === "home" ? "Radio4G" : esc(pages[state.page])}</h1></div><div class="header-status"><span>${state.wifi ? "Wi-Fi connesso" : "Wi-Fi —"}</span>${button(state.muted ? "Audio muto" : state.output, "navigate", "audio")}</div>`;
  const views = {
    home,
    settings,
    display,
    audio,
    wifi,
    bluetooth,
    datetime,
    diagnostics,
    catalog,
  };
  $("content").innerHTML = ["fm", "dab", "web"].includes(state.page)
    ? radio()
    : ["cd", "sd"].includes(state.page)
      ? music()
      : exceptional() || views[state.page]?.() || "";
  const p = state.playing;
  $("mini-player").innerHTML = p
    ? `${button(`<strong>${sourceNames[p.source]} · ${esc(p.name)}</strong><small>${p.paused ? "In pausa" : "In ascolto"} · simulato</small>`, "navigate", p.source, "return-player")}${["cd", "sd"].includes(p.source) ? button(p.paused ? "▶" : "Ⅱ", "pause", "", "", 'aria-label="Pausa o riprendi ascolto"') : ""}${button("■", "stop", "", "", 'aria-label="Ferma ascolto"')}`
    : "<strong>Nessuna riproduzione</strong><small>Seleziona una stazione o un brano</small>";
  const destinations = {
    home: "home",
    radio: state.radio,
    music: state.music,
    settings: "settings",
  };
  $("navigation").innerHTML = [
    ["home", "Home"],
    ["radio", "Radio"],
    ["music", "Musica"],
    ["settings", "Impostazioni"],
  ]
    .map(([key, label]) =>
      button(
        icon(key) + label,
        "navigate",
        destinations[key],
        activeSource() === key ? "active" : "",
        `aria-current="${activeSource() === key ? "page" : "false"}"`,
      ),
    )
    .join("");
  if (["standby", "shutdown"].includes(state.page)) {
    state.playing = null;
    $("mini-player").innerHTML = "<strong>Nessuna riproduzione</strong>";
    $("overlay").innerHTML =
      `<div class="sleep"><h2>${state.page === "standby" ? "Standby" : "Arresto completato · simulato"}</h2><p>${state.page === "standby" ? "Audio fermo. Tocca Risveglia per tornare alla Home senza avviare audio." : "Player e servizi chiusi. Nella prova reale verificare lo stato sicuro prima di togliere alimentazione."}</p>${state.page === "standby" ? button("Risveglia", "wake") : ""}<small>Il backlight reale resta acceso al minimo.</small></div>`;
  } else renderModal();
}
function confirmBox(title, body, action, value = "") {
  modal = { kind: "confirm", title, body, action, value };
  renderModal();
}
function keyboard(title, value, onConfirm, password = false) {
  modal = {
    kind: "keyboard",
    title,
    value,
    onConfirm,
    password,
    show: false,
    symbols: false,
    upper: false,
  };
  renderModal();
  $("keyboard-input").focus();
}
function renderModal() {
  if (!modal) {
    $("overlay").innerHTML = "";
    return;
  }
  let content;
  if (modal.kind === "confirm")
    content = `<h2>${esc(modal.title)}</h2><p>${esc(modal.body)}</p><div class="form-actions">${button("Annulla", "close-modal")}${button("Conferma", modal.action, modal.value, "active")}</div>`;
  else if (modal.kind === "manual")
    content = `<h2>Sintonia manuale</h2><p>Modifica la frequenza, poi conferma per sintonizzare.</p><label class="field">MHz<input id="frequency" aria-label="Frequenza MHz" type="number" min="87.5" max="108" step="0.1" value="${state.manual}"></label><div class="form-actions">${button("Annulla", "close-modal")}${button("Sintonizza", "tune", "", "active")}</div>`;
  else if (modal.kind === "station")
    content = `<h2>${draft.index === null ? "Aggiungi radio" : "Modifica radio"}</h2><label class="field">Nome${button(esc(draft.name || "Inserisci nome"), "station-field", "name")}</label><label class="field">URL${button(esc(draft.url || "Inserisci URL"), "station-field", "url")}</label><p class="hint">Indirizzo http:// o https://. Nessun controllo di rete nel wireframe.</p><div class="form-actions">${button("Annulla", "close-modal")}${button("Salva", "save-station", "", "active")}</div>`;
  else if (modal.kind === "keyboard") {
    const rows = modal.symbols
      ? ["1234567890", "@#%&*()!?", "/:._-+="]
      : ["qwertyuiop", "asdfghjkl", "zxcvbnm"];
    content = `<h2>${esc(modal.title)}</h2><div class="row"><input id="keyboard-input" aria-label="${esc(modal.title)}" type="${modal.password && !modal.show ? "password" : "text"}" autocomplete="off" value="${esc(modal.value)}">${modal.password ? button(modal.show ? "Nascondi" : "Mostra", "reveal") : ""}</div><div class="keypad">${rows.map((row) => `<div class="key-row">${[...row].map((c) => button(esc(modal.upper ? c.toUpperCase() : c), "key", modal.upper ? c.toUpperCase() : c)).join("")}</div>`).join("")}<div class="key-row">${button("Maiusc", "caps")}${button(modal.symbols ? "ABC" : "123 / @", "symbols")}${button("Spazio", "key", " ")}${button("⌫", "backspace", "", "", 'aria-label="Cancella carattere"')}</div></div><p class="hint">Dati dimostrativi. Il campo resta visibile; non inserire segreti reali.</p><div class="form-actions">${button("Annulla", "cancel-keyboard")}${button("Conferma", "confirm-keyboard", "", "active")}</div>`;
  } else if (modal.kind === "dim")
    content = `<h2>Schermo attenuato</h2><p>L’audio prosegue. Il primo tocco risveglia senza attivare altri controlli.</p>${button("Risveglia", "close-modal")}`;
  $("overlay").innerHTML =
    `<div class="modal-shade"><section class="modal ${modal.kind === "keyboard" ? "keyboard" : ""}" role="dialog" aria-modal="true" aria-label="${esc(modal.title || "Anteprima")}">${content}</section></div>`;
}
function play(src, index) {
  const item = (
    src === "fm" ? stations : src === "web" ? state.catalog : tracks[src]
  )[index];
  if (!item) return;
  if (src === "fm" && state.output === "Bluetooth") {
    notice("FM → Bluetooth non qualificato. Scegli un’altra uscita.");
    return;
  }
  state.focus[src] = index;
  state.playing = { ...item, source: src, position: 0, paused: false };
  render();
}
const actions = {
  navigate: navigate,
  play: (value) => {
    const [src, i] = value.split(":");
    play(src, Number(i));
  },
  browse: (value) => {
    const src = state.page,
      items = src === "fm" ? stations : state.catalog;
    state.focus[src] =
      (state.focus[src] + Number(value) + items.length) % items.length;
    render();
  },
  stop: () => {
    state.playing = null;
    render();
  },
  pause: () => {
    if (state.playing && ["cd", "sd"].includes(state.playing.source)) {
      state.playing.paused = !state.playing.paused;
      render();
    }
  },
  track: (value) => {
    const src = state.playing?.source;
    if (!tracks[src]) return;
    play(
      src,
      (state.focus[src] + Number(value) + tracks[src].length) %
        tracks[src].length,
    );
  },
  repeat: () => {
    const modes = ["Disattiva", "Singola", "Tutte"];
    state.repeat = modes[(modes.indexOf(state.repeat) + 1) % 3];
    render();
  },
  shuffle: () => {
    state.shuffle = !state.shuffle;
    render();
  },
  manual: () => {
    modal = { kind: "manual" };
    renderModal();
  },
  tune: () => {
    const value = Number($("frequency").value);
    if (value < 87.5 || value > 108 || !Number.isFinite(value)) {
      notice("Inserisci una frequenza fra 87,5 e 108 MHz.");
      return;
    }
    if (state.output === "Bluetooth") {
      notice("FM → Bluetooth non qualificato.");
      return;
    }
    state.manual = value.toFixed(1);
    state.playing = {
      id: "manual",
      name: state.manual.replace(".", ",") + " MHz",
      source: "fm",
    };
    modal = null;
    render();
  },
  "seek-fm": (value) => {
    if (state.output === "Bluetooth") {
      notice("FM → Bluetooth non qualificato.");
      return;
    }
    play(
      "fm",
      (state.focus.fm + Number(value) + stations.length) % stations.length,
    );
    notice("Esito ricerca simulato");
  },
  scan: () =>
    confirmBox(
      "Avviare la scansione FM?",
      "La scansione può interrompere la sintonia FM. Le altre sorgenti non vengono avviate.",
      "start-scan",
    ),
  "start-scan": () => {
    if (state.playing?.source === "fm") state.playing = null;
    state.scenario = "loading";
    modal = null;
    render();
  },
  retry: () => {
    state.scenario = "normal";
    render();
    notice("Dati dimostrativi ripristinati");
  },
  "cancel-operation": () => {
    state.scenario = "normal";
    render();
    notice("Operazione interrotta");
  },
  eject: () =>
    confirmBox(
      "Espellere il CD?",
      "La riproduzione CD verrà fermata prima dell’espulsione.",
      "do-eject",
    ),
  "do-eject": () => {
    if (state.playing?.source === "cd") state.playing = null;
    state.scenario = "empty";
    modal = null;
    render();
  },
  mute: () => {
    state.muted = !state.muted;
    render();
  },
  output: (value) => {
    if (value === "Bluetooth" && !state.bt) {
      navigate("bluetooth");
      notice("Collega le cuffie prima di scegliere Bluetooth.");
      return;
    }
    if (value === "Bluetooth" && state.playing?.source === "fm") {
      notice("FM → Bluetooth non qualificato; uscita invariata.");
      return;
    }
    state.output = value;
    render();
    notice("Cambio uscita simulato");
  },
  "save-display": () =>
    notice("Preferenze conservate solo nella demo corrente"),
  dim: () => {
    modal = { kind: "dim" };
    renderModal();
  },
  "confirm-shutdown": () =>
    confirmBox(
      "Arrestare la radio?",
      "L’audio si fermerà e i servizi verranno chiusi. Qui viene simulata soltanto la schermata finale.",
      "navigate",
      "shutdown",
    ),
  wake: () => {
    state.playing = null;
    navigate("home");
  },
  search: () => {
    state.scenario = "loading";
    render();
  },
  "wifi-network": (value) => {
    keyboard("Password · " + value, "", "connect-wifi", true);
    modal.network = value;
  },
  "forget-wifi": () =>
    confirmBox(
      "Dimenticare la rete?",
      "La connessione verrà chiusa e la rete rimossa dalla demo.",
      "do-forget-wifi",
    ),
  "do-forget-wifi": () => {
    state.wifi = false;
    if (state.playing?.source === "web") state.playing = null;
    modal = null;
    render();
  },
  "bt-connect": () => {
    state.bonded = true;
    state.bt = !state.bt;
    if (!state.bt && state.output === "Bluetooth") state.playing = null;
    render();
    notice("Stato cuffie simulato");
  },
  "forget-bt": () =>
    confirmBox(
      "Dimenticare le cuffie?",
      "Rimuovi l’associazione. L’audio Bluetooth verrà fermato.",
      "do-forget-bt",
    ),
  "do-forget-bt": () => {
    state.bt = false;
    state.bonded = false;
    if (state.output === "Bluetooth") state.playing = null;
    modal = null;
    render();
  },
  "set-time": () => {
    if (!$("date-field").value || !$("time-field").value) {
      notice("Inserisci data e ora valide.");
      return;
    }
    state.date = $("date-field").value;
    state.time = $("time-field").value;
    state.timeSet = true;
    render();
    notice("Ora modificata solo nella demo");
  },
  "add-station": () => {
    draft = { index: null, name: "", url: "" };
    modal = { kind: "station" };
    renderModal();
  },
  "edit-station": (value) => {
    draft = { index: Number(value), ...state.catalog[Number(value)] };
    modal = { kind: "station" };
    renderModal();
  },
  "station-field": (value) =>
    keyboard(
      value === "name" ? "Nome radio" : "URL radio",
      draft[value],
      "station-" + value,
    ),
  "save-station": () => {
    let url;
    try {
      url = new URL(draft.url);
    } catch {}
    if (
      !draft.name.trim() ||
      !url ||
      !["http:", "https:"].includes(url.protocol) ||
      url.username ||
      url.password
    ) {
      notice("Inserisci nome e URL HTTP(S) valido, senza credenziali.");
      return;
    }
    const item = {
      id: draft.id || "web-" + Date.now(),
      name: draft.name.trim(),
      url: url.href,
    };
    if (draft.index === null) state.catalog.push(item);
    else state.catalog[draft.index] = item;
    state.scenario = "normal";
    modal = null;
    navigate("catalog");
  },
  "delete-station": (value) =>
    confirmBox(
      "Eliminare la radio?",
      "La voce verrà rimossa dal catalogo della demo.",
      "do-delete-station",
      value,
    ),
  "do-delete-station": (value) => {
    const [item] = state.catalog.splice(Number(value), 1);
    if (state.playing?.id === item.id) state.playing = null;
    modal = null;
    render();
  },
  "close-modal": () => {
    modal = null;
    draft = null;
    renderModal();
  },
  "cancel-keyboard": () => {
    modal = modal.onConfirm.startsWith("station-") ? { kind: "station" } : null;
    renderModal();
  },
  "confirm-keyboard": () => {
    const value = $("keyboard-input").value,
      action = modal.onConfirm;
    if (action === "connect-wifi") {
      if (value.length < 8 || value.length > 63) {
        notice("Password WPA2 dimostrativa: da 8 a 63 caratteri.");
        return;
      }
      state.wifi = true;
      state.network = modal.network;
      modal = null;
      render();
      notice("Connessione simulata; password scartata");
    } else {
      draft[action.slice(8)] = value;
      modal = { kind: "station" };
      renderModal();
    }
  },
  key: (value) => {
    const input = $("keyboard-input");
    input.setRangeText(value, input.selectionStart, input.selectionEnd, "end");
    modal.value = input.value;
    input.focus();
  },
  backspace: () => {
    const input = $("keyboard-input"),
      end = input.selectionEnd,
      start = input.selectionStart;
    input.setRangeText(
      "",
      start === end ? Math.max(0, start - 1) : start,
      end,
      "end",
    );
    modal.value = input.value;
    input.focus();
  },
  caps: () => {
    modal.value = $("keyboard-input").value;
    modal.upper = !modal.upper;
    renderModal();
  },
  symbols: () => {
    modal.value = $("keyboard-input").value;
    modal.symbols = !modal.symbols;
    renderModal();
  },
  reveal: () => {
    modal.value = $("keyboard-input").value;
    modal.show = !modal.show;
    renderModal();
  },
};
document.addEventListener("click", (event) => {
  const target = event.target.closest("[data-action]");
  if (target && !target.disabled)
    actions[target.dataset.action]?.(target.dataset.value);
});
document.addEventListener("change", (event) => {
  const key = event.target.dataset.change;
  if (!key) return;
  if (key === "position") {
    if (state.playing) state.playing.position = Number(event.target.value);
  } else
    state[key] =
      key === "timeout" ? event.target.value : Number(event.target.value);
  render();
});
document.addEventListener("keydown", (event) => {
  if (event.key === "Escape" && modal) {
    event.preventDefault();
    if (modal.kind === "keyboard") actions["cancel-keyboard"]();
    else actions["close-modal"]();
  }
});
$("page-select").innerHTML = Object.entries(pages)
  .map(([key, title]) => `<option value="${key}">${title}</option>`)
  .join("");
$("page-select").addEventListener("change", (event) =>
  navigate(event.target.value),
);
$("scenario-select").addEventListener("change", (event) => {
  state.scenario = event.target.value;
  if (["error", "disconnected"].includes(state.scenario)) {
    if (
      state.playing?.source === state.page ||
      (state.page === "wifi" && state.playing?.source === "web") ||
      (state.page === "bluetooth" && state.output === "Bluetooth")
    )
      state.playing = null;
    if (state.page === "wifi") state.wifi = false;
    if (state.page === "bluetooth") state.bt = false;
  }
  modal = null;
  render();
});
$("reset-demo").addEventListener("click", () => {
  state = initial();
  modal = null;
  draft = null;
  render();
  notice("Demo ripristinata");
});
render();
