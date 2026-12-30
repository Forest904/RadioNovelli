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
    const directory = sourceForm.hasAttribute("data-directory");
    const hint = document.querySelector("#publish-hint");
    const notice = document.querySelector("#risk-notice");
    let approved = !panel && !directory;
    let submitting = false;

    function updateButton() {
        if (!add) return;
        const listened = heard === url.value;
        if (sourceForm.elements.heard) sourceForm.elements.heard.value = listened ? url.selectedOptions[0].dataset.key : "";
        add.disabled = submitting || !(approved && (directory || listened) || listened && risk?.checked);
        if (!directory) return;
        notice.hidden = approved || !listened;
        add.classList.toggle("with-risk", !approved && listened);
        hint.textContent = risk?.checked && listened && !approved ? "Rischio confermato. Puoi procedere." :
            approved ? "✓ Test positivo. Puoi pubblicare anche senza ascoltare." :
            listened ? "Conferma il rischio per procedere senza un test positivo." :
            panel ? "Avvia l’ascolto oppure attendi una stabilità Buona o Eccellente." : "Speed Test disattivato. Avvia l’ascolto.";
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
        if (risk) risk.checked = false;
        updateButton();
        stopPlayback();
        status.textContent = "Stream non riproducibile nel browser.";
    }

    play.addEventListener("click", async () => {
        stopPlayback();
        const current = attempt;
        const selected = url.value;
        heard = "";
        if (risk) risk.checked = false;
        updateButton();
        audio.src = selected;
        stop.disabled = false;
        status.textContent = "Connessione alla stazione…";
        try {
            await audio.play();
            if (current !== attempt) return;
            heard = selected;
            updateButton();
            status.textContent = "In ascolto";
        } catch {
            if (current === attempt) fail();
        }
    });
    stop.addEventListener("click", () => {
        stopPlayback();
        status.textContent = heard ? "Ascolto effettuato." : "Riproduzione interrotta.";
    });
    url.addEventListener("change", () => {
        stopPlayback();
        heard = "";
        if (risk) risk.checked = false;
        updateButton();
        status.textContent = "";
    });
    audio.addEventListener("error", () => {
        if (audio.hasAttribute("src")) fail();
    });
    sourceForm.addEventListener("submit", event => {
        if (!add || add.disabled || submitting) return event.preventDefault();
        submitting = true;
        add.setAttribute("aria-busy", "true");
    });

    window.addEventListener("pageshow", event => {
        if (event.persisted) location.reload();
    });
    risk?.addEventListener("change", updateButton);
    updateButton();
    if (panel) {
        const records = JSON.parse(document.querySelector("#analysis-data").textContent);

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

        function updateComparison(data, target = data.selection) {
            const key = url.selectedOptions[0]?.dataset.key;
            if (!key) return;
            for (const row of document.querySelectorAll("tr[data-stream]")) {
                const selected = row.dataset.stream === key;
                row.classList.toggle("selected-stream", selected);
                if (target === key) row.classList.toggle("better-stream", row.dataset.stream === data.alternative);
                if (row.dataset.stream !== target) continue;
                const cell = row.querySelector("[data-grade]");
                cell.dataset.grade = data.grade;
                const last = data.report.last;
                const previous = data.active && last ? "Ultimo esito " + last.label + " · " + last.origin : "";
                cell.querySelector("small").textContent = [data.origin, data.report.direction, previous,
                    data.report.recurring ? "Problemi ricorrenti" : ""].filter(Boolean).join(" · ");
                cell.querySelector("span").textContent = data.label;
                for (const metric of row.querySelectorAll("[data-metric]")) {
                    const name = metric.dataset.metric;
                    const value = data.metrics.normal?.[name];
                    if (name === "finished") {
                        metric.textContent = last ? new Date(last.finished).toLocaleString("it-IT", {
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
            const history = document.querySelector("#stream-history");
            if (history.dataset.selection !== data.selection || history.dataset.revision !== data.revision) {
                history.dataset.selection = data.selection;
                history.dataset.revision = data.revision;
                history.dispatchEvent(new Event("streamchange"));
            }
            const {last, direction, problems, action} = data.report;
            const summary = [data.origin, direction];
            if (problems >= 3) summary.push("Problemi ricorrenti (" + problems + "/5)");
            if ((active || grade === "expired") && last) summary.push("Ultimo esito " + last.label + " · " + last.origin + " · " +
                new Date(last.finished).toLocaleString("it-IT"));
            const alternative = Array.from(url.options).find(o => o.dataset.key === data.alternative);
            const better = panel.querySelector("#better-stream");
            better.hidden = !alternative || active;
            if (alternative) {
                better.textContent = "Esamina lo stream migliore · " + (alternative.index + 1);
                better.onclick = () => { url.value = alternative.value; url.dispatchEvent(new Event("change")); };
            } else if (!active && action !== "Dettagli") {
                summary.push("Consiglio · " + (["unstable", "unsupported"].includes(grade) && url.options.length < 2 ?
                    "Cerca un altro indirizzo" : action === "Approfondisci" ? "Analisi di 5 minuti" : action));
            }
            panel.querySelector("#stream-summary").textContent = summary.filter(Boolean).join(" · ");
            gauge(metrics.live, active, grade);
            panel.dataset.grade = grade;
            panel.querySelector("#grade").textContent = data.label;
            actions.hidden = active;
            const deep = grade === "risk" || action === "Approfondisci";
            actions.querySelector('[data-mode="deep"]').classList.toggle("primary", deep && !alternative);
            actions.querySelector('[data-mode="repeat"]').classList.toggle("primary",
                ["missing", "unknown", "expired"].includes(grade) && !alternative);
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
            if (mode && (mode !== "auto" || !record.green)) {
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

        // Keep the other rows current after “Verifica tutti” without starting new tests.
        async function monitorOthers() {
            const pending = Object.values(records).filter(item => item.active && item !== records[url.value]);
            if (!pending.length) return;
            let changed = false;
            for (const item of pending) {
                const revision = item.revision;
                try {
                    const response = await fetch(panel.dataset.endpoint + "?selection=" + item.selection,
                        {signal: AbortSignal.timeout(8000)});
                    if (!response.ok) continue;
                    const data = await response.json();
                    if (item === records[url.value] || item.revision !== revision) continue;
                    Object.assign(item, data);
                    updateComparison(item);
                    changed ||= !item.active;
                } catch { /* Retry on the next pass. */ }
            }
            if (changed && !records[url.value].active && !actions.hidden) refresh();
            scheduleOthers();
        }
        let otherTimer;
        function scheduleOthers() {
            clearTimeout(otherTimer);
            if (document.querySelector("tr[data-stream]")) otherTimer = setTimeout(monitorOthers, 4000);
        }

        function selectStream() {
            scheduleOthers();
            if (risk) risk.checked = false;
            display(records[url.value]);
            refresh("auto");
        }

        url.addEventListener("change", selectStream);
        actions.querySelectorAll("button").forEach(button =>
            button.addEventListener("click", () => refresh(button.dataset.mode)));
        selectStream();
    }
}
