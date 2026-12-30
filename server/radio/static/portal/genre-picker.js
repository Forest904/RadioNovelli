"use strict";

// Only the comma-separated selection is submitted. The search has no name.
function createGenrePicker(input, options = JSON.parse(document.querySelector("#genre-options").textContent), limit = 100) {
    const language = input.name === "language";
    const picker = document.createElement("div");
    picker.className = "genre-picker";
    picker.innerHTML = `
        <div class="genre-chips"></div>
        <input type="search" placeholder="Cerca un genere o un sinonimo" aria-label="Cerca un genere" autocomplete="off">
        <div class="genre-meter" role="status"></div>
        <div class="genre-families"></div>
        <p hidden>Nessun genere trovato. Puoi registrarlo in Generi musicali.</p>`;
    if (language) {
        picker.className += " language-picker";
        picker.querySelector("input").placeholder = "Cerca una lingua";
        picker.querySelector("input").setAttribute("aria-label", "Cerca una lingua");
        picker.querySelector("p").textContent = "Nessuna lingua trovata.";
    }
    input.after(picker);
    const search = picker.querySelector("input");
    const chips = picker.querySelector(".genre-chips");
    const meter = picker.querySelector(".genre-meter");
    const groups = picker.querySelector(".genre-families");
    const selected = new Set();
    const families = new Map();
    const names = new Map();
    const fold = text => text.normalize("NFD").replace(/\p{M}/gu, "").toLowerCase().trim();
    const length = values => [...[...values].join(",")].length;
    function draw() {
        chips.replaceChildren();
        for (const name of selected) {
            const chip = document.createElement("button");
            chip.type = "button";
            chip.textContent = name + (names.has(name.toLowerCase()) ? "" : " · Da rivedere") + " ×";
            chip.classList.toggle("legacy", !names.has(name.toLowerCase()));
            chip.setAttribute("aria-label", "Rimuovi " + name);
            chip.onclick = () => {
                selected.delete(name);
                input.dispatchEvent(new Event("change", {bubbles:true}));
                draw();
                search.focus();
            };
            chips.append(chip);
        }
        input.value = [...selected].join(",");
        let limited = false;
        for (const box of groups.querySelectorAll("input")) {
            box.checked = selected.has(box.value);
            box.disabled = !box.checked && length([...selected, box.value]) > limit;
            limited ||= box.disabled;
        }
        meter.textContent = selected.size + (language ? (selected.size === 1 ? " lingua · " : " lingue · ") : (selected.size === 1 ? " genere · " : " generi · ")) + length(selected) + "/" + limit + " caratteri" +
            (limited ? " · Le opzioni disabilitate superano il limite." : "");
    }
    const compare = new Intl.Collator("it", {sensitivity: "base"}).compare;
    options.sort((a, b) => Number(a.family === "Altri generi") - Number(b.family === "Altri generi") ||
        compare(a.family, b.family) || compare(a.name, b.name));
    for (const {family, name, synonyms} of options) {
        for (const term of [name, ...synonyms]) names.set(term.toLowerCase(), name);
        if (!families.has(family)) {
            const details = document.createElement("details");
            const summary = document.createElement("summary");
            summary.textContent = family;
            details.append(summary);
            families.set(family, details);
            groups.append(details);
        }
        const label = document.createElement("label");
        const box = document.createElement("input");
        box.type = "checkbox";
        box.value = name;
        box.onchange = () => {
            if (box.checked) selected.add(name);
            else selected.delete(name);
            draw();
        };
        label.append(box, name);
        label.dataset.search = fold([family, name, ...synonyms].join(" "));
        families.get(family).append(label);
    }
    function filter() {
        const query = fold(search.value);
        for (const details of families.values()) {
            for (const label of details.querySelectorAll("label")) {
                label.hidden = !label.dataset.search.includes(query);
            }
            details.hidden = !details.querySelector("label:not([hidden])");
            details.open = query ? !details.hidden : !!details.querySelector("input:checked");
        }
        picker.querySelector("p").hidden = !!groups.querySelector("details:not([hidden])");
        groups.scrollTop = 0;
    }
    search.oninput = filter;
    search.onkeydown = event => {
        if (event.key === "Enter") event.preventDefault();
    };
    picker.reset = () => {
        selected.clear();
        for (const term of input.value.split(",").map(s => s.trim()).filter(Boolean)) {
            selected.add(names.get(term.toLowerCase()) || term);
        }
        search.value = "";
        draw();
        filter();
    };
    return picker;
}
