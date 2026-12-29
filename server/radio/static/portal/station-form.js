"use strict";

const stationKind = document.querySelector("#id_kind");
function showStationFields() {
    for (const section of document.querySelectorAll("[data-web], [data-fm]")) {
        section.hidden = stationKind.value !== (section.hasAttribute("data-web") ? "web" : "fm");
    }
}
stationKind.addEventListener("change", showStationFields);
showStationFields();

const genreInput = document.querySelector("#id_genre");
if (genreInput) {
    const choices = JSON.parse(document.querySelector("#genre-options").textContent);
    const options = document.createElement("datalist");
    options.id = "genre-options-list";
    genreInput.after(options);
    genreInput.setAttribute("list", options.id);
    function suggestGenres() {
        const parts = genreInput.value.split(",");
        parts.pop();
        options.replaceChildren(...choices.filter(name => !parts.includes(name))
            .map(name => new Option(name, [...parts, name].join(","))));
    }
    genreInput.addEventListener("input", suggestGenres);
    suggestGenres();
}
