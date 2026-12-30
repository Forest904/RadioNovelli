"use strict";
{
    const panel = document.querySelector("#stream-history");
    const date = value => new Date(value).toLocaleString("it-IT");
    for (const time of document.querySelectorAll(".task-row time, [data-grade] time")) {
        const minutes = Math.floor((Date.now() - Date.parse(time.dateTime)) / 60000);
        const unit = minutes >= 1440 ? "day" : minutes >= 60 ? "hour" : "minute";
        const scale = {day:1440, hour:60, minute:1}[unit];
        time.title = date(time.dateTime);
        time.textContent = " " + new Intl.RelativeTimeFormat("it", {numeric:"auto"}).format(-Math.floor(minutes / scale), unit);
    }
    if (panel) {
        const content = panel.querySelector(".measurements");
        const status = panel.querySelector("[role=status]");
        let version = 0;
        function append(parent, tag, text = "") {
            const node = document.createElement(tag);
            node.textContent = text;
            parent.append(node);
            return node;
        }
        async function get(params) {
            const query = new URLSearchParams({selection: panel.dataset.selection, ...params});
            const response = await fetch(panel.dataset.endpoint + "?" + query, {signal: AbortSignal.timeout(8000)});
            if (!response.ok) throw new Error();
            return response.json();
        }
        function entry(item) {
            const row = append(content, "details");
            append(row, "summary", [date(item.finished), item.label, item.origin].join(" · "));
            const body = append(row, "div");
            let loaded = false;
            row.ontoggle = async () => {
                if (!row.open || loaded || !row.isConnected) return;
                loaded = true;
                body.textContent = "Caricamento…";
                try {
                    const data = await get({detail:item.id});
                    body.className = "technical";
                    body.textContent = "Avvio " + date(item.started) + " · Durata " + item.elapsed + " s su " +
                        item.duration + " s previsti";
                    if (data.codec) append(body, "p", data.codec + (data.bitrate ? " · " + data.bitrate + " kbps" : ""));
                    const errors = {timeout:"Tempo di attesa superato", network:"Errore di rete", interrupted:"Test interrotto",
                        gaps:"Interruzioni audio", end:"Stream terminato", superseded:"Test sostituito", unavailable:"Servizio non disponibile"};
                    if (data.reason) append(body, "p", errors[data.reason] || "Misura incompleta");
                    for (const [label, m] of [["Ordinaria", data.normal], ["Con ritardi", data.stress]]) {
                        if (!m) continue;
                        const seconds = value => value == null ? "—" : value.toLocaleString("it-IT") + " s";
                        append(body, "p", label + " · Avvio " + seconds(m.start) + " · Riserva minima " + seconds(m.minimum) +
                            " · Media " + seconds(m.mean) + " · Interruzioni " + m.gaps + " · Buffering " + seconds(m.buffering));
                    }
                } catch {
                    loaded = false;
                    body.textContent = "Dettagli non disponibili. Riapri per riprovare.";
                }
            };
        }
        async function load() {
            const current = ++version;
            content.replaceChildren();
            status.textContent = "";
            if (!panel.open || !panel.dataset.selection) return;
            status.textContent = "Caricamento…";
            try {
                const {records} = await get({});
                if (current !== version) return;
                status.textContent = records.length ? records.length + " test conclusi" : "Nessun test concluso negli ultimi 30 giorni.";
                const scored = records.filter(r => r.score);
                if (scored.length) {
                    const plot = append(content, "div");
                    plot.className = "test-plot";
                    plot.setAttribute("aria-hidden", "true");
                    for (const r of scored) {
                        const dot = append(plot, "i");
                        dot.title = date(r.finished) + " · " + r.label;
                        dot.style.left = Math.max(0, Math.min(100, 100 - (Date.now() - Date.parse(r.finished)) / 25920000)) + "%";
                        dot.style.bottom = (r.score * 25 - 12.5) + "%";
                        dot.style.backgroundColor = ["", "#ed6060", "#eca52a", "#36ba83", "#18aaae"][r.score];
                    }
                    append(content, "small", "30 giorni fa → oggi · Dal basso verso l’alto da Instabile a Eccellente. Solo test valutabili.");
                }
                records.slice(0, 5).forEach(entry);
                if (records.length > 5) {
                    const more = append(content, "button", "Mostra tutti (" + records.length + ")");
                    more.type = "button";
                    more.onclick = () => { more.remove(); records.slice(5).forEach(entry); };
                }
            } catch {
                if (current === version) status.textContent = "Storico non disponibile. Riapri per riprovare.";
            }
        }
        panel.ontoggle = load;
        panel.addEventListener("streamchange", load);
    }
}
