"use strict";

const stationKind = document.querySelector("#id_kind");
const genreInput = document.querySelector("#id_genre");
const picker = createGenrePicker(genreInput);
const genreLabel = document.querySelector('label[for="id_genre"]');
const savedGenres = {web: "", fm: "", [stationKind.value]: genreInput.value};
let previousKind = stationKind.value;

function showStationFields() {
    for (const section of document.querySelectorAll("[data-web], [data-fm]")) {
        section.hidden = stationKind.value !== (section.hasAttribute("data-web") ? "web" : "fm");
    }
    savedGenres[previousKind] = genreInput.value;
    previousKind = stationKind.value;
    genreInput.value = savedGenres[previousKind] || "";
    picker.hidden = previousKind !== "web";
    genreInput.hidden = !picker.hidden;
    if (genreLabel) genreLabel.hidden = !picker.hidden;
    if (!picker.hidden) picker.reset();
}
stationKind.addEventListener("change", showStationFields);
showStationFields();
