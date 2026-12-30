"use strict";
const bulk = document.querySelector("#bulk");
const {field, mode, value} = bulk.elements;
const allResults = bulk.querySelector("[name=all]");
const choice = bulk.querySelector("#choice");
const vocab = JSON.parse(document.querySelector("#quick-values").textContent);
const genrePicker = createGenrePicker(value);
function configure() {
    const many = ["activity","mood","decade","genre","program_type","language"].includes(field.value);
    const options = many ? [["Aggiungi","add"],["Rimuovi","remove"],["Sostituisci","set"]] :
        [["Imposta","set"],["Compila solo se mancante","fill"],["Svuota","clear"]];
    mode.replaceChildren(...options.map(([text,key]) => new Option(text,key)));
    value.value = "";
    genrePicker.hidden = field.value !== "genre";
    value.hidden = Boolean(vocab[field.value]) || !genrePicker.hidden;
    choice.hidden = !vocab[field.value];
    genrePicker.reset();
    choice.multiple = many;
    choice.replaceChildren(...Object.entries(vocab[field.value] || {}).map(([key,text]) => new Option(text,key)));
}
configure();
field.addEventListener("change", configure);
const selectionKey = "web-bulk:" + bulk.dataset.operator + ":" + new URLSearchParams([...new URLSearchParams(location.search)].filter(([k])=>k!=="page"));
let selected = new Set();
try { selected = new Set(JSON.parse(sessionStorage.getItem(selectionKey) || "[]")); } catch {}
const checks = [...bulk.querySelectorAll("[name=ids]")];
function reflect() {
    for (const box of checks) {
        box.checked = allResults.checked || selected.has(box.value);
        box.disabled = allResults.checked;
    }
    const empty = !allResults.checked && !selected.size;
    document.querySelector("#bulk-options").hidden = empty;
    document.querySelector("#bulk-jump").hidden = empty;
    document.querySelector("#selected-total").textContent = allResults.checked ? "" :
        selected.size === 1 ? "1 selezionata" : selected.size + " selezionate";
    for (const button of bulk.querySelectorAll("[name=action], #unselect")) button.disabled = empty;
    try { sessionStorage.setItem(selectionKey, JSON.stringify([...selected])); } catch {}
}
for (const box of checks) box.addEventListener("change", () => {
    if (box.checked) selected.add(box.value); else selected.delete(box.value);
    reflect();
});
allResults.addEventListener("change", reflect);
document.querySelector("#unselect").onclick = () => { selected.clear(); allResults.checked=false; reflect(); };
reflect();
bulk.addEventListener("submit", () => {
    if (!choice.hidden) value.value = [...choice.selectedOptions].map(item => item.value).join(",");
    for (const box of checks) box.disabled = true;
    if (!allResults.checked) for (const id of selected) {
        const input = document.createElement("input");
        input.type="hidden"; input.name="ids"; input.value=id; bulk.append(input);
    }
    try { sessionStorage.removeItem(selectionKey); } catch {}
});
