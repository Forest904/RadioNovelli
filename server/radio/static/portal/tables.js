"use strict";
(() => {
    const $ = (selector, node = document) => node.querySelector(selector);
    const all = (selector, node = document) => [...node.querySelectorAll(selector)];
    const modes = $("#view-switch"),
        prefs = $("#table-options"),
        grid = $("#staff-stations");
    const table = $("#directory-view"),
        form = $("#table-selection"),
        dialog = $("#drawer");
    const key = "selection:" + $(".operations").dataset.owner + ":" + modes.dataset.kind + ":";
    const filters = new URLSearchParams(location.search);
    for (const k of ["page", "order", "size"]) filters.delete(k);
    filters.sort();
    const storage = key + filters;
    let selected = new Set(),
        every = false,
        mode = modes.dataset.mode || "grid";
    try {
        const saved = JSON.parse(sessionStorage.getItem(storage));
        if (saved) {
            selected = new Set(saved.ids);
            every = saved.all;
        }
    } catch {}
    const status = $("[role=status]", form);

    function selection() {
        form.elements.all.checked = every;
        for (const box of all("tbody input", form)) {
            box.checked = every || selected.has(box.value);
            box.disabled = every;
        }
        status.textContent = every ? "Tutti selezionati" : selected.size === 1 ? "1 selezionata" : selected.size + " selezionate";
        for (const b of all("button[name=action]", form)) b.disabled = !every && !selected.size;
        form.elements.selection.value = JSON.stringify([...selected]);
        try {
            sessionStorage.setItem(storage, JSON.stringify({
                ids: [...selected],
                all: every
            }));
        } catch {}
    }
    form.onchange = e => {
        if (e.target.name === "all") every = e.target.checked;
        else if (e.target.checked) selected.add(e.target.value);
        else selected.delete(e.target.value);
        selection();
    };
    $("[data-clear]").onclick = () => {
        every = false;
        selected.clear();
        selection();
    };
    selection();
    let pending = Promise.resolve();

    function display() {
        grid.hidden = mode === "table";
        table.hidden = !grid.hidden;
        grid.classList.toggle("compact", mode === "list");
        table.classList.toggle("dense", prefs.elements.compact.checked);
        for (const b of modes.children) b.setAttribute("aria-pressed", String(b.dataset.mode === mode));
        modes.hidden = false;
        for (const box of all("[name=column]", prefs))
            for (const cell of all('[data-col="' + box.value + '"]', form)) cell.hidden = !box.checked;
    }

    function save() {
        display();
        const data = new FormData(prefs);
        data.set("mode", mode);
        for (const box of all("[name=column]:not(:checked)", prefs)) data.append("hidden", box.value);
        pending = pending.then(async () => {
            const r = await fetch(prefs.action, {
                method: "POST",
                body: data,
                keepalive: true
            });
            if (!r.ok || r.redirected) throw new Error();
        }).catch(() => status.textContent = "Preferenze non salvate. Riprova.");
        return pending;
    }
    prefs.onchange = async e => {
        await save();
        if (e.target.name === "size") {
            const url = new URL(location.href);
            url.searchParams.set("size", e.target.value);
            url.searchParams.delete("page");
            location.assign(url);
        }
    };
    modes.onclick = e => {
        if (e.target.dataset.mode) {
            mode = e.target.dataset.mode;
            save();
        }
    };
    display();
    const search = $(".searchline");
    const chips = document.createElement("div");
    chips.className = "actions filter-chips";
    search.after(chips);
    for (const input of all("[name]", search)) {
        if (!input.value || input.type === "hidden") continue;
        const url = new URL(location.href);
        url.searchParams.delete(input.name);
        url.searchParams.delete("page");
        const chip = document.createElement("a");
        chip.href = url;
        chip.textContent = (input.selectedOptions?.[0]?.textContent || input.value) + " ×";
        chip.setAttribute("aria-label", "Rimuovi filtro " + chip.textContent);
        chips.append(chip);
    }
    const query = $("#ops-query").value.trim().toLowerCase();
    if (query)
        for (const name of all(".open-card strong, .directory-table button[data-open]")) {
            const text = name.textContent,
                offset = text.toLowerCase().indexOf(query);
            if (offset < 0) continue;
            const mark = document.createElement("mark");
            mark.textContent = text.slice(offset, offset + query.length);
            name.replaceChildren(text.slice(0, offset), mark, text.slice(offset + query.length));
        }
    const frame = $("iframe", dialog),
        note = $("p", dialog);
    const previous = $("[data-prev]", dialog),
        next = $("[data-next]", dialog),
        full = $("[data-full]", dialog);
    const total = Number(grid.dataset.total),
        size = Number(prefs.elements.size.value);
    let at, origin, controller, refresh = false;
    const cache = new Map();

    function collect(doc) {
        const list = $("#staff-stations", doc);
        const start = Number(list.dataset.start) - 1;
        all("[data-row]", list).forEach((row, i) => cache.set(start + i, {
            pk: row.dataset.row,
            panel: row.dataset.panel,
            href: $(".open-card", row).getAttribute("href")
        }));
    }
    collect(document);

    function release() {
        const doc = frame.contentDocument;
        if (doc?.querySelector("[data-saving]")) return false;
        if (doc?.querySelector(".save-bar.dirty,[data-pending]") &&
            !confirm("Le modifiche non salvate andranno perse. Continuare?")) return false;
        doc?.querySelector("audio")?.pause();
        doc?.dispatchEvent(new Event("panel-discard"));
        controller?.abort();
        return true;
    }

    function close() {
        if (!release()) return false;
        frame.contentWindow.location.replace("about:blank");
        dialog.close();
        all(".panel-current").forEach(el => el.classList.remove("panel-current"));
        origin?.focus();
        if (refresh) {
            history.replaceState(null, "", location.href);
            location.reload();
        }
        return true;
    }
    async function open(index) {
        if (index < 0 || index >= total || !release()) return;
        at = index;
        const active = new AbortController();
        controller = active;
        if (!dialog.open) {
            dialog.showModal();
            history.pushState({
                drawer: true
            }, "", location.href);
        }
        frame.hidden = true;
        full.hidden = true;
        note.textContent = "Caricamento…";
        previous.disabled = !index;
        next.disabled = index === total - 1;
        $("span", dialog).textContent = (index + 1) + " di " + total;
        try {
            if (!cache.has(index)) {
                const url = new URL(location.href);
                url.searchParams.set("page", Math.floor(index / size) + 1);
                url.searchParams.set("size", size);
                const r = await fetch(url, {
                    signal: active.signal
                });
                const html = await r.text();
                if (!r.ok || active.signal.aborted) throw new Error();
                collect(new DOMParser().parseFromString(html, "text/html"));
            }
            const item = cache.get(index);
            full.href = item.href;
            full.hidden = false;
            for (const row of all("[data-row]")) row.classList.toggle("panel-current", row.dataset.row === item.pk);
            frame.contentWindow.location.replace(item.panel);
        } catch {
            if (active.signal.aborted) return;
            note.textContent = "Caricamento non riuscito. ";
            const retry = document.createElement("button");
            retry.textContent = "Riprova";
            retry.onclick = () => open(index);
            note.append(retry);
        }
    }
    frame.onload = () => {
        if (!dialog.open || frame.contentWindow.location.pathname !== cache.get(at)?.panel) return;
        frame.hidden = false;
        note.textContent = frame.contentDocument.querySelector(".compact-editor") ? "" : "Scheda non disponibile. Riapri la pagina.";
    };
    document.addEventListener("click", e => {
        const trigger = e.target.closest("[data-open]");
        if (!trigger) return;
        origin = trigger;
        const entry = [...cache].find(([, item]) => item.pk === trigger.dataset.open);
        if (entry) open(entry[0]);
    });

    function dismiss() {
        if (close() && history.state?.drawer && !refresh) history.back();
    }
    dialog.oncancel = e => {
        e.preventDefault();
        dismiss();
    };
    $("[data-close]", dialog).onclick = dismiss;
    full.onclick = e => {
        if (!release()) e.preventDefault();
    };
    previous.onclick = () => open(at - 1);
    next.onclick = () => open(at + 1);
    window.addEventListener("popstate", () => {
        if (dialog.open && !close()) history.pushState({
            drawer: true
        }, "", location.href);
    });
    window.addEventListener("message", e => {
        if (e.origin !== location.origin || e.source !== frame.contentWindow || !dialog.open) return;
        if (e.data === "close-panel") dismiss();
        if (e.data === "panel-saved") {
            refresh = true;
            const item = cache.get(at);
            const name = frame.contentDocument.querySelector("#id_name")?.value;
            if (item && name && modes.dataset.kind === "stations")
                for (const node of all('[data-row="' + item.pk + '"] .open-card strong, tr[data-row="' + item.pk + '"] [data-open]'))
                    node.textContent = name;
        }
    });
})();