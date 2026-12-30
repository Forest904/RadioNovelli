from django.urls import reverse

from .roles import role


def portal(request):
    context = {"portal_role": role(request.user)}
    if context["portal_role"] not in ("staff", "admin") or not request.path.startswith("/operazioni/"):
        return context
    from .models import WebIssue
    from .catalog import live_rows
    from .maintenance import missing_fields
    count = WebIssue.objects.filter(closed=None).count()
    context["open_issues"] = count
    missing = sum(bool(missing_fields(row)) for row in live_rows("web")[1])
    sections = [
        ("", [("Panoramica", "index", "")]),
        ("Catalogo radio", [
            ("Stazioni pubblicate", "stations", "?state=online"),
            ("Aggiungi stazioni", "sources", ""),
            ("Bozze", "stations", "?state=draft"),
            ("Stazioni ritirate", "stations", "?state=withdrawn"),
            ("Modifiche multiple", "quick", ""),
            ("Generi musicali", "genres", ""),
            ("Cronologia modifiche", "history", ""),
        ]),
        ("Manutenzione", [
            ("Qualità degli stream", "quality", ""),
            ("Schede da completare" + (f" · {missing}" if missing else ""), "quick", "?group=missing"),
            ("Possibili duplicati", "pairs", ""),
        ]),
        ("", [("Assistenza" + (f" · {count}" if count else ""), "inbox", "")]),
        ("Area tecnica", [
            ("Dispositivi", "devices", ""), ("Aggiornamenti software", "publications", ""),
            ("Stazioni FM", "fm", ""), ("Catasto AGCOM", "agcom", ""), ("Report tecnici", "support", ""),
        ]),
    ]
    if context["portal_role"] == "admin":
        sections.append(("Amministrazione", [("Account e permessi", "accounts", "")]))
    route = request.resolver_match.url_name.removeprefix("ops_")
    if getattr(request, "staff_fm", False):
        route = "fm"
    if route.startswith("agcom"):
        route = "agcom"
    if route.endswith("_add"):
        route = route.removesuffix("_add")
    route = {"account": "accounts", "publication": "publications", "device": "devices",
             "report": "support", "source": "sources", "station": "stations",
             "metadata": "stations", "compare": "stations"}.get(route, route)
    current = ""
    if route == "stations":
        state = getattr(request, "staff_state", request.GET.get("state", "online"))
        current = "?state=" + (state if state in ("withdrawn", "draft") else "online")
    if route == "quick" and request.GET.get("group") == "missing":
        current = "?group=missing"
    menu = []
    for group, links in sections:
        entries = []
        for label, key, query in links:
            url = reverse("ops_" + key) + query
            active = (key, query) == (route, current)
            if active:
                context.update(crumb=label, crumb_url=url, area=group)
            entries.append((label, url, active))
        menu.append((group, entries, any(active for _, _, active in entries)))
    context["staff_menu"] = menu
    return context
