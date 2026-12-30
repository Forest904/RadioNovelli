"use strict";

const staffMenu = document.querySelector(".staff-menu");
const desktop = matchMedia("(min-width: 62rem)");
function fitMenu() { staffMenu.open = desktop.matches; }
fitMenu();
desktop.addEventListener("change", fitMenu);
const root = document.querySelector(".operations") || document.body;
const prefix = "staff:" + root.dataset.owner + ":";
const scrollKey = prefix + location.pathname + location.search;
const route = root.dataset.route;
const lists = ["ops_sources", "ops_stations", "ops_quality", "ops_quick", "ops_pairs", "ops_inbox"];
const isList = lists.includes(route) && !new URLSearchParams(location.search).has("work");
function remember(key, item) {
    try { sessionStorage.setItem(key, JSON.stringify(item)); } catch {}
}
function recall(key) {
    try { return JSON.parse(sessionStorage.getItem(key)); } catch { return null; }
}
function restore() {
    const saved = recall(scrollKey);
    if (!saved || location.hash) return;
    remember(scrollKey, null);
    const link = [...root.querySelectorAll("a[href]")].find(a => a.href === saved.href);
    const row = link?.closest(".tile,.task-row,tr,.ops-card");
    window.scrollTo(0, saved.top);
    if (row) {
        row.classList.add("returned");
        setTimeout(() => row.classList.remove("returned"), 3000);
    } else if (saved.href && isList) {
        const note = document.createElement("p");
        note.setAttribute("role", "status");
        note.textContent = "La voce non compare più in questa pagina. I filtri sono rimasti invariati.";
        root.querySelector("h1").after(note);
    }
}
window.addEventListener("pageshow", restore);
document.addEventListener("click", event => {
    const link = event.target.closest(".operations a[href]");
    if (!link || link.origin !== location.origin || link.target || event.ctrlKey || event.metaKey) return;
    const detail = isList && link.closest(".tile,.task-row,tr,.ops-card") && link.pathname !== location.pathname;
    remember(scrollKey, {top:window.scrollY, href:detail ? link.href : ""});
    if (detail) remember(prefix + "parent:" + link.pathname, {path:location.pathname + location.search, route});
});
const parentView = recall(prefix + "parent:" + location.pathname);
if (!isList && parentView && lists.includes(parentView.route) && /^\/operazioni\/[a-z/-]+(\?|$)/.test(parentView.path)
        && document.referrer && [parentView.path.split("?")[0], location.pathname].includes(new URL(document.referrer).pathname)
        && !location.search.includes("work=") && !["ops_stations", "ops_sources", "ops_quality"].includes(parentView.route)) {
    const back = document.createElement("a");
    back.className = "button";
    back.href = parentView.path;
    back.textContent = "← Torna alla selezione";
    root.querySelector("h1").after(back);
}

const notices = document.querySelector(".notices");
if (notices) {
    notices.classList.add("staff-notices");
    for (const item of notices.querySelectorAll("li")) {
        const error = item.classList.contains("error");
        const success = item.classList.contains("success");
        if (error) item.setAttribute("role", "alert");
        item.prepend(error ? "✕ " : success ? "✓ " : item.classList.contains("warning") ? "⚠ " : "ⓘ ");
        const close = document.createElement("button");
        close.type = "button";
        close.textContent = "×";
        close.setAttribute("aria-label", "Chiudi notifica");
        close.onclick = () => {
            item.remove();
            if (!notices.children.length) notices.remove();
        };
        item.append(close);
        if (success && !item.querySelector("a")) setTimeout(() => {
            if (!item.matches(":hover,:focus-within")) close.click();
        }, 5000);
    }
}
const firstError = root.querySelector(".errorlist");
if (firstError) {
    for (let node = firstError; node; node = node.parentElement) if (node.tagName === "DETAILS") node.open = true;
    firstError.tabIndex = -1;
    firstError.focus();
}
const confirmation = document.createElement("dialog");
confirmation.className = "ops-card staff-confirm";
confirmation.setAttribute("aria-labelledby", "confirmation-title");
confirmation.innerHTML = '<h2 id="confirmation-title"></h2><p></p><form method="dialog" class="actions">' +
    '<button autofocus value="cancel">Annulla</button><button value="confirm"></button></form>';
root.append(confirmation);
let approvedButton;
function confirmAction(button, message) {
    confirmation.querySelector("h2").textContent = root.querySelector("h1")?.textContent || "Conferma operazione";
    confirmation.querySelector("p").textContent = message;
    const submit = confirmation.querySelector("[value=confirm]");
    submit.className = button.classList.contains("danger") ? "danger" : "primary";
    submit.textContent = button.textContent.trim();
    confirmation.returnValue = "";
    confirmation.onclose = () => {
        if (confirmation.returnValue !== "confirm") return;
        approvedButton = button;
        try { button.form.requestSubmit(button); } finally { approvedButton = null; }
    };
    confirmation.showModal();
}
document.addEventListener("submit", event => {
    if (event.target.method === "dialog") return;
    const button = event.submitter;
    if (!button || event.defaultPrevented) return;
    let message = button.closest("[data-confirm]")?.dataset.confirm || event.target.dataset.confirm;
    const elements = event.target.elements;
    if (elements.rollout_percent) {
        const cohort = elements.pilot_cohort.value;
        message += "\n" + (elements.active.checked ? "Attiva" : "Inattiva") +
            " · distribuzione " + elements.rollout_percent.value + "% · " +
            (cohort ? "gruppo pilota " + cohort : "tutti i gruppi");
    }
    if (elements.portal_role) {
        message += "\n" + elements.username.value + " · " + elements.portal_role.selectedOptions[0].text +
            (elements.is_active.checked ? " · attivo" : " · disattivato");
    }
    if (message && approvedButton !== button) {
        confirmAction(button, message);
        event.preventDefault();
        return;
    }
    if (event.target.dataset.busy) return event.preventDefault();
    event.target.dataset.busy = "1";
    button.setAttribute("aria-busy", "true");
});
window.addEventListener("pageshow", () => {
    document.querySelectorAll("form[data-busy]").forEach(form => delete form.dataset.busy);
    document.querySelectorAll("button[aria-busy]").forEach(button => button.removeAttribute("aria-busy"));
});
