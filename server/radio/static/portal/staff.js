"use strict";

const staffMenu = document.querySelector(".staff-menu");
const desktop = matchMedia("(min-width: 62rem)");
function fitMenu() { staffMenu.open = desktop.matches; }
fitMenu();
desktop.addEventListener("change", fitMenu);
const scrollKey = "staff-scroll:" + location.pathname + location.search;
try {
    const saved = sessionStorage.getItem(scrollKey);
    if (saved && !location.hash) window.scrollTo(0, Number(saved));
    sessionStorage.removeItem(scrollKey);
} catch {}
document.addEventListener("click", event => {
    if (!event.target.closest(".operations a")) return;
    try { sessionStorage.setItem(scrollKey, String(window.scrollY)); } catch {}
});
document.addEventListener("submit", event => {
    const button = event.submitter;
    if (!button || event.defaultPrevented) return;
    let message = button.dataset.confirm || event.target.dataset.confirm;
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
    if (message && !window.confirm(message)) {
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
