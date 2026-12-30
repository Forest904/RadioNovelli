"use strict";

const form = document.querySelector("#filters");
const list = document.querySelector("#stations");
const statusLine = document.querySelector("#catalog-status");
const more = document.querySelector("#more");
const catalog = document.querySelector("#catalog-results");
const favoritesView = catalog.dataset.view === "favorites";
const profile = catalog.dataset.account === "1";
const favoriteStatus = document.querySelector("#favorite-status");
const favoriteKey = "radio4g.web-favorites";
const favorites = new Map();
let favoritesReady = false;
const fields = new Map(Array.from(form.querySelectorAll("[data-filter]"), item => [item.dataset.filter, item]));
const labels = JSON.parse(document.querySelector("#facet-labels").textContent);
const countryNames = new Intl.DisplayNames(["it"], {type: "region"});
const sort = form.elements.sort;
const advanced = document.querySelector("#advanced");
const toggle = document.querySelector("#toggle-filters");
const show = document.querySelector("#show-results");
const reset = document.querySelector("#reset-search");
const shortcuts = document.querySelector("#shortcuts");
const activeFilters = document.querySelector("#active-filters");
let request;
let cursor;
let filters;

function label(key, value) {
    if (key === "country" && /^[a-z]{2}$/i.test(value)) return countryNames.of(value.toUpperCase());
    if (key === "codec") return value.toUpperCase();
    return Object.hasOwn(labels[key] || {}, value) ? labels[key][value] : value;
}

function restoreFilters() {
    const params = new URLSearchParams(location.search);
    filters = new URLSearchParams();
    for (const [name, raw] of params) {
        const value = raw.slice(0, 100).trim();
        if (value && fields.has(name)) filters.append(name, value);
    }
    form.elements.q.value = (params.get("q") || "").slice(0, 100);
    if (form.elements.q.value) filters.set("q", form.elements.q.value);
    sort.value = params.get("sort") || "popular";
    if (!sort.value) sort.value = "popular";
    if (sort.value !== "popular") filters.set("sort", sort.value);
}

function apply() {
    const q = form.elements.q.value.trim();
    if (q) filters.set("q", q);
    else filters.delete("q");
    if (sort.value !== "popular") filters.set("sort", sort.value);
    else filters.delete("sort");
    const query = filters.toString();
    if (location.search.slice(1) !== query) history.pushState(null, "", query ? "?" + query : location.pathname);
    load();
}

function change(key, value) {
    const selected = filters.getAll(key);
    filters.delete(key);
    for (const item of selected) if (item !== value) filters.append(key, item);
    if (!selected.includes(value)) filters.append(key, value);
    if (key === "country") filters.delete("region");
    if (key === "country" || key === "region") filters.delete("city");
    apply();
}

function chip(parent, key, value, text, removable = false) {
    const button = document.createElement("button");
    button.type = "button";
    button.textContent = text;
    if (removable) button.setAttribute("aria-label", "Rimuovi " + label(key, value));
    else button.setAttribute("aria-pressed", String(filters.getAll(key).includes(value)));
    button.addEventListener("click", () => change(key, value));
    parent.append(button);
}

function renderFacets(facets, selection) {
    const focused = document.activeElement;
    activeFilters.replaceChildren();
    shortcuts.replaceChildren();
    for (const [key, field] of fields) {
        const chosen = selection.getAll(key);
        const box = field.querySelector(".choices");
        const items = new Map((facets[key] || []).map(item => [item.value, item.count]));
        for (const value of chosen) {
            if (!items.has(value)) items.set(value, 0);
            chip(activeFilters, key, value, label(key, value) + " ×", true);
        }
        field.classList.toggle("selected", chosen.length > 0);
        const scroll = box.scrollTop;
        box.replaceChildren();
        const keys = Object.keys(labels[key] || {});
        const values = Array.from(items.keys()).sort((a, b) => keys.length ?
            keys.indexOf(a) - keys.indexOf(b) : label(key, a).localeCompare(label(key, b), "it"));
        for (const value of values) {
            const row = document.createElement("label");
            const check = document.createElement("input");
            check.type = "checkbox";
            check.name = key;
            check.value = value;
            check.checked = chosen.includes(value);
            check.addEventListener("change", () => change(key, value));
            row.append(check, label(key, value) + " (" + items.get(value) + ")");
            box.append(row);
            if (focused.name === key && focused.value === value) check.focus({preventScroll: true});
        }
        box.scrollTop = scroll;
        if (!items.size) box.textContent = "Nessuna opzione disponibile";
    }
    for (const [key, value, text] of [
        ["activity", "relax", "Relax"], ["activity", "travel", "Viaggio"],
        ["decade", "1980", "Anni ’80"], ["decade", "1990", "Anni ’90"],
        ["genre", "Musica italiana", "Musica italiana"], ["program_type", "sport", "Sport"],
        ["program_type", "news", "Notizie"]
    ]) {
        if (facets[key]?.some(item => item.value === value) || selection.getAll(key).includes(value)) {
            chip(shortcuts, key, value, text);
        }
    }
}

function stationArt(station) {
    const art = document.createElement("span");
    if (/^\/artifacts\/[0-9a-f]{64}$/.test(station.logo?.url || "")) {
        const image = document.createElement("img");
        image.src = station.logo.url;
        image.alt = "";
        image.loading = "lazy";
        art.append(image);
    }
    decorateArt(art, station.name);
    return art;
}

function renderStation(station) {
    const row = document.createElement("li");
    const content = document.createElement("div");
    const name = document.createElement("h3");
    const metadata = document.createElement("p");
    const button = document.createElement("button");
    name.textContent = station.name;
    metadata.textContent = stationCaption(station, station.decade?.length ? label("decade", station.decade[0]) : "");
    content.append(name);
    if (metadata.textContent) content.append(metadata);
    button.type = "button";
    button.className = "listen";
    button.append(controlIcon("play"));
    button.setAttribute("aria-label", `Ascolta ${station.name}`);
    button.addEventListener("click", () => selectStation(station));
    const stationInfo = document.createElement("div");
    stationInfo.className = "station-info";
    row.className = "tile";
    row.dataset.id = station.id;
    row.classList.toggle("listening", playingId === station.id);
    const cover = document.createElement("div");
    cover.className = "cover";
    cover.append(stationArt(station));
    row.append(cover);
    stationInfo.append(content);
    const actions = document.createElement("div");
    actions.className = "station-actions";
    if (station.removed) {
        metadata.textContent = "Stazione non più nel catalogo";
        content.append(metadata);
    } else {
        cover.append(button);
        const flag = document.createElement("button");
        flag.className = "report-station";
        flag.title = "Segnala un problema";
        flag.setAttribute("aria-label", "Segnala un problema per " + station.name);
        flag.textContent = "⚑";
        flag.onclick = () => report(station.id, station.name);
        actions.append(flag);
    }
    const favorite = document.createElement("button");
    favorite.type = "button";
    favorite.className = "favorite";
    favorite.dataset.station = station.id;
    favorite.dataset.name = station.name;
    favorite.disabled = !favoritesReady;
    setFavoriteLabel(favorite, station, favorites.has(station.id));
    favorite.addEventListener("click", () => toggleFavorite(favorite, station, row));
    actions.append(favorite);
    if (!favoritesView && !station.removed && catalog.dataset.canEdit === "1") {
        const editLogo = document.createElement("a");
        editLogo.href = `/operazioni/stazioni/${encodeURIComponent(station.id)}/#logo-stazione`;
        editLogo.textContent = station.logo ? "Modifica logo" : "Aggiungi logo";
        editLogo.setAttribute("aria-label", `${editLogo.textContent} per ${station.name}`);
        actions.append(editLogo);
    }
    row.append(stationInfo, actions);
    list.append(row);
}

async function load(append = false) {
    const stationId = new URLSearchParams(location.search).get("station");
    document.querySelector("#reset-search").hidden = !filters.size && !stationId;
    const count = Array.from(filters.keys()).filter(key => fields.has(key)).length;
    document.querySelector("#filter-count").textContent = count ? `(${count})` : "";
    document.querySelector("#back-to-catalog")?.remove();
    request?.abort();
    const controller = new AbortController();
    request = controller;
    if (!append) {
        discover.hidden = !!stationId;
        if (!stationId) preparePick();
        showRecent();
    }
    const selection = new URLSearchParams(filters);
    const params = new URLSearchParams(selection);
    params.set("sort", selection.get("sort") || "popular");
    if (append) params.set("cursor", cursor);
    else {
        cursor = null;
        list.replaceChildren();
        params.set("include_facets", "1");
    }
    more.disabled = true;
    more.hidden = !append;
    list.setAttribute("aria-busy", "true");
    statusLine.textContent = "Caricamento delle stazioni…";
    try {
        const response = await fetch(`/api/v1/web/stations?${params}`, {signal: controller.signal});
        if (request !== controller) return;
        if (append && response.status === 409) {
            await load();
            return;
        }
        if (!response.ok) throw new Error("Catalogo indisponibile");
        const data = await response.json();
        if (stationId && !append) {
            const result = await fetch("/preferiti/stazioni/?id=" + encodeURIComponent(stationId), {signal: controller.signal});
            if (!result.ok) throw new Error();
            data.stations = (await result.json()).stations;
            data.count = data.stations.length;
            data.cursor = null;
        }
        if (request !== controller) return;
        show.textContent = data.count === 1 ? "Mostra 1 stazione" : "Mostra " + data.count + " stazioni";
        if (!append) renderFacets(data.facets || {}, selection);
        data.stations.forEach(renderStation);
        if (stationId) {
            const back = document.createElement("a");
            back.href = "/";
            back.textContent = "Torna a Esplora";
            list.before(back);
            back.id = "back-to-catalog";
            catalog.scrollIntoView();
        }
        cursor = data.cursor;
        more.hidden = !cursor;
        if (data.count) {
            statusLine.textContent = data.count === 1 ? "1 stazione" : `${list.children.length} di ${data.count} stazioni`;
        } else if (stationId) {
            statusLine.textContent = "Stazione non più pubblicata.";
        } else if (data.status === "pending") {
            statusLine.textContent = "Catalogo del paese in aggiornamento. Riprova tra poco.";
        } else if (data.status === "unavailable") {
            statusLine.textContent = "Catalogo del paese momentaneamente indisponibile.";
        } else {
            statusLine.textContent = "Nessuna stazione trovata.";
        }
    } catch (error) {
        if (request === controller && error.name !== "AbortError") {
            statusLine.textContent = "Impossibile caricare le stazioni. Riprova.";
        }
    } finally {
        if (request === controller) {
            more.disabled = false;
            list.removeAttribute("aria-busy");
        }
    }
}

form.addEventListener("submit", event => {
    event.preventDefault();
    apply();
});
sort.addEventListener("change", apply);
toggle.addEventListener("click", () => {
    advanced.hidden = !advanced.hidden;
    toggle.setAttribute("aria-expanded", String(!advanced.hidden));
});
show.addEventListener("click", () => {
    toggle.click();
    statusLine.focus();
});
reset.addEventListener("click", () => {
    filters = new URLSearchParams();
    sort.value = "popular";
    form.elements.q.value = "";
    apply();
});
more.addEventListener("click", () => load(true));
window.addEventListener("popstate", () => {
    if (!favoritesView) {
        restoreFilters();
        load();
    }
});

const player = document.querySelector(".player");
const audio = player.querySelector("audio");
const current = document.querySelector("#current");
const streamStatus = document.querySelector("#stream-status");
const volume = document.querySelector("#volume");
let selectedStream;
let selectedId;
let playingId;

function markPlaying(id) {
    playingId = id;
    for (const row of list.children) row.classList.toggle("listening", row.dataset.id === id);
}

for (const event of ["pause", "ended", "error", "waiting"]) {
    audio.addEventListener(event, () => markPlaying(null));
}
let playback = 0;
audio.volume = Number(volume.value);

function stopPlayback() {
    stopLive();
    markPlaying(null);
    playback += 1;
    audio.pause();
    audio.removeAttribute("src");
    audio.load();
}

async function playStream() {
    const attempt = ++playback;
    if (!selectedStream) return;
    if (!audio.hasAttribute("src") || audio.error) audio.src = selectedStream;
    streamStatus.textContent = "Connessione alla stazione…";
    try {
        await audio.play();
        if (attempt === playback) streamStatus.textContent = "In ascolto";
    } catch {
        if (attempt === playback) streamStatus.textContent = "Stream non riproducibile nel browser.";
    }
}

function selectStation(station) {
    stopPlayback();
    selectedId = station.id;
    heardTime = 0;
    preparePick();
    document.querySelector("#playing-art").replaceChildren(stationArt(station));
    current.textContent = station.name;
    player.hidden = false;
    document.body.classList.add("with-player");
    selectedStream = null;
    try {
        const url = new URL(station.url);
        if (url.protocol === "https:" || url.protocol === "http:") selectedStream = url.href;
    } catch {
        // The catalog can contain a station whose stream is no longer usable.
    }
    if (selectedStream) playStream();
    else streamStatus.textContent = "Stream non disponibile.";
}

document.querySelector("#play").addEventListener("click", playStream);
document.querySelector("#stop").addEventListener("click", () => {
    stopPlayback();
    streamStatus.textContent = "Riproduzione interrotta.";
});
volume.addEventListener("input", () => { audio.volume = Number(volume.value); });
audio.addEventListener("waiting", () => {
    if (!audio.paused) streamStatus.textContent = "Connessione alla stazione…";
});
audio.addEventListener("playing", () => {
    if (!audio.paused) {
        streamStatus.textContent = "In ascolto";
        markPlaying(selectedId);
    }
});
audio.addEventListener("error", () => {
    if (audio.hasAttribute("src")) streamStatus.textContent = "Stream non riproducibile nel browser.";
});

function controlIcon(name) {
    const icon = document.createElement("span");
    icon.className = `icon icon-${name}`;
    icon.setAttribute("aria-hidden", "true");
    return icon;
}

function setFavoriteLabel(button, station, saved) {
    button.setAttribute("aria-label", `Preferiti per ${station.name}`);
    button.setAttribute("aria-pressed", String(saved));
    button.replaceChildren(controlIcon("favorite"));
    button.title = saved ? "Rimuovi dai preferiti" : "Aggiungi ai preferiti";
}

async function toggleFavorite(button, station, row) {
    const saved = favorites.has(station.id);
    button.disabled = true;
    try {
        if (profile) {
            const csrf = document.querySelector("#favorite-csrf [name=csrfmiddlewaretoken]").value;
            const response = await fetch(`/preferiti/profilo/${station.id}/`, {
                method: "POST",
                headers: {"X-CSRFToken": csrf},
                body: new URLSearchParams({action: saved ? "remove" : "add"}),
            });
            if (!response.ok) throw new Error("Preferiti non disponibili");
        } else {
            const next = new Map(favorites);
            if (saved) next.delete(station.id);
            else next.set(station.id, station.name);
            localStorage.setItem(favoriteKey, JSON.stringify([...next]));
        }
        if (saved) favorites.delete(station.id);
        else favorites.set(station.id, station.name);
        setFavoriteLabel(button, station, !saved);
        if (favoritesView && saved) {
            const next = (row.nextElementSibling || row.previousElementSibling)?.querySelector(".favorite");
            row.remove();
            updateFavoriteCount();
            (next || statusLine).focus();
        }
        favoriteStatus.textContent = saved ? "Stazione rimossa dai preferiti." : "Stazione aggiunta ai preferiti.";
    } catch {
        favoriteStatus.textContent = "Impossibile salvare la modifica ai preferiti.";
    } finally {
        button.disabled = false;
    }
}

function updateFavoriteCount() {
    statusLine.textContent = list.children.length ? "" : "Nessuna stazione nei preferiti.";
}

async function browserStations() {
    const ids = [...favorites.keys()];
    const stations = new Map();
    for (let offset = 0; offset < ids.length; offset += 50) {
        const params = new URLSearchParams(ids.slice(offset, offset + 50).map(id => ["id", id]));
        const response = await fetch(`/preferiti/stazioni/?${params}`);
        if (!response.ok) throw new Error("Preferiti non disponibili");
        const data = await response.json();
        for (const station of data.stations) stations.set(station.id, station);
    }
    return ids.map(id => stations.get(id) || {id, name: favorites.get(id), removed: true});
}

async function startCatalog() {
    let stations = [];
    if (!favoritesView) {
        restoreFilters();
        load();
    } else {
        statusLine.textContent = "Caricamento dei preferiti…";
        more.hidden = true;
    }
    try {
        if (profile) {
            const response = await fetch(`/preferiti/profilo/${favoritesView ? "?stations=1" : ""}`);
            if (!response.ok) throw new Error("Preferiti non disponibili");
            const data = await response.json();
            stations = data.stations || [];
            for (const id of data.ids || stations.map(station => station.id)) favorites.set(id, "");
        } else {
            const entries = JSON.parse(localStorage.getItem(favoriteKey) || "[]");
            for (const [id, name] of entries) {
                if (/^[0-9a-f]{8}(?:-[0-9a-f]{4}){3}-[0-9a-f]{12}$/.test(id) && typeof name === "string") {
                    favorites.set(id, name);
                }
            }
            if (favoritesView) stations = await browserStations();
        }
        favoritesReady = true;
        if (favoritesView) {
            stations.forEach(renderStation);
            updateFavoriteCount();
        } else {
            for (const button of list.querySelectorAll(".favorite")) {
                setFavoriteLabel(button, {id: button.dataset.station, name: button.dataset.name},
                    favorites.has(button.dataset.station));
                button.disabled = false;
            }
        }
    } catch {
        favoriteStatus.textContent = "Preferiti momentaneamente indisponibili.";
        if (favoritesView) statusLine.textContent = "";
    }
}

// The candidate is fetched in advance to keep play() inside the user's gesture.
const discover = document.querySelector("#discover");
const previousPicks = [];
let pickGeneration = 0;
let pick;
async function preparePick() {
    if (favoritesView) return;
    const generation = ++pickGeneration;
    discover.disabled = true;
    pick = null;
    const params = new URLSearchParams(filters);
    if (selectedId) params.set("current", selectedId);
    for (const id of previousPicks) params.append("exclude", id);
    try {
        const response = await fetch("/api/v1/web/discover?" + params);
        if (!response.ok) return;
        const {station} = await response.json();
        if (generation !== pickGeneration) return;
        pick = station;
        discover.disabled = !pick;
    } catch { /* The other player controls remain available. */ }
}
discover.addEventListener("click", () => {
    if (!pick) return;
    previousPicks.unshift(pick.id);
    previousPicks.length = Math.min(previousPicks.length, 5);
    selectStation(pick);
});

const recent = document.querySelector("#recent");
const historyKey = "radio4g.recent";
let recentIds = [];
let recentGeneration = 0;
let heardTime = 0;
let lastPosition = null;
try {
    const stored = JSON.parse(localStorage.getItem(historyKey) || "[]");
    if (Array.isArray(stored)) recentIds = [...new Set(stored.filter(id => typeof id === "string"))].slice(0,12);
} catch { /* Private browsing can disable storage. */ }

function saveRecent(ids) {
    recentIds = ids;
    try { localStorage.setItem(historyKey, JSON.stringify(ids)); } catch {}
    showRecent();
}
async function showRecent() {
    if (!recent) return;
    const generation = ++recentGeneration;
    recent.hidden = true;
    if (!recentIds.length || [...filters.keys()].some(k => k !== "sort")) return;
    try {
        const params = new URLSearchParams(recentIds.map(id => ["id", id]));
        const response = await fetch("/preferiti/stazioni/?" + params);
        if (!response.ok) return;
        const data = await response.json();
        if (generation !== recentGeneration) return;
        const strip = recent.querySelector("ul");
        strip.replaceChildren();
        for (const id of recentIds) {
            const station = data.stations.find(item => item.id === id);
            if (!station) continue;
            const tile = document.createElement("li");
            const play = document.createElement("button");
            play.append(stationArt(station), station.name);
            play.setAttribute("aria-label", "Ascolta " + station.name);
            play.onclick = () => selectStation(station);
            const remove = document.createElement("button");
            remove.textContent = "×";
            remove.setAttribute("aria-label", "Rimuovi " + station.name + " dalle ultime ascoltate");
            remove.onclick = () => saveRecent(recentIds.filter(item => item !== id));
            tile.append(play, remove);
            strip.append(tile);
        }
        recent.hidden = !strip.children.length;
    } catch { /* Leave unavailable stations hidden. */ }
}
document.querySelector("#recent-clear")?.addEventListener("click", () => saveRecent([]));
audio.addEventListener("timeupdate", () => {
    if (audio.paused || !playingId || selectedId !== playingId || heardTime >= 10) return;
    const now = audio.currentTime;
    if (lastPosition != null) heardTime += Math.max(0, Math.min(1, now - lastPosition));
    lastPosition = now;
    if (heardTime >= 10) saveRecent([selectedId, ...recentIds.filter(id => id !== selectedId)].slice(0, 12));
});

const liveTitle = document.querySelector("#live-title");
let liveGeneration = 0;
let liveTimer, expiry;
function stopLive() {
    liveGeneration++;
    clearTimeout(liveTimer);
    clearTimeout(expiry);
    liveTitle.textContent = "";
    liveTitle.hidden = true;
    lastPosition = null;
}
async function updateLive(generation) {
    let delay = 20000;
    try {
        const response = await fetch("/api/v1/web/" + selectedId + "/playing", {signal: AbortSignal.timeout(6000)});
        if (response.status === 204) return;
        if (response.ok) {
            const data = await response.json();
            if (generation !== liveGeneration) return;
            liveTitle.hidden = !data.title;
            liveTitle.textContent = data.title;
            clearTimeout(expiry);
            if (data.title) expiry = setTimeout(() => { liveTitle.hidden = true; }, data.ttl * 1000);
            if (data.pending) delay = 3000;
        }
    } catch { /* A missing title must never interrupt playback. */ }
    if (generation === liveGeneration) liveTimer = setTimeout(() => updateLive(generation), delay);
}
audio.addEventListener("playing", () => {
    if (!audio.paused && playingId) {
        stopLive();
        lastPosition = audio.currentTime;
        updateLive(liveGeneration);
    }
});
for (const event of ["pause", "ended", "error", "waiting"]) audio.addEventListener(event, stopLive);

const issueDialog = document.querySelector("#issue-dialog");
const issueForm = document.querySelector("#issue-form");
let reportId, reportGeneration = 0;
function report(id, name) {
    reportGeneration++;
    reportId = id;
    document.querySelector("#issue-name").textContent = name;
    if (issueForm) {
        issueForm.reset();
        issueForm.querySelector("button").disabled = false;
        issueForm.querySelector("p").textContent = "";
    }
    issueDialog.showModal();
}
document.querySelector("#report-playing").onclick = () => report(selectedId, current.textContent);
document.querySelector("#issue-close").onclick = () => issueDialog.close();
issueForm?.addEventListener("submit", async event => {
    event.preventDefault();
    const id = reportId, generation = reportGeneration;
    const button = issueForm.querySelector("button");
    const result = issueForm.querySelector("p");
    button.disabled = true;
    try {
        const response = await fetch("/api/v1/web/" + id + "/issue", {
            method: "POST", body: new FormData(issueForm), signal: AbortSignal.timeout(8000)
        });
        if (generation !== reportGeneration) return;
        if (response.status === 201) result.textContent = "Segnalazione inviata ad Assistenza.";
        else if (response.status === 429) result.textContent = "Segnalazione già inviata o limite giornaliero raggiunto.";
        else throw new Error();
    } catch {
        if (generation === reportGeneration) {
            button.disabled = false;
            result.textContent = "Invio non riuscito. Controlla l’accesso e riprova.";
        }
    }
});

startCatalog();
