"""Opt-in Chromium replay with a local synthetic portal and real downloads."""
import asyncio
import json
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import os
from pathlib import Path
import tempfile
from threading import Thread
from unittest import skipUnless

from django.test import SimpleTestCase

from .agcom.browser import Portal, PortalError, RegionalLimit, load_profile
from .agcom.geography import PROVINCES
from .agcom.workbook import CountMismatch, parse
from .test_agcom import fixture

HTML = """<!doctype html><meta charset="utf-8">
<input type="checkbox" id="td" class="type" checked>
<input type="checkbox" id="fm" class="type">
<select id="region"><option value="">Regione</option><option value="12">Lazio</option></select>
<select id="province"><option value="">Tutte</option></select>
<button id="search" disabled>Cerca</button>
<p id="busy" hidden>Caricamento</p><p id="total" hidden></p>
<p id="empty" hidden>Nessun impianto</p><p id="limit" hidden>Limite</p><p id="error" hidden>Errore</p>
<table id="results" hidden><thead><tr><th><input type="checkbox" id="select-all"></th></tr></thead>
<tbody><tr><td>Pagina 1 di 2</td></tr></tbody></table>
<button id="export" disabled>Export</button>
<script>
const el = id => document.getElementById(id);
const mode = new URLSearchParams(location.search).get("mode");
el("region").onchange = () => {
  for (const province of ["FR", "LT", "RI", "RM", "VT"]) el("province").add(new Option(province, province));
  el("search").disabled = false;
};
el("search").onclick = () => {
  el("busy").hidden = false;
  requestAnimationFrame(() => {
    if (!el("fm").checked || el("td").checked) el("error").hidden = false;
    else if (mode === "limit") el("limit").hidden = false;
    else if (el("province").value === "VT") el("empty").hidden = false;
    else {
      el("total").textContent = `Impianti: ${el("province").value ? 1 : 2}`;
      el("total").hidden = el("results").hidden = false;
    }
    el("busy").hidden = true;
  });
};
el("select-all").onchange = () => { el("export").disabled = !el("select-all").checked; };
el("export").onclick = () => {
  const target = document.createElement("a");
  target.href = "/export/" + (el("province").value || (mode === "truncated" ? "rm" : "region"));
  target.click();
};
</script>""".encode()


class SyntheticPortal(BaseHTTPRequestHandler):
    def do_GET(self):
        if self.path.startswith("/forbidden"):
            self.send_error(403)
            return
        if self.path.startswith("/export/"):
            name = self.path.rsplit("/", 1)[-1].lower()
            self.send_response(200)
            self.send_header("Content-Type", "application/vnd.ms-excel")
            self.send_header("Content-Disposition", f'attachment; filename="{name}.xls"')
            data = fixture(name)
        else:
            self.send_response(200)
            self.send_header("Content-Type", "text/html; charset=utf-8")
            data = HTML
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    def log_message(self, *_):
        pass


@skipUnless(os.getenv("RADIO_AGCOM_BROWSER_TESTS") == "1", "requires installed Playwright Chromium")
class PlaywrightReplayTests(SimpleTestCase):
    def test_paged_download_empty_province_truncation_and_access_error(self):
        with ThreadingHTTPServer(("127.0.0.1", 0), SyntheticPortal) as server:
            thread = Thread(target=server.serve_forever, daemon=True)
            thread.start()
            try:
                with tempfile.TemporaryDirectory() as path:
                    asyncio.run(self.replay(f"http://127.0.0.1:{server.server_port}", Path(path)))
            finally:
                server.shutdown()
                thread.join()

    async def replay(self, url, temporary):
        from playwright.async_api import async_playwright

        selectors = {key: "#" + key.replace("_", "-") for key in (
            "fm", "region", "province", "search", "busy", "total", "empty", "limit", "error", "select_all", "export",
        )}
        profile_path = temporary / "profile.json"
        profile_path.write_text(json.dumps({
            "selectors": dict(selectors, types=".type"),
            "regions": {region: region for region in PROVINCES},
            "provinces": {region: {province: province for province in provinces} for region, provinces in PROVINCES.items()},
            "province_all": "", "total_pattern": r"Impianti: (?P<count>[0-9]+)", "force_provincial": [],
        }), encoding="utf-8")
        profile = load_profile(profile_path)
        async with async_playwright() as playwright:
            # This fixture is served from loopback only. Production enables the Chromium sandbox.
            browser = await playwright.chromium.launch(headless=True, downloads_path=temporary)
            try:
                context = await browser.new_context(accept_downloads=True)
                portal = Portal(context, temporary, profile, url)
                result = await portal.acquire("12")
                self.assertEqual((result.count, result.name, result.content), (2, "region.xls", fixture("region")))
                province = await portal.acquire("12", "RM")
                self.assertEqual(province.content, fixture("rm"))
                empty = await portal.acquire("12", "VT")
                self.assertEqual((empty.count, empty.content), (0, b""))
                truncated = await Portal(context, temporary, profile, url + "?mode=truncated").acquire("12")
                with self.assertRaises(CountMismatch):
                    parse(truncated.content, "12", "", truncated.count)
                with self.assertRaises(RegionalLimit):
                    await Portal(context, temporary, profile, url + "?mode=limit").acquire("12")
                with self.assertRaisesRegex(PortalError, "HTTP 403"):
                    await Portal(context, temporary, profile, url + "/forbidden").acquire("12")
            finally:
                await browser.close()
