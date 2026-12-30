"use strict";

function decorateArt(art, name) {
    art.className = "art";
    art.setAttribute("aria-hidden", "true");
    const words = name.trim().split(/\s+/);
    const initials = words.length > 1 ? words[0][0] + words.at(-1)[0] : name.slice(0, 2);
    const fallback = document.createElement("span");
    fallback.textContent = initials.toUpperCase();
    art.prepend(fallback);
    let hash = 0;
    for (const char of name) hash = (hash * 31 + char.codePointAt(0)) >>> 0;
    art.dataset.tint = hash % 6;
    const image = art.querySelector("img");
    if (image) {
        image.addEventListener("error", () => image.remove(), {once: true});
        if (image.complete && !image.naturalWidth) image.remove();
    }
}

for (const art of document.querySelectorAll(".art[data-name]")) decorateArt(art, art.dataset.name);

const viewSwitch = document.querySelector("#view-switch");
if (viewSwitch && !viewSwitch.dataset.kind) {
    const staff = document.querySelector("#staff-stations");
    const key = staff ? "radio4g.staff-view:" + document.querySelector(".operations").dataset.owner : "radio4g.web-view";
    const collection = staff || document.querySelector("#stations");
    function setMode(mode) {
        collection.classList.toggle("compact", mode === "list");
        for (const control of viewSwitch.children) {
            control.setAttribute("aria-pressed", String(control.dataset.mode === mode));
        }
    }
    try {
        if (localStorage.getItem(key) === "list") setMode("list");
    } catch { /* The preference is optional. */ }
    for (const control of viewSwitch.children) {
        control.addEventListener("click", () => {
            setMode(control.dataset.mode);
            try { localStorage.setItem(key, control.dataset.mode); } catch { /* Storage disabled. */ }
        });
    }
    viewSwitch.hidden = false;
}

function stationCaption(station, decade) {
    const genres = Array.isArray(station.genre) ? station.genre : station.genre?.split(",");
    return [station.city || station.region, station.country, genres?.slice(0, 2).join(", "), decade]
        .filter(Boolean).join(" · ");
}
