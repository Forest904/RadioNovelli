"use strict";
(() => {
    const $ = (s, root = document) => root.querySelector(s);
    const csrf = $('[name=csrfmiddlewaretoken]')?.value;
    const editor = $("#station-editor");
    if (editor && $(".compact-editor")) {
        $("#discard").onclick = e => {
            e.preventDefault();
            document.dispatchEvent(new Event("panel-discard"));
            location.replace(editor.action);
        };
    }

    function button(text, fn) {
        const b = document.createElement("button");
        b.type = "button";
        b.textContent = text;
        b.onclick = fn;
        return b;
    }

    function changed(el) {
        el.dispatchEvent(new Event("change", {
            bubbles: true
        }));
    }

    function datalist(input, id) {
        const list = document.createElement("datalist");
        list.id = id;
        input.after(list);
        input.setAttribute("list", id);
        return list;
    }
    async function geography() {
        const filter = $("#filter-country");
        const bulk = $("#bulk");
        if (!editor && !filter && !bulk) return;
        const res = await fetch("/operazioni/localita/");
        if (!res.ok) return;
        const {
            countries,
            regions
        } = await res.json();
        const names = new Intl.DisplayNames(["it"], {
            type: "region"
        });
        const title = code => [...code].map(c => String.fromCodePoint(c.charCodeAt(0) + 127397)).join("") + " " + names.of(code) + " · " + code;
        if (filter) {
            for (const o of filter.options)
                if (countries.includes(o.value)) o.textContent = title(o.value);
        }
        if (bulk) {
            const field = bulk.elements.field,
                input = bulk.elements.value;
            const list = datalist(input, "bulk-locations");

            function refresh() {
                list.replaceChildren();
                if (field.value === "country")
                    for (const code of countries) list.append(new Option(title(code), code));
                if (field.value === "region")
                    for (const r of regions) list.append(new Option(r, r));
            }
            field.addEventListener("change", refresh);
            input.addEventListener("input", async () => {
                if (field.value !== "city" || !input.value) return;
                const text = input.value;
                try {
                    const r = await fetch("/operazioni/localita/?city=" + encodeURIComponent(text));
                    const data = await r.json();
                    if (input.value === text && field.value === "city")
                        list.replaceChildren(...data.results.map(([n, p]) => new Option(n + " (" + p + ")", n)));
                } catch {
                    list.replaceChildren();
                }
            });
            refresh();
        }
        if (!editor || !$("#genre-options")) return;
        const {
            country,
            region,
            city
        } = editor.elements;
        const pick = document.createElement("input");
        pick.type = "search";
        pick.setAttribute("aria-label", "Paese per nome o codice");
        country.after(pick);
        const codes = datalist(pick, "iso-list");
        for (const code of countries) codes.append(new Option(title(code), title(code)));
        country.hidden = true;
        country.required = false;
        const label = $('label[for="' + country.id + '"]');
        pick.id = "country-search";
        if (label) label.htmlFor = pick.id;
        const show = () => {
            pick.value = countries.includes(country.value) ? title(country.value) : country.value;
        };
        show();
        pick.onfocus = () => pick.select();
        pick.oninput = () => {
            const text = pick.value.trim().toLowerCase();
            const code = countries.find(c => [c, names.of(c), title(c)].some(v => v.toLowerCase() === text));
            pick.setCustomValidity(code ? "" : "Seleziona un Paese.");
            country.value = code || "";
            country.dispatchEvent(new Event("input", {
                bubbles: true
            }));
        };
        pick.onchange = () => {
            if (country.value) show();
        };
        const regionsList = $("#regions") || datalist(region, "regions");
        regionsList.replaceChildren(...regions.map(r => new Option(r, r)));
        const cities = datalist(city, "municipalities");
        const hint = document.createElement("p");
        city.after(hint);
        let generation = 0;
        async function lookup() {
            const current = ++generation;
            hint.replaceChildren();
            cities.replaceChildren();
            if (country.value !== "IT") {
                if (regions.includes(region.value)) hint.textContent = "Verifica la regione italiana per il Paese selezionato.";
                return;
            }
            if (region.value && !regions.includes(region.value)) hint.textContent = "Regione italiana non riconosciuta.";
            if (!city.value) return;
            const params = new URLSearchParams({
                city: city.value,
                region: region.value
            });
            try {
                const response = await fetch("/operazioni/localita/?" + params);
                const {
                    results,
                    exact
                } = await response.json();
                if (current !== generation) return;
                for (const [name, province, r] of results) cities.append(new Option(province + " · " + r, name));
                if (exact.length && !exact.some(x => x[2] === region.value)) {
                    hint.textContent = region.value ? "Verifica la regione indicata. " : "Regione suggerita ";
                    for (const [name, province, r] of exact) hint.append(button("Usa " + r + " (" + province + ")", () => {
                        city.value = name;
                        region.value = r;
                        changed(region);
                    }));
                }
            } catch {
                if (current === generation) hint.textContent = "Elenco non disponibile. Inserisci il comune manualmente.";
            }
        }
        for (const el of [city, country, region]) {
            el.addEventListener("input", lookup);
            if (el !== city) el.addEventListener("change", lookup);
        }
        lookup();
    }
    geography().catch(() => {});
    for (const b of document.querySelectorAll("[data-ignore]")) b.onclick = async () => {
        try {
            const response = await fetch("/operazioni/ignora/", {
                method: "POST",
                body: new URLSearchParams({
                    key: b.dataset.ignore,
                    csrfmiddlewaretoken: csrf
                })
            });
            if (!response.ok || response.redirected) throw new Error();
            b.parentElement.remove();
        } catch {
            b.textContent = "Riprova";
        }
    };
    const apply = $("[data-apply]");
    if (apply) apply.onclick = () => {
        const proposals = JSON.parse($("#proposals").textContent);
        let n = 0;
        for (const check of document.querySelectorAll("#suggestions input:checked")) {
            const {
                field,
                value
            } = proposals[check.value];
            const controls = [...editor.querySelectorAll('[name="' + field + '"]')];
            if (!controls.length) continue;
            const first = controls[0];
            if (first.type === "checkbox") {
                if (controls.some(c => c.checked)) continue;
                controls.forEach(c => c.checked = value.includes(c.value));
            } else {
                if (first.value.trim()) continue;
                first.value = value;
                first.nextElementSibling?.reset?.();
            }
            changed(first);
            check.closest("div").remove();
            n++;
        }
        $("#suggestions [role=status]").textContent = n + " campi compilati. I valori esistenti sono stati mantenuti.";
    };
    const tool = $(".logo-tool");
    if (tool) {
        const input = $("input[type=file]", tool),
            status = $("[role=status]", tool),
            crop = $("[data-crop]", tool);
        const canvases = [...tool.querySelectorAll("canvas")],
            zoom = $("[type=range]", tool);
        let image, x = 0,
            y = 0,
            fill = false,
            revision = 0,
            candidate = false;

        function draw() {
            if (!image) return;
            candidate = true;
            tool.dataset.pending = "1";
            const scale = 192 * Number(zoom.value) / (fill ? Math.min : Math.max)(image.width, image.height);
            for (const canvas of canvases) {
                canvas.hidden = false;
                const ctx = canvas.getContext("2d");
                ctx.clearRect(0, 0, 192, 192);
                ctx.drawImage(image, 96 + x - image.width * scale / 2, 96 + y - image.height * scale / 2, image.width * scale, image.height * scale);
            }
            status.textContent = (Math.min(image.width, image.height) < 192 ? "Risoluzione inferiore a 192 px. " : "") + "Premi «Usa questo logo» per confermare.";
        }

        function reset() {
            x = y = 0;
            zoom.value = 1;
            draw();
        }

        function clear() {
            revision++;
            image = null;
            candidate = false;
            delete tool.dataset.pending;
            crop.hidden = true;
            canvases.forEach(c => c.hidden = true);
            input.value = "";
            changedInternal();
            status.textContent = "";
        }

        function changedInternal() {
            input.dispatchEvent(new CustomEvent("change", {
                bubbles: true,
                detail: "prepared"
            }));
        }
        async function load(file) {
            const current = ++revision;
            try {
                if (!file || file.size > 8 * 1024 * 1024 || !/^image\/(png|jpeg|webp|gif)$/.test(file.type)) throw new Error();
                const bitmap = await createImageBitmap(file);
                if (current !== revision) return;
                if (bitmap.width * bitmap.height > 12000000) throw new Error();
                image = bitmap;
                fill = false;
                crop.hidden = false;
                reset();
            } catch {
                if (current === revision) {
                    clear();
                    status.textContent = "Scegli un’immagine PNG, JPEG, GIF o WebP fino a 8 MB e 12 megapixel.";
                }
            }
        }
        input.addEventListener("change", e => {
            if (e.detail === "prepared") return;
            const file = input.files[0];
            input.value = "";
            if (file) load(file);
            else clear();
        }, true);
        tool.ondragover = e => e.preventDefault();
        tool.ondrop = e => {
            e.preventDefault();
            load(e.dataTransfer.files[0]);
        };
        document.addEventListener("paste", e => {
            if (e.clipboardData.files.length) {
                e.preventDefault();
                load(e.clipboardData.files[0]);
            }
        });
        $("[data-paste]", tool).onclick = async () => {
            try {
                const [item] = await navigator.clipboard.read();
                await load(await item.getType(item.types.find(t => t.startsWith("image/"))));
            } catch {
                status.textContent = "Usa Ctrl + V oppure scegli un file.";
            }
        };
        const remote = $("[data-fetch]", tool);
        if (remote) remote.onclick = async () => {
            const current = ++revision;
            remote.disabled = true;
            status.textContent = "Recupero in corso…";
            try {
                const response = await fetch(remote.dataset.fetch, {
                    method: "POST",
                    headers: {
                        "X-CSRFToken": csrf
                    },
                    signal: AbortSignal.timeout(12000)
                });
                if (!response.ok || response.redirected) throw new Error();
                const blob = await response.blob();
                if (current === revision) await load(blob);
            } catch {
                if (current === revision) status.textContent = "Logo non disponibile. Riprova o carica un file.";
            } finally {
                remote.disabled = false;
            }
        };
        for (const canvas of canvases) {
            canvas.tabIndex = 0;
            canvas.onpointerdown = e => canvas.setPointerCapture(e.pointerId);
            canvas.onpointermove = e => {
                if (!canvas.hasPointerCapture(e.pointerId)) return;
                x += e.movementX * 192 / canvas.clientWidth;
                y += e.movementY * 192 / canvas.clientHeight;
                draw();
            };
            canvas.onkeydown = e => {
                const delta = {
                    ArrowLeft: [-2, 0],
                    ArrowRight: [2, 0],
                    ArrowUp: [0, -2],
                    ArrowDown: [0, 2]
                } [e.key];
                if (delta) {
                    e.preventDefault();
                    x += delta[0];
                    y += delta[1];
                    draw();
                }
            };
        }
        zoom.oninput = draw;
        $("[data-fit]", tool).onclick = () => {
            fill = false;
            reset();
        };
        $("[data-fill]", tool).onclick = () => {
            fill = true;
            reset();
        };
        $("[data-revert]", tool).onclick = clear;
        $("[data-use]", tool).onclick = () => {
            const transfer = new DataTransfer();
            const bytes = Uint8Array.from(atob(canvases[0].toDataURL().split(",")[1]), c => c.charCodeAt(0));
            transfer.items.add(new File([bytes], "logo.png", {
                type: "image/png"
            }));
            input.files = transfer.files;
            candidate = false;
            delete tool.dataset.pending;
            changedInternal();
            status.textContent = "Logo pronto. Salva per applicarlo.";
        };
        input.form.addEventListener("submit", e => {
            if (candidate) {
                e.preventDefault();
                status.textContent = "Conferma il nuovo logo o ripristina quello precedente.";
                $("[data-use]", tool).focus();
            }
        });
        document.addEventListener("panel-discard", () => {
            candidate = false;
        });
        window.addEventListener("beforeunload", e => {
            if (candidate) {
                e.preventDefault();
                e.returnValue = true;
            }
        });
    }
    for (const input of document.querySelectorAll('#source-url, .stream-forms input[name$="-url"]')) {
        const copy = button("Copia URL", async () => {
            try {
                await navigator.clipboard.writeText(input.value);
                copy.textContent = "✓ Copiato";
            } catch {
                copy.textContent = "Copia manualmente";
                input.focus();
                input.select?.();
            }
            setTimeout(() => copy.textContent = "Copia URL", 2000);
        });
        input.after(copy);
    }
    document.addEventListener("keydown", e => {
        if (e.key === "Escape" && window.parent !== window) window.parent.postMessage("close-panel", location.origin);
        if (editor && (editor.dataset.existing === "1" || $(".compact-editor")) && (e.ctrlKey || e.metaKey) && e.key.toLowerCase() === "s") {
            e.preventDefault();
            const save = $(".save-bar button.primary", editor);
            if (save && !save.disabled && !$("dialog[open]")) save.click();
        }
    });
    if (editor && $(".compact-editor")) {
        const feedback = document.createElement("p");
        feedback.setAttribute("role", "alert");
        feedback.tabIndex = -1;
        $(".save-bar", editor).before(feedback);
        editor.addEventListener("submit", async e => {
            if (e.defaultPrevented) return;
            e.preventDefault();
            if (editor.dataset.saving) return;
            const submit = $(".save-bar button", editor);
            editor.dataset.saving = "1";
            submit.disabled = true;
            feedback.textContent = "Salvataggio…";
            try {
                const response = await fetch(editor.action, {
                    method: "POST",
                    body: new FormData(editor),
                    headers: {
                        Accept: "application/json"
                    },
                    signal: AbortSignal.timeout(15000)
                });
                const result = await response.json();
                if (result.saved) {
                    document.dispatchEvent(new Event("panel-discard"));
                    window.location.replace(editor.action + "?saved=1");
                    return;
                }
                feedback.textContent = Object.entries(result.errors).map(([field, errors]) =>
                    (editor.querySelector('[data-field="' + field + '"]')?.dataset.label || "Scheda") + " · " +
                    errors.map(err => err.message).join(" ")).join(" · ");
            } catch {
                feedback.textContent = "Salvataggio non confermato. Controlla la connessione e riprova.";
            }
            feedback.focus();
            delete editor.dataset.saving;
            submit.disabled = false;
        });
    }
    if (window.parent === window) {
        const top = button("↑ Torna in alto", () => window.scrollTo(0, 0));
        top.className = "to-top";
        top.hidden = true;
        document.body.append(top);
        window.addEventListener("scroll", () => top.hidden = scrollY < 900);
    } else if ($(".saved-panel")) window.parent.postMessage("panel-saved", location.origin);
})();