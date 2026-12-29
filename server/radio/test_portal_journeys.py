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
from .models import EditorialEvent, FavoriteStation, Stream, WebIssue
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
            page.click("#source-play")
            page.wait_for_selector('#stability[data-grade=good]')
            page.click("#source-add")
            page.wait_for_selector(".source-publications")
            page.goto(self.live_server_url + reverse("ops_quick"))
            page.check("[name=ids]")
            page.select_option("[name=field]", "region")
            page.fill("[name=value]", "Lazio")
            page.click("[value=preview]")
            page.click("button:has-text('Conferma modifiche')")
            page.wait_for_selector("#bulk")
            page.goto(self.live_server_url + reverse("ops_history"))
            page.click("[name=event]")
            page.click("button:has-text('Conferma modifiche')")
            page.wait_for_selector("#bulk")
        self.assertEqual(EditorialEvent.objects.count(), 2)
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
            self.fits(page)
            page.click("#source-add")
            page.wait_for_selector("text=Stream principale aggiornato")
            page.goto(inbox)
            page.wait_for_selector("text=Lo stream è cambiato")
            page.click("button[value=resolved]")
            page.wait_for_selector("text=Nessuna segnalazione")
        self.assertEqual(live_rows("web")[1][0]["streams"][0]["url"], alt.url)
        self.assertIsNotNone(WebIssue.objects.get().closed)
