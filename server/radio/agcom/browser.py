"""Playwright adapter for the public UI and its official download action."""
import asyncio
import json
from contextlib import asynccontextmanager
from dataclasses import dataclass
from pathlib import Path
import re
import tempfile
import time

from django.conf import settings

from .geography import PROVINCES, REGIONS
from .workbook import MAX_BYTES, MAX_COUNT, InvalidExport

PORTAL = "https://catastofrequenze.agcom.it/catasto/pubblico"
NAVIGATION_MS = 30_000
SEARCH_MS = 90_000
DOWNLOAD_MS = 120_000
REQUEST_GAP = 2


class PortalError(InvalidExport):
    pass


class TransientPortalError(PortalError):
    pass


class RegionalLimit(PortalError):
    def __init__(self, total=None):
        super().__init__("Il portale ha segnalato un limite per l’area")
        self.total = total


@dataclass(frozen=True)
class Result:
    count: int
    name: str = ""
    content: bytes = b""


def load_profile(path=None):
    path = path or settings.AGCOM_PROFILE
    if not path:
        raise PortalError("Profilo del portale non configurato. Eseguire il collaudo con Playwright")
    try:
        with Path(path).open(encoding="utf-8") as source:
            profile = json.load(source)
        selectors = profile["selectors"]
        for key in ("types", "fm", "region", "province", "search", "busy", "total", "empty",
                    "limit", "error", "select_all", "export"):
            if not isinstance(selectors[key], str) or not selectors[key]:
                raise ValueError(f"selettore mancante: {key}")
        if set(profile["regions"]) != set(REGIONS):
            raise ValueError("mappa delle 20 regioni incompleta")
        values = profile["regions"].values()
        if any(not isinstance(value, str) or not value for value in values) or len(set(values)) != len(REGIONS):
            raise ValueError("valori delle regioni ambigui")
        if set(profile["provinces"]) != set(REGIONS):
            raise ValueError("mappa delle province incompleta")
        if not isinstance(profile["province_all"], str):
            raise ValueError("valore dell’opzione tutte le province non valido")
        for code, provinces in PROVINCES.items():
            options = profile["provinces"][code]
            values = options.values()
            if (set(options) != set(provinces) or len(set(values)) != len(provinces)
                    or any(not isinstance(value, str) or not value for value in values)):
                raise ValueError(f"valori provinciali incompleti o ambigui in {code}")
            if profile["province_all"] in options.values():
                raise ValueError(f"opzione tutte le province ambigua in {code}")
        regex = re.compile(profile["total_pattern"])
        if "count" not in regex.groupindex:
            raise ValueError("total_pattern richiede il gruppo count")
        if (not isinstance(profile["force_provincial"], list)
                or set(profile["force_provincial"]) - REGIONS.keys()):
            raise ValueError("regioni provinciali sconosciute")
        return profile
    except (OSError, KeyError, TypeError, ValueError, AttributeError, re.error) as exc:
        raise PortalError(f"Profilo del portale non valido: {exc}") from exc


@asynccontextmanager
async def browser_context():
    try:
        from playwright.async_api import Error as PlaywrightError, async_playwright
    except ImportError as exc:
        raise PortalError("Installare le dipendenze del worker AGCOM") from exc

    with tempfile.TemporaryDirectory(prefix="radio4g-agcom-") as temporary:
        async with async_playwright() as playwright:
            try:
                browser = await playwright.chromium.launch(
                    headless=True, chromium_sandbox=True, downloads_path=temporary,
                )
            except PlaywrightError as exc:
                raise PortalError("Avvio di Chromium non riuscito. Verificare dipendenze e sandbox") from exc
            try:
                context = await browser.new_context(locale="it-IT", accept_downloads=True)
                try:
                    yield context, Path(temporary)
                finally:
                    await context.close()
            finally:
                await browser.close()


async def open_portal(page, url=PORTAL):
    from playwright.async_api import Error as PlaywrightError

    try:
        response = await page.goto(url, wait_until="domcontentloaded", timeout=NAVIGATION_MS)
    except PlaywrightError as exc:
        if any(code in str(exc) for code in ("ERR_CONNECTION_RESET", "ERR_CONNECTION_CLOSED", "ERR_TIMED_OUT")):
            raise TransientPortalError("Connessione al portale interrotta") from exc
        raise
    if response is None:
        raise PortalError("Navigazione senza risposta del portale")
    if response.status >= 500:
        raise TransientPortalError(f"Portale HTTP {response.status}")
    if response.status >= 400:
        raise PortalError(f"Portale HTTP {response.status}")
    return response


async def probe():
    """Report form controls for porting the adapter, without launching a search."""
    async with browser_context() as (context, _):
        page = await context.new_page()
        await open_portal(page)
        controls = page.locator("input, select, button, [role=button], [role=combobox]")
        await controls.filter(visible=True).first.wait_for(state="visible", timeout=NAVIGATION_MS)
        return await controls.evaluate_all("""nodes => nodes.map(node => ({
            tag: node.tagName, type: node.getAttribute('type'), id: node.id,
            role: node.getAttribute('role'), name: node.getAttribute('name'),
            label: node.getAttribute('aria-label') || node.labels?.[0]?.innerText ||
                   (node.tagName === 'BUTTON' ? node.innerText : ''),
            options: node.tagName === 'SELECT' ? Array.from(node.options, option =>
                ({value: option.value, label: option.label})) : undefined
        }))""")


class Portal:
    def __init__(self, context, temporary, profile, url=PORTAL):
        self.context = context
        self.temporary = temporary
        self.profile = profile
        self.url = url
        self.last_request = 0

    async def acquire(self, region, province=""):
        from playwright.async_api import TimeoutError as PlaywrightTimeout

        pause = REQUEST_GAP - (time.monotonic() - self.last_request)
        if pause > 0:
            await asyncio.sleep(pause)
        self.last_request = time.monotonic()
        page = await self.context.new_page()
        try:
            await open_portal(page, self.url)
            return await self.search(page, region, province)
        except (PlaywrightTimeout, TimeoutError) as exc:
            raise TransientPortalError("Timeout in navigazione, ricerca o download") from exc
        finally:
            await page.close()

    async def search(self, page, region, province):
        from playwright.async_api import expect

        elements = {key: page.locator(value) for key, value in self.profile["selectors"].items()}
        await elements["fm"].wait_for(state="visible", timeout=NAVIGATION_MS)
        types = await elements["types"].all()
        if len(types) < 2 or await elements["fm"].and_(elements["types"]).count() != 1:
            raise PortalError("I controlli del tipo impianto sono cambiati")
        for control in types:
            await control.uncheck(timeout=NAVIGATION_MS)
        await elements["fm"].check(timeout=NAVIGATION_MS)
        await elements["region"].select_option(self.profile["regions"][region], timeout=NAVIGATION_MS)
        options = self.profile["provinces"][region]
        all_provinces = self.profile["province_all"]
        await expect(elements["province"].locator("option")).to_have_count(len(options) + 1, timeout=NAVIGATION_MS)
        actual = await elements["province"].locator("option").evaluate_all("options => options.map(o => o.value)")
        if set(actual) != {all_provinces, *options.values()}:
            raise PortalError("L’elenco delle province è cambiato")
        await elements["province"].select_option(options[province] if province else all_provinces, timeout=NAVIGATION_MS)
        if not await elements["fm"].is_checked() or await elements["types"].and_(page.locator(":checked")).count() != 1:
            raise PortalError("La ricerca richiede il solo filtro FM")
        # Every search opens a fresh page. The terminal markers must describe
        # this search rather than a previous result or the initial empty form.
        terminal = elements["total"].or_(elements["empty"]).or_(elements["limit"]).or_(elements["error"])
        for marker in ("total", "empty", "limit", "error"):
            if await elements[marker].is_visible():
                raise PortalError("Il portale mostra uno stato di risultato prima della ricerca")
        await elements["search"].click(timeout=NAVIGATION_MS)
        await terminal.filter(visible=True).first.wait_for(state="visible", timeout=SEARCH_MS)
        await elements["busy"].wait_for(state="hidden", timeout=SEARCH_MS)
        if await elements["error"].is_visible():
            raise PortalError("Il portale ha segnalato un errore")
        if await elements["limit"].is_visible():
            total = await self.total(elements["total"]) if await elements["total"].is_visible() else None
            raise RegionalLimit(total)
        if await elements["empty"].is_visible():
            if await elements["total"].is_visible() and await self.total(elements["total"]):
                raise PortalError("Risultato vuoto con conteggio positivo")
            return Result(0)
        count = await self.total(elements["total"])
        if not count:
            raise PortalError("Conteggio zero senza esito vuoto esplicito")
        if count > MAX_COUNT:
            raise RegionalLimit(count)
        await elements["select_all"].check(timeout=NAVIGATION_MS)
        async with page.expect_download(timeout=DOWNLOAD_MS) as pending:
            await elements["export"].click(timeout=NAVIGATION_MS)
        download = await pending.value

        async def original():
            error = await download.failure()
            if error:
                raise TransientPortalError(f"Download non completato: {error}")
            path = await download.path()
            if not 0 < path.stat().st_size <= MAX_BYTES:
                raise PortalError("Dimensione dell’export non valida")
            with tempfile.TemporaryDirectory(dir=self.temporary) as target:
                destination = Path(target) / "original.xls"
                await download.save_as(destination)
                return destination.read_bytes()

        try:
            content = await asyncio.wait_for(original(), timeout=DOWNLOAD_MS / 1000)
        except TimeoutError:
            await asyncio.wait_for(download.cancel(), timeout=5)
            raise
        return Result(count, download.suggested_filename, content)

    async def total(self, locator):
        label = (await locator.inner_text(timeout=NAVIGATION_MS)).strip()
        match = re.fullmatch(self.profile["total_pattern"], label)
        if not match:
            raise PortalError("Formato del conteggio totale inatteso")
        count = match.group("count")
        if not re.fullmatch(r"(?:[0-9]+|[0-9]{1,3}(?:[.\s][0-9]{3})+)", count):
            raise PortalError("Conteggio totale illeggibile")
        return int(re.sub(r"[.\s]", "", count))
