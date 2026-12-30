"""Opt-in Chromium journeys using local Django, synthetic media and real CSRF."""
import os
from contextlib import contextmanager
from unittest import skipUnless
from unittest.mock import patch

from django.conf import settings
from django.contrib.auth.models import Group
from django.contrib.staticfiles.testing import StaticLiveServerTestCase
from django.test import override_settings
from django.urls import reverse

from . import analysis_jobs, test_live_catalog
from .catalog import live_rows
from .management.commands.analyze_streams import work
from .models import EditorialEvent, FavoriteStation, Genre, Stream, WebIssue
from .roles import STAFF_GROUP


@skipUnless(os.getenv("RADIO_PORTAL_BROWSER_TESTS") == "1", "Requires local Chromium")
@override_settings(STREAM_STABILITY=True, SESSION_COOKIE_SECURE=False, CSRF_COOKIE_SECURE=False)
class PortalJourneys(StaticLiveServerTestCase):
    @contextmanager
    def browser(self, user, width):
        from playwright.sync_api import sync_playwright

        self.client.force_login(user)
        cookie = settings.SESSION_COOKIE_NAME
        errors = []
        with sync_playwright() as pw:
            browser = pw.chromium.launch()
            page = browser.new_page(viewport={"width": width, "height": 850})
            page.set_default_timeout(5000)
            page.context.add_cookies([dict(name=cookie, value=self.client.cookies[cookie].value,
                                           url=self.live_server_url)])
            page.on("pageerror", lambda exc: errors.append(str(exc)))
            page.route("**/*", lambda route: route.continue_()
                       if route.request.url.startswith(self.live_server_url + "/") else route.abort())
            page.add_init_script("""
                const media = HTMLMediaElement.prototype;
                Object.defineProperty(media, 'src', {set(v){this.fake=v},get(){return this.fake}});
                Object.defineProperty(media, 'paused', {get(){return false}});
                Object.defineProperty(media, 'currentTime', {get(){return this.tick || 0}});
                media.play=async function(){this.dispatchEvent(new Event('playing'))};
            """)
            yield page
            browser.close()
        self.assertEqual(errors, [])

    def fits(self, page):
        self.assertTrue(page.evaluate("document.body.scrollWidth <= innerWidth"), page.url)

    def test_catalog_lifecycle(self):
        Group.objects.get_or_create(name=STAFF_GROUP)
        test_live_catalog.LiveCatalogTests.setUpTestData.__func__(type(self))
        Genre.objects.get_or_create(name="Rock", defaults={"family": "Rock"})
        Genre.objects.get_or_create(name="Synth Pop", defaults={"family": "Pop", "synonyms": ["Synthpop"]})
        enqueue = analysis_jobs.enqueue

        def measure(*args, **kwargs):
            job = enqueue(*args, **kwargs)
            with patch("radio.management.commands.analyze_streams.run_measurement",
                       return_value={"grade": "good"}):
                work()
            job.refresh_from_db()
            return job

        with patch.object(analysis_jobs, "enqueue", measure), self.browser(self.editor, 1280) as page:
            page.goto(self.live_server_url + reverse("ops_sources") + "?q=Fonte")
            page.locator('a[href*="' + reverse("ops_source", args=[self.source.pk]) + '"]').first.click()
            page.wait_for_selector('#stability[data-grade=good]')
            self.assertEqual(page.input_value("[name=heard]"), "")
            page.click("#source-add")
            page.wait_for_selector(".source-publications")
            page.goto(self.live_server_url + reverse("ops_index"))
            page.click(".health-grid .stable")
            page.wait_for_selector(".task-row a:has-text('Dettagli')")
            page.goto(self.live_server_url + reverse("ops_index"))
            page.locator("form[action*='group=missing'] button").first.click()
            page.wait_for_selector(".task-progress")
            page.set_viewport_size({"width": 375, "height": 850})
            search = page.locator(".genre-picker:not(.language-picker) input[type=search]")
            search.fill("synthpop")
            page.check('.genre-picker input[value="Synth Pop"]')
            search.fill("rock")
            page.check('.genre-picker input[value="Rock"]')
            page.click('[aria-label="Rimuovi Rock"]')
            self.assertEqual(page.input_value("#id_genre"), "Synth Pop")
            self.assertFalse(page.is_visible("#id_genre"))
            self.fits(page)
            page.click("button:has-text('Salva e continua')")
            page.wait_for_selector("text=Catalogo aggiornato")
            page.wait_for_selector(".health-grid")
            page.goto(self.live_server_url + reverse("ops_quick"))
            page.check("[name=ids]")
            page.select_option("[name=field]", "genre")
            page.fill(".genre-picker input[type=search]", "rock")
            page.check('.genre-picker input[value="Rock"]')
            self.fits(page)
            page.click("[value=preview]")
            page.click("button:has-text('Conferma modifiche')")
            page.wait_for_selector("#bulk")
            page.check("[name=ids]")
            page.select_option("[name=field]", "region")
            page.fill("[name=value]", "Lazio")
            page.click("[value=preview]")
            page.click("button:has-text('Conferma modifiche')")
            page.wait_for_selector("#bulk")
            page.goto(self.live_server_url + reverse("ops_history"))
            page.locator("[name=event]").first.click()
            page.click("button:has-text('Conferma ripristino')")
            page.wait_for_selector("#bulk")
        self.assertEqual(EditorialEvent.objects.count(), 4)
        self.assertEqual(live_rows("web")[1][0]["genre"], "Synth Pop,Rock")
        self.assertFalse(live_rows("web")[1][0].get("region"))
        self.source.refresh_from_db()
        pk = self.source.station_id
        with self.browser(self.listener, 375) as page:
            page.goto(self.live_server_url + "/?q=Fonte&country=IT")
            page.click("#stations .listen")
            page.click("#stations .favorite")
            page.wait_for_selector('#stations .favorite[aria-pressed=true]')
            page.evaluate("""() => {const a=document.querySelector('audio');
                for(let i=1;i<=12;i++){a.tick=i;a.dispatchEvent(new Event('timeupdate'))}}""")
            self.fits(page)
            page.goto(self.live_server_url)
            page.wait_for_selector("#recent li")
            page.click("#stations .report-station")
            page.select_option("#issue-form select", "buffer")
            page.click("#issue-form button")
            page.wait_for_selector("#issue-form p:has-text('inviata')")
            self.fits(page)
        self.assertEqual(FavoriteStation.objects.count(), 1)
        alt = Stream.objects.create(station_id=pk, url="https://example.test/alternative", priority=9)
        with patch.object(analysis_jobs, "enqueue", measure), self.browser(self.editor, 375) as page:
            inbox = self.live_server_url + reverse("ops_inbox")
            page.goto(inbox)
            page.click("button[value=working]")
            page.click("a:has-text('Speed Test e alternative')")
            page.select_option("#source-url", alt.url)
            page.click("#source-play")
            page.wait_for_selector('#stability[data-grade=good]')
            page.wait_for_selector('.selected-stream [data-grade=good]')
            self.assertIn("Buona", page.inner_text(".selected-stream"))
            page.click("#stream-history summary")
            page.click(".measurements summary")
            page.wait_for_selector(".measurements .technical")
            self.assertIn("Apertura scheda", page.inner_text(".measurements"))
            self.fits(page)
            page.click("#source-add")
            page.wait_for_selector("text=Stream principale aggiornato")
            page.goto(inbox)
            page.wait_for_selector("text=Lo stream è cambiato")
            page.click("button[value=resolved]")
            page.wait_for_selector("text=Nessuna segnalazione")
        self.assertEqual(live_rows("web")[1][0]["streams"][0]["url"], alt.url)
        self.assertIsNotNone(WebIssue.objects.get().closed)

    def test_listen_stop_change_and_risk(self):
        Group.objects.get_or_create(name=STAFF_GROUP)
        test_live_catalog.LiveCatalogTests.setUpTestData.__func__(type(self))
        path = reverse("ops_source", args=[self.source.pk])
        with self.browser(self.editor, 375) as page:
            page.goto(self.live_server_url + path)
            page.wait_for_selector('#stability[data-grade=queued]')
            self.assertTrue(page.is_disabled("#source-add"))
            self.assertEqual(page.locator("#source-add").evaluate("b=>getComputedStyle(b).cursor"), "not-allowed")
            self.fits(page)
            page.click("#source-play")
            page.click("#source-stop")
            self.assertTrue(page.is_disabled("#source-add"))
            page.check("[name=accept_risk]")
            self.assertTrue(page.is_enabled("#source-add"))
            page.select_option("#source-url", self.source.url)
            self.assertTrue(page.is_disabled("#source-add"))
            self.assertFalse(page.is_checked("[name=accept_risk]"))
            page.wait_for_selector('#stability[data-grade=queued]')
            page.click("#source-play")
            page.click("#source-stop")
            page.check("[name=accept_risk]")
            page.click("#source-add")
            page.wait_for_selector(".source-publications")
            page.click(".source-publications .withdraw summary")
            page.click(".source-publications button.danger")
            page.wait_for_selector(".source-publications", state="detached")
        self.source.refresh_from_db()
        self.assertTrue(self.source.station.withdrawn)
        self.assertEqual(self.source.published_url, self.source.url)

    def test_editor_preview_and_return(self):
        from .catalog import update_catalog
        from .models import Station

        Group.objects.get_or_create(name=STAFF_GROUP)
        test_live_catalog.LiveCatalogTests.setUpTestData.__func__(type(self))
        station = Station.objects.create(name="Prova locale", kind="web", country="IT")
        Stream.objects.create(station=station, url="https://example.test/stream")
        update_catalog([station])
        with self.browser(self.editor, 1280) as page:
            listing = self.live_server_url + reverse("ops_stations") + "?q=Prova&state=online"
            page.goto(listing)
            page.click(".open-card")
            page.wait_for_selector("#completion:has-text('50%')")
            self.assertFalse(page.is_visible(".save-bar"))
            page.fill("#id_name", "Nome provvisorio")
            page.wait_for_selector("#station-preview h3:has-text('Nome provvisorio')")
            self.assertIn("Nome", page.inner_text("#dirty-state"))
            page.fill("#id_name", "Prova locale")
            self.assertFalse(page.is_visible(".save-bar"))
            for width in (1280, 1024, 768, 375):
                page.set_viewport_size({"width":width,"height":850})
                self.fits(page)
            page.click('[data-check=language] button')
            self.assertTrue(page.locator(".language-picker input[type=search]").evaluate("el=>el===document.activeElement"))
            page.click(".back a")
            page.wait_for_selector(".returned")
            self.assertEqual(page.url, listing)
            page.goto(self.live_server_url + "/?station=" + str(station.pk))
            page.wait_for_selector("#back-to-catalog")
            self.assertEqual(page.locator("#stations .tile").count(), 1)
            self.assertIn("Prova locale", page.inner_text("#stations"))

    def test_staff_confirmation_cancel_and_accept(self):
        from .catalog import update_catalog
        from .models import Station

        Group.objects.get_or_create(name=STAFF_GROUP)
        test_live_catalog.LiveCatalogTests.setUpTestData.__func__(type(self))
        stations = [Station.objects.create(name="Radio coppia", kind="web") for _ in range(2)]
        for station in stations:
            Stream.objects.create(station=station, url=f"https://example.test/{station.pk}")
        update_catalog(stations)
        with self.browser(self.editor, 375) as page:
            page.goto(self.live_server_url + reverse("ops_pairs"))
            page.click("button[value=ignore]")
            page.wait_for_selector("dialog[open]")
            self.fits(page)
            page.keyboard.press("Escape")
            self.assertTrue(page.is_visible("button[value=ignore]"))
            page.click("button[value=ignore]")
            page.click("dialog button[value=confirm]")
            page.wait_for_selector("text=Nessuna corrispondenza da verificare")
            page.wait_for_selector(".staff-notices .success")
        self.assertEqual(len(live_rows("web")[1]), 2)

    def test_staff_table_panel_and_logo(self):
        from io import BytesIO
        from PIL import Image
        from .catalog import update_catalog
        from .models import Station

        Group.objects.get_or_create(name=STAFF_GROUP)
        test_live_catalog.LiveCatalogTests.setUpTestData.__func__(type(self))
        station = Station.objects.create(name="Radio test", kind="web", country="IT")
        Stream.objects.create(station=station, url="https://example.test/stream")
        update_catalog([station])
        image = BytesIO()
        Image.new("RGB", (380, 240), "blue").save(image, "PNG")
        with self.browser(self.editor, 1280) as page:
            page.goto(self.live_server_url + reverse("ops_stations"))
            page.click("button[data-mode=table]")
            page.click(".directory-table [data-open]")
            frame = page.frame_locator("#drawer iframe")
            frame.locator("#id_name").fill("Test modificato")
            frame.locator("#id_city").fill("Milano")
            frame.get_by_role("button", name="Usa Lombardia").click()
            self.assertEqual(frame.locator("#id_region").input_value(), "Lombardia")
            frame.locator("#id_thumbnail").set_input_files(dict(name="test.png", mimeType="image/png", buffer=image.getvalue()))
            frame.locator("[data-fill]").click()
            frame.locator("[data-use]").click()
            frame.locator(".save-bar button.primary").click()
            frame.locator(".saved-panel").wait_for()
            self.assertEqual(frame.locator("#source-add").count(), 0)
            page.click("[data-close]")
            page.wait_for_selector("#drawer",state="hidden")
            page.wait_for_selector(".directory-table button:has-text('Test modificato')")
            for width in (1920,1280,1024,768,375):
                page.set_viewport_size({"width":width,"height":850})
                self.fits(page)
            page.goto(self.live_server_url + reverse("ops_sources"))
            page.click(".tile [data-open]")
            frame.locator("#source-play").wait_for()
            self.assertEqual(frame.locator("#source-add").count(), 0)
            self.assertTrue(frame.locator("body").evaluate("el=>el.scrollWidth<=innerWidth"))
            page.keyboard.press("Escape")
            page.wait_for_selector("#drawer",state="hidden")
        station.refresh_from_db()
        self.assertEqual(station.region, "Lombardia")
        self.assertEqual(Image.open(BytesIO(bytes(station.logo))).size, (192,192))

    def test_table_cross_page_navigation(self):
        from .models import Station

        Group.objects.get_or_create(name=STAFF_GROUP)
        test_live_catalog.LiveCatalogTests.setUpTestData.__func__(type(self))
        Station.objects.bulk_create([Station(name=f"Demo {i:02}",kind="web") for i in range(26)])
        with self.browser(self.editor, 1024) as page:
            page.goto(self.live_server_url+reverse("ops_stations")+"?state=draft&size=25")
            page.click("button[data-mode=table]")
            page.locator("tbody input[type=checkbox]").first.check()
            page.locator(".directory-table [data-open]").last.click()
            frame=page.frame_locator("#drawer iframe")
            frame.locator("h2:has-text('Demo 24')").wait_for()
            page.click("[data-next]")
            frame.locator("h2:has-text('Demo 25')").wait_for()
            self.assertTrue(page.is_disabled("[data-next]"))
            page.click("[data-prev]")
            frame.locator("h2:has-text('Demo 24')").wait_for()
            page.go_back()
            page.wait_for_selector("#drawer",state="hidden")
            page.goto(self.live_server_url+reverse("ops_stations")+"?state=draft&size=25&page=2")
            page.wait_for_selector("#table-selection [role=status]:has-text('1 selezionata')")
