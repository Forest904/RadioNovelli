"use strict";

const sourceForm = document.querySelector("#source-listen");
if (sourceForm) {
    const audio = sourceForm.querySelector("audio");
    const url = document.querySelector("#source-url");
    const play = document.querySelector("#source-play");
    const stop = document.querySelector("#source-stop");
    const add = document.querySelector("#source-add");
    const status = document.querySelector("#source-status");
    let attempt = 0;
    let heard = "";

    function stopPlayback() {
        attempt += 1;
        audio.pause();
        audio.removeAttribute("src");
        audio.load();
        stop.disabled = true;
    }

    function fail() {
        heard = "";
        if (add) add.disabled = true;
        stopPlayback();
        status.textContent = "Stream non riproducibile nel browser.";
    }

    play.addEventListener("click", async () => {
        stopPlayback();
        const current = attempt;
        const selected = url.value;
        heard = "";
        if (add) add.disabled = true;
        audio.src = selected;
        stop.disabled = false;
        status.textContent = "Connessione alla stazione…";
        try {
            await audio.play();
            if (current !== attempt) return;
            heard = selected;
            if (add) add.disabled = false;
            status.textContent = "In ascolto";
        } catch {
            if (current === attempt) fail();
        }
    });
    stop.addEventListener("click", () => {
        stopPlayback();
        status.textContent = heard ? "Ascolto interrotto. Puoi confermare l’indirizzo ascoltato." : "Riproduzione interrotta.";
    });
    url.addEventListener("change", () => {
        stopPlayback();
        heard = "";
        if (add) add.disabled = true;
        status.textContent = "";
    });
    audio.addEventListener("error", () => {
        if (audio.hasAttribute("src")) fail();
    });
    sourceForm.addEventListener("submit", event => {
        if (!heard || heard !== url.value) event.preventDefault();
    });
}
