"use strict";

const editor = document.querySelector("#station-editor");
if (editor) {
    if (location.hash === "#logo-stazione") document.querySelector("#logo-stazione")?.closest("details")?.setAttribute("open", "");
    if (document.querySelector("#genre-options")) {
        const input = editor.elements.genre;
        const picker = createGenrePicker(input);
        picker.reset();
        const country = editor.elements.country;
        const regions = () => {
            if (country.value.toUpperCase() === "IT") editor.elements.region.setAttribute("list", "regions");
            else editor.elements.region.removeAttribute("list");
        };
        country.addEventListener("input", regions);
        regions();
        const language = editor.elements.language;
        language.hidden = true;
        const options = JSON.parse(document.querySelector("#language-options").textContent);
        const languages = createGenrePicker(language, options.map(name => ({family:"Lingue", name, synonyms:[]})), 40);
        languages.reset();
    }
    const bar = editor.querySelector(".save-bar");
    const discard = editor.querySelector("#discard");
    const preview = document.querySelector("#station-preview");
    const logo = document.querySelector('[name="thumbnail"]');
    const savedImage = document.querySelector("#logo-stazione img")?.src;
    const externalLogo = logo && logo.form !== editor;
    const value = name => editor.elements.namedItem(name)?.value?.trim() || "";
    const fields = [...editor.querySelectorAll(".edit-field, .stream-forms > fieldset")];
    const snapshot = field => JSON.stringify([...field.querySelectorAll("[name]")].map(el =>
        el.type === "checkbox" ? el.checked : el.value));
    const baseline = fields.map(snapshot);
    const invalid = editor.dataset.invalid === "1";
    let dirty = false;
    let pendingImage;
    if (preview) {
        preview.querySelector("details").open = matchMedia("(min-width: 62rem)").matches;
        for (const row of preview.querySelectorAll("[data-check]")) {
            row.querySelector("button").onclick = () => {
                const key = row.dataset.check;
                const target = key === "logo" ? logo : key === "streams" ? editor.querySelector('[name$="-url"]') || document.querySelector("#source-url") :
                    editor.querySelector('[data-field="' + key + '"] input:not([hidden]):not([type=hidden])');
                if (!target) return;
                for (let node = target; node; node = node.parentElement) if (node.tagName === "DETAILS") node.open = true;
                target.focus({preventScroll:true});
                target.scrollIntoView({block:"center"});
            };
        }
    }
    function drawPreview() {
        if (!preview) return;
        const name = value("name") || "Nome stazione";
        const image = pendingImage || savedImage;
        const art = document.createElement("div");
        if (image) {
            const img = new Image();
            img.alt = "";
            img.src = image;
            art.append(img);
        }
        decorateArt(art, name);
        preview.querySelector(".cover").replaceChildren(art);
        preview.querySelector("h3").textContent = name;
        const decade = editor.querySelector('[name=decade]:checked')?.closest("label")?.textContent.trim();
        preview.querySelector("p").textContent = stationCaption({
            city:value("city"), region:value("region"), country:value("country").toUpperCase(), genre:value("genre")
        }, decade);
        const streams = Boolean(document.querySelector("#source-url")) || [...editor.querySelectorAll('[name$="-url"]')].some(el => el.value.trim() &&
            !editor.elements.namedItem(el.name.replace(/url$/, "DELETE"))?.checked);
        const rows = preview.querySelectorAll("[data-check]");
        let count = 0;
        for (const row of rows) {
            const key = row.dataset.check;
            const present = Boolean(key === "logo" ? image : key === "streams" ? streams : value(key));
            row.querySelector("button").hidden = present;
            row.classList.toggle("complete", present);
            if (present) count++;
        }
        const percent = Math.round(count * 100 / rows.length);
        preview.querySelector("output").textContent = percent + "%";
        preview.querySelector("progress").value = percent;
        preview.querySelector("#preview-status").textContent = dirty || pendingImage ? "Modifiche non salvate" : "";
    }
    function update() {
        const changed = [];
        fields.forEach((field, i) => {
            const modified = snapshot(field) !== baseline[i];
            field.classList.toggle("modified", modified);
            if (modified) changed.push(field.dataset.label || field.querySelector("legend").textContent);
        });
        dirty = invalid || changed.length > 0;
        bar.classList.toggle("dirty", dirty);
        bar.hidden = !dirty && editor.dataset.existing === "1";
        for (const button of bar.querySelectorAll("button")) button.disabled = bar.hidden;
        discard.hidden = !dirty;
        editor.querySelector("#dirty-state").textContent = changed.length ?
            changed.length + (changed.length === 1 ? " modifica · " : " modifiche · ") + changed.join(", ") :
            invalid ? "Verifica i dati prima di salvare" : "";
        drawPreview();
    }
    logo?.addEventListener("change", () => {
        pendingImage = null;
        const file = logo.files[0];
        if (file) {
            const reader = new FileReader();
            reader.onload = () => { if (logo.files[0] === file) { pendingImage = reader.result; drawPreview(); } };
            reader.readAsDataURL(file);
        }
        update();
    });
    editor.addEventListener("input", update);
    editor.addEventListener("change", update);
    update();
    discard.onclick = () => { dirty = false; };
    let sending = false;
    document.addEventListener("submit", e => {
        if (e.defaultPrevented || e.target.method === "dialog") return;
        const loseFields = dirty && e.target !== editor;
        const loseLogo = externalLogo && logo.files.length && e.target !== logo.form;
        if ((loseFields || loseLogo) && !confirm("Le modifiche non salvate " +
            (loseFields && loseLogo ? "alla scheda e al logo" : loseFields ? "alla scheda" : "al logo") +
            " andranno perse. Continuare?")) {
            e.preventDefault();
            delete e.target.dataset.busy;
            e.submitter?.removeAttribute("aria-busy");
            return;
        }
        sending = true;
    });
    window.addEventListener("pageshow", () => { sending = false; update(); });
    document.addEventListener("panel-discard",()=>{ sending=true; });
    window.addEventListener("beforeunload", e => {
        if (!sending && (dirty || externalLogo && logo.files.length)) { e.preventDefault(); e.returnValue = true; }
    });
    editor.addEventListener("invalid", e => {
        for (let node = e.target; node; node = node.parentElement) {
            if (node.tagName === "DETAILS") node.open = true;
        }
    }, true);
}
