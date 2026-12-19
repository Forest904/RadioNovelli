"use strict";

const form = document.querySelector("#filters");
const list = document.querySelector("#stations");
const statusLine = document.querySelector("#catalog-status");
const more = document.querySelector("#more");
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
    button.textContent = "Ascolta";
    button.setAttribute("aria-label", `Ascolta ${station.name}`);
    button.addEventListener("click", () => selectStation(station));
    const stationInfo = document.createElement("div");
    stationInfo.className = "station-info";
    if (/^\/artifacts\/[0-9a-f]{64}$/.test(station.logo?.url || "")) {
        const image = document.createElement("img");
        image.src = station.logo.url;
        image.alt = "";
        image.loading = "lazy";
        image.width = image.height = 43;
        image.addEventListener("error", () => image.remove(), {once: true});
        stationInfo.append(image);
    }
    stationInfo.append(content);
    row.append(stationInfo, button);
    list.append(row);
}

async function load(append = false) {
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
            statusLine.textContent = `${list.children.length} di ${data.count} stazioni`;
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
    restoreFilters();
    load();
});

const player = document.querySelector(".player");
const audio = player.querySelector("audio");
const current = document.querySelector("#current");
const streamStatus = document.querySelector("#stream-status");
const volume = document.querySelector("#volume");
let selectedStream;
let playback = 0;
audio.volume = Number(volume.value);

function stopPlayback() {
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
    if (!audio.paused) streamStatus.textContent = "In ascolto";
});
audio.addEventListener("error", () => {
    if (audio.hasAttribute("src")) streamStatus.textContent = "Stream non riproducibile nel browser.";
});

restoreFilters();
load();
