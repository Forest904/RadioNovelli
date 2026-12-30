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
    let dirty = false;
    function warn() {
        dirty = true;
        bar.classList.add("dirty");
        discard.hidden = false;
        editor.querySelector("#dirty-state").textContent = "Modifiche non salvate";
    }
    editor.addEventListener("input", e => {
        if (e.target.type !== "search") warn();
    });
    editor.addEventListener("change", warn);
    discard.onclick = () => { dirty = false; };
    editor.addEventListener("submit", () => { dirty = false; });
    window.addEventListener("beforeunload", e => {
        if (dirty) { e.preventDefault(); e.returnValue = true; }
    });
    editor.addEventListener("invalid", e => {
        for (let node = e.target; node; node = node.parentElement) {
            if (node.tagName === "DETAILS") node.open = true;
        }
    }, true);
}
