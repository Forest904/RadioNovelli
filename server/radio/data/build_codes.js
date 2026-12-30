// Regenerate from Debian/Ubuntu iso-codes and Node's Italian Intl labels.
const fs = require("node:fs");
function codes(name) {
    return JSON.parse(fs.readFileSync("/usr/share/iso-codes/json/iso_" + name + ".json", "utf8"))[name];
}
const countries = codes("3166-1").map(row => row.alpha_2).sort();
fs.writeFileSync(__dirname + "/countries.txt", countries.join(" ") + "\n");
const display = new Intl.DisplayNames(["it"], {type:"language", fallback:"none"});
const labels = {};
for (const row of codes("639-2")) {
    if (!row.alpha_2) continue;
    const label = display.of(row.alpha_2);
    if (label) labels[row.alpha_2] = label[0].toUpperCase()+label.slice(1);
}
fs.writeFileSync(__dirname + "/languages.json", JSON.stringify(labels,null,2)+"\n");
