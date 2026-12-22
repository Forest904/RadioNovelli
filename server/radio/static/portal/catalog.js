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
const filterNames = ["country", "region", "genre"];
const queryNames = ["q", ...filterNames];
let request;
let cursor;
let filters;

function restoreFilters() {
    const params = new URLSearchParams(location.search);
    filters = new URLSearchParams();
    for (const name of queryNames) {
        const value = (params.get(name) || "").slice(0, 100);
        if (value) filters.set(name, value);
    }
    form.elements.q.value = filters.get("q") || "";
    if (filterNames.some(name => filters.has(name))) form.querySelector("details").open = true;
}

function renderFacets(facets, selection) {
    for (const name of filterNames) {
        const select = form.elements[name];
        const selected = selection.get(name) || "";
        const items = facets[name] || [];
        select.replaceChildren(new Option(name === "country" ? "Tutti" : "Tutte", ""));
        for (const item of items) {
            select.add(new Option(`${item.value} (${item.count})`, item.value));
        }
        if (selected && !items.some(item => item.value === selected)) {
            select.add(new Option(selected, selected));
        }
        select.value = selected;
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
    metadata.textContent = [station.city || station.region, station.country,
        Array.isArray(station.genre) ? station.genre.slice(0, 2).join(", ") : station.genre]
        .filter(Boolean).join(" · ");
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
    document.querySelector("#reset-search").hidden = !filters.size;
    const count = filterNames.filter(name => filters.has(name)).length;
    document.querySelector("#filter-count").textContent = count ? `(${count})` : "";
    request?.abort();
    const controller = new AbortController();
    request = controller;
    const selection = new URLSearchParams(filters);
    const params = new URLSearchParams(selection);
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
        if (request !== controller) return;
        if (!append) renderFacets(data.facets || {}, selection);
        data.stations.forEach(renderStation);
        cursor = data.cursor;
        more.hidden = !cursor;
        if (data.count) {
            statusLine.textContent = data.count === 1 ? "1 stazione" : `${list.children.length} di ${data.count} stazioni`;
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
    filters = new URLSearchParams();
    for (const name of queryNames) {
        const value = form.elements[name].value.trim();
        if (value) filters.set(name, value);
    }
    const query = filters.toString();
    const destination = query ? `?${query}` : location.pathname;
    if (location.search.slice(1) !== query) history.pushState(null, "", destination);
    load();
});
for (const name of filterNames) {
    form.elements[name].addEventListener("change", () => {
        if (name === "country") form.elements.region.value = "";
        form.requestSubmit();
    });
}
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

startCatalog();
