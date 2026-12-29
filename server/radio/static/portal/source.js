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

    const panel = document.querySelector("#stability");
    const risk = sourceForm.elements.accept_risk;
    let approved = !panel;

    function updateButton() {
        if (add) add.disabled = heard !== url.value || !(approved || risk?.checked);
    }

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
            if (sourceForm.elements.heard) sourceForm.elements.heard.value = url.selectedOptions[0].dataset.key;
            updateButton();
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
        if (!heard || heard !== url.value || add?.disabled) event.preventDefault();
    });

    if (panel) {
        const records = JSON.parse(document.querySelector("#analysis-data").textContent);
        const notice = document.querySelector("#risk-notice");
        const progress = panel.querySelector("progress");
        const actions = panel.querySelector(".actions");
        const measurement = panel.querySelector("#measurement");
        let generation = 0;
        let timer;
        const seconds = value => value == null ? "—" : value.toLocaleString("it-IT", {
            maximumFractionDigits: 2
        }) + " s";

        const dial = panel.querySelector(".speedometer");
        const needle = dial.querySelector(".needle");
        let staleTimer;

        function gauge(live, active, grade) {
            clearTimeout(staleTimer);
            dial.hidden = !active && !live;
            if (dial.hidden) return;
            const phase = active ? (live?.phase || grade) : "complete";
            const labels = {
                queued: "In coda", running: "In attesa di dati", connecting: "Connessione",
                loading: "Caricamento", buffering: "Buffering", playing: "In analisi",
                complete: "Ultimo campione"
            };
            const reserve = phase === "buffering" ? 0 : live?.reserve_ms;
            dial.dataset.phase = phase;
            dial.toggleAttribute("data-idle", reserve == null);
            dial.querySelector("#dial-phase").textContent = labels[phase];
            if (reserve != null) {
                needle.style.transform = "rotate(" + Math.min(reserve, 6000) * .03 + "deg)";
            }
            dial.querySelector("#dial-value").textContent = reserve == null ? "—" :
                (reserve / 1000).toFixed(1).replace(".", ",") + " s";
            dial.querySelector("#dial-rate").textContent = live?.kbps == null ? "—" : live.kbps + " kbps";
            dial.querySelector("#dial-gaps").textContent = live?.gaps ?? "—";
            dial.querySelector("#dial-start").textContent = seconds(live?.start);
            dial.querySelector("#dial-stress").textContent = live?.stress_ms == null ? "" :
                "Riserva con ritardi simulati " + seconds(live.stress_ms / 1000);
            if (active && live) staleTimer = setTimeout(() => gauge(null, true, "running"), 4000);
        }

        function chart(metrics) {
            panel.querySelector("#format").textContent =
                metrics.codec + " · " + metrics.bitrate + " kbps · PCM " + metrics.rate +
                " Hz · Primo audio " + seconds(metrics.first) + " · Pausa massima " + seconds(metrics.pause);
            const markers = panel.querySelector(".history g");
            markers.replaceChildren();
            panel.querySelectorAll("polyline").forEach((line, index) => {
                const points = metrics.chart.map((pair, i) => {
                    const x = i * 500 / (metrics.chart.length - 1);
                    if (pair[index] < 0 && metrics.chart[i - 1]?.[index] >= 0) {
                        const dot = document.createElementNS("http://www.w3.org/2000/svg", "circle");
                        dot.setAttribute("cx", x);
                        dot.setAttribute("cy", 105);
                        dot.setAttribute("r", 4);
                        markers.append(dot);
                    }
                    return x + "," + (105 - Math.max(0, pair[index]) / 60);
                });
                line.setAttribute("points", points.join(" "));
            });
            const body = panel.querySelector("tbody");
            body.replaceChildren();
            for (const [label, key] of [["Avvio", "start"], ["Riserva minima", "minimum"],
                ["Riserva media", "mean"], ["Interruzioni", "gaps"], ["Buffering", "buffering"]]) {
                const row = body.insertRow();
                row.insertCell().textContent = label;
                for (const run of [metrics.normal, metrics.stress]) {
                    row.insertCell().textContent = key === "gaps" ? run[key] : seconds(run[key]);
                }
            }
        }

        function updateComparison(data) {
            const key = url.selectedOptions[0]?.dataset.key;
            if (!key) return;
            for (const row of document.querySelectorAll("tr[data-stream]")) {
                const selected = row.dataset.stream === key;
                row.classList.toggle("selected-stream", selected);
                if (!selected) continue;
                const cell = row.querySelector("[data-grade]");
                cell.dataset.grade = data.grade;
                cell.querySelector("span").textContent = data.label;
                for (const metric of row.querySelectorAll("[data-metric]")) {
                    const name = metric.dataset.metric;
                    const value = data.metrics.normal?.[name];
                    if (name === "finished") {
                        metric.textContent = data.finished ? new Date(data.finished).toLocaleString("it-IT", {
                            day: "2-digit", month: "2-digit", hour: "2-digit", minute: "2-digit"
                        }) : "—";
                    } else {
                        metric.textContent = value == null ? "—" : name === "gaps" ? value :
                            value.toLocaleString("it-IT", {minimumFractionDigits: 2, maximumFractionDigits: 2});
                    }
                }
            }
        }

        function display(data) {
            updateComparison(data);
            const { grade, green, active, duration, metrics } = data;
            gauge(metrics.live, active, grade);
            panel.dataset.grade = grade;
            panel.querySelector("#grade").textContent = data.label;
            actions.hidden = active;
            progress.hidden = !active;
            progress.max = duration;
            progress.value = data.progress;
            const notes = {
                queued: "In attesa del servizio di analisi…",
                running: data.progress + " / " + duration + " s di ascolto simulato",
                excellent: "Ampia riserva audio anche con ritardi simulati.",
                good: "Nessuna interruzione nelle due simulazioni.",
                risk: "Riserva ridotta o interruzioni nella simulazione.",
                unstable: "Interruzioni o arresto dello stream.",
                unsupported: "Formato incompatibile con la radio.",
                unknown: "Misura non disponibile. Riprova o verifica un altro indirizzo."
            };
            measurement.textContent = notes[grade] || "Verifica da completare.";
            if (metrics.chart) {
                measurement.textContent += " " + duration + " s · Interruzioni ordinarie " +
                    metrics.normal.gaps + " · Con ritardi " + metrics.stress.gaps;
            } else if (metrics.reason === "timeout") {
                measurement.textContent = "Tempo massimo di attesa dello stream superato.";
            }
            if (data.finished) measurement.textContent += " · " + new Date(data.finished).toLocaleString("it-IT");
            panel.querySelector("details").hidden = !metrics.chart;
            if (metrics.chart) chart(metrics);
            approved = green;
            if (risk) {
                const revision = sourceForm.elements.analysis_revision;
                if (revision.value !== data.revision) risk.checked = false;
                revision.value = data.revision;
                notice.hidden = green;
                const negative = ["risk", "unstable", "unsupported"].includes(grade);
                notice.querySelector("strong").textContent = negative ?
                    "Si consiglia di verificare un altro stream." :
                    "Si consiglia di completare l’analisi prima della pubblicazione.";
                notice.querySelector("span").textContent = negative ?
                    "Ho preso visione del rischio di interruzioni o incompatibilità e desidero procedere comunque." :
                    "Sono consapevole che la stabilità non è stata verificata e desidero procedere comunque.";
            }
            updateButton();
        }

        async function refresh(mode) {
            clearTimeout(timer);
            const current = ++generation;
            const record = records[url.value];
            const selection = record.selection;
            if (mode && mode !== "auto") {
                if (risk) risk.checked = false;
                approved = false;
                updateButton();
                actions.hidden = true;
            }
            try {
                const endpoint = panel.dataset.endpoint;
                const response = await fetch(mode ? endpoint : endpoint + "?selection=" + selection, {
                    method: mode ? "POST" : "GET",
                    body: mode ? new URLSearchParams({ selection, mode,
                        csrfmiddlewaretoken: sourceForm.elements.csrfmiddlewaretoken.value }) : undefined,
                    signal: AbortSignal.timeout(8000)
                });
                if (!response.ok) throw new Error();
                const data = await response.json();
                if (generation !== current) return;
                Object.assign(record, data);
                display(record);
                if (data.active) timer = setTimeout(() => refresh(), 1000);
            } catch {
                if (generation !== current) return;
                display({ ...record, grade: "unknown", label: "Servizio non disponibile", finished: null,
                    active: false, green: false, metrics: {} });
                timer = setTimeout(() => refresh(), 5000);
            }
        }

        function selectStream() {
            if (risk) risk.checked = false;
            display(records[url.value]);
            refresh("auto");
        }
        risk?.addEventListener("change", updateButton);
        url.addEventListener("change", selectStream);
        actions.querySelectorAll("button").forEach(button =>
            button.addEventListener("click", () => refresh(button.dataset.mode)));
        selectStream();
    }
}
