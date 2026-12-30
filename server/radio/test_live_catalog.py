from io import BytesIO
from uuid import uuid4

from django.contrib.auth.models import Group, User
from django.core.files.uploadedfile import SimpleUploadedFile
from django.test import TestCase, override_settings
from django.urls import reverse
from django.utils import timezone
from PIL import Image

from .analysis_jobs import fingerprint
from .access import confirm_operator_password
from .catalog import live_rows, update_catalog
from .models import DirectoryStation, FavoriteStation, Station, Stream
from .roles import STAFF_GROUP


@override_settings(STREAM_STABILITY=False)
class LiveCatalogTests(TestCase):
    @classmethod
    def setUpTestData(cls):
        cls.editor = User.objects.create_user("editor", password="old-editor", is_staff=True)
        cls.editor.groups.add(Group.objects.get(name=STAFF_GROUP))
        confirm_operator_password(cls.editor)
        cls.listener = User.objects.create_user("listener")
        cls.source = DirectoryStation.objects.create(
            stationuuid=uuid4(), name="Fonte verificata", country="IT", url="https://example.test/original",
            resolved_url="https://example.test/resolved", imported_at=timezone.now(),
        )

    def add(self, observed, url=None):
        return self.client.post(reverse("ops_source", args=[self.source.pk]), {
            "action": "add", "observed": observed, "stream_url": url or self.source.resolved_url,
            "heard": fingerprint(url or self.source.resolved_url), "accept_risk": "yes",
        })

    def test_source_publishes_only_confirmed_station_and_supports_retry(self):
        Station.objects.create(kind="web", name="Bozza pregressa")
        self.client.force_login(self.editor)
        path = reverse("ops_source", args=[self.source.pk])
        page = self.client.get(path)
        self.assertContains(page, self.source.url)
        self.assertContains(page, self.source.resolved_url)
        observed = page.context["observed"]
        self.assertRedirects(self.add(observed, self.source.url), path)
        self.source.refresh_from_db()
        self.assertEqual(self.source.published_url, self.source.url)
        revision, rows = live_rows("web")
        self.assertEqual([(row["id"], row["streams"][0]["url"]) for row in rows],
                         [(str(self.source.station_id), self.source.url)])
        self.assertEqual(self.add(observed, self.source.url).status_code, 302)
        self.assertEqual(live_rows("web")[0], revision)
        self.assertEqual(Station.objects.count(), 2)
        offer = self.client.get("/api/v1/sync", {"model": "Radio4G", "app": "test", "schema": 1})
        downloaded = self.client.get(offer.json()["catalogs"]["web"]["url"]).json()
        self.assertEqual(rows, downloaded["stations"])

    def test_changed_source_and_unprivileged_user_cannot_update_catalog(self):
        self.client.force_login(self.editor)
        path = reverse("ops_source", args=[self.source.pk])
        observed = self.client.get(path).context["observed"]
        DirectoryStation.objects.filter(pk=self.source.pk).update(resolved_url="https://example.test/changed")
        self.assertContains(self.client.post(path, {
            "action": "add", "observed": observed, "stream_url": self.source.url,
        }, follow=True), "Lo stream è cambiato")
        self.assertEqual(live_rows("web")[1], [])
        self.client.force_login(self.listener)
        self.assertEqual(self.add(observed).status_code, 403)

    def test_duplicate_source_leaves_live_station_unchanged(self):
        old = Station.objects.create(kind="web", name="Esistente")
        Stream.objects.create(station=old, url=self.source.url)
        update_catalog([old])
        revision, rows = live_rows("web")
        self.client.force_login(self.editor)
        page = self.client.get(reverse("ops_source", args=[self.source.pk]))
        self.assertContains(page, "è già in Esplora")
        self.assertNotContains(page, 'id="source-add"')
        self.assertEqual(self.add(page.context["observed"], self.source.url).status_code, 302)
        self.assertEqual(live_rows("web"), (revision, rows))

    def test_profile_favorites_survive_rename_and_can_be_removed_after_catalog_removal(self):
        station = Station.objects.create(kind="web", name="Prima")
        Stream.objects.create(station=station, url="https://example.test/saved")
        update_catalog([station])
        action = reverse("favorites_change", args=[station.pk])
        self.assertEqual(self.client.post(action, {"action": "add"}).status_code, 401)
        self.client.force_login(self.listener)
        for _ in range(2):
            self.assertEqual(self.client.post(action, {"action": "add"}).status_code, 204)
        self.assertEqual(FavoriteStation.objects.count(), 1)
        station.name = "Dopo"
        station.save(update_fields=["name"])
        update_catalog([station])
        profile = reverse("favorites_profile") + "?stations=1"
        self.assertEqual(self.client.get(profile).json()["stations"][0]["name"], "Dopo")
        self.client.force_login(self.editor)
        self.assertEqual(self.client.get(profile).json()["stations"], [])
        self.assertEqual(self.client.post(action, {"action": "remove"}).status_code, 204)
        self.client.force_login(self.listener)
        update_catalog(remove=[("web", station.pk)])
        station.delete()
        self.assertTrue(self.client.get(profile).json()["stations"][0]["removed"])
        self.assertEqual(self.client.post(action, {"action": "remove"}).status_code, 204)
        self.assertEqual(self.client.get(profile).json()["stations"], [])

    def test_staff_fm_save_and_failed_change_leave_database_and_snapshot_consistent(self):
        self.client.force_login(self.editor)
        fields = {
            "kind": "fm", "name": "Test FM", "country": "IT", "source": "Test", "rights": "Test",
            "frequencies_khz": "[101500]", "streams-TOTAL_FORMS": 0, "streams-INITIAL_FORMS": 0,
        }
        self.assertEqual(self.client.post(reverse("ops_fm_add"), fields).status_code, 302)
        item = Station.objects.get(name="Test FM")
        first = live_rows("fm")
        self.assertEqual(first[1][0]["frequencies_khz"], [101500])
        self.assertContains(self.client.post(reverse("ops_station", args=[item.pk]), {
            **fields, "name": "Nome non salvato", "frequencies_khz": "[80000]",
        }), "Frequenze FM non valide")
        self.assertEqual(live_rows("fm"), first)
        item.refresh_from_db()
        self.assertEqual(item.name, "Test FM")

    def test_badge_withdraws_from_list_and_detail_and_retains_identity(self):
        self.client.force_login(self.editor)
        path = reverse("ops_source", args=[self.source.pk])
        list_url = reverse("ops_sources") + "?q=Fonte&country=IT"
        detail_url = path + "?q=Fonte&country=IT"
        self.assertNotContains(self.client.get(list_url), "Conferma ritiro di")
        self.assertEqual(self.add(self.client.get(path).context["observed"]).status_code, 302)
        self.source.refresh_from_db()
        station_id = self.source.station_id

        listing = self.client.get(list_url)
        self.assertContains(listing, "Conferma ritiro di")
        self.assertContains(self.client.get(detail_url), "Conferma ritiro di")
        self.assertNotContains(self.client.get(detail_url), 'name="station"')
        self.assertRedirects(self.client.post(detail_url, {
            "action": "remove", "confirm": "yes", "return_to": "list", "station_id": station_id,
        }), list_url)
        self.assertEqual(live_rows("web")[1], [])
        self.assertTrue(Station.objects.filter(pk=station_id).exists())
        self.assertNotContains(self.client.get(list_url), "Conferma ritiro di")
        self.assertEqual(self.add(self.client.get(path).context["observed"]).status_code, 302)
        self.assertEqual(live_rows("web")[1][0]["id"], str(station_id))

        self.assertRedirects(self.client.post(detail_url, {
            "action": "remove", "confirm": "yes", "return_to": "detail", "station_id": station_id,
        }), detail_url)
        self.assertEqual(self.client.get("/api/v1/web/stations").json()["count"], 0)

    def test_withdrawal_checks_role_and_source_match(self):
        station = Station.objects.create(kind="web", name="Fonte già pubblica")
        Stream.objects.create(station=station, url=self.source.url)
        unrelated = Station.objects.create(kind="web", name="Altra stazione")
        Stream.objects.create(station=unrelated, url="https://example.test/other")
        update_catalog([station, unrelated])
        path = reverse("ops_source", args=[self.source.pk])
        self.client.force_login(self.listener)
        self.assertEqual(self.client.post(path, {"action": "remove", "confirm": "yes", "station_id": station.pk}).status_code, 403)

        self.client.force_login(self.editor)
        self.assertEqual(self.client.post(path, {"action": "remove", "confirm": "yes", "station_id": unrelated.pk}).status_code, 404)
        self.assertRedirects(self.client.post(path, {"action": "remove", "confirm": "yes", "station_id": station.pk}), path)
        self.source.refresh_from_db()
        self.assertEqual(self.source.station_id, station.pk)
        self.assertEqual([row["id"] for row in live_rows("web")[1]], [str(unrelated.pk)])


    def test_staff_cards_keep_filters_and_avoid_duplicate_radio_in_logo_search(self):
        self.client.force_login(self.editor)
        station = Station.objects.create(name="RADIO A & B", kind="web")
        query = "?q=RADIO&page=1"
        listing = self.client.get(reverse("ops_stations") + query)
        self.assertContains(listing, 'id="view-switch"')
        self.assertContains(listing, "1 risultato")
        self.assertContains(listing, "Logo assente")
        path = reverse("ops_station", args=[station.pk])
        self.assertContains(listing, path + "?q=RADIO&amp;page=1#logo-stazione")
        detail = self.client.get(path + query)
        self.assertEqual(detail.context["back"], reverse("ops_stations") + query)
        self.assertContains(detail, "google.com/search?q=RADIO%20A%20%26%20B%20icon%20jpg")
        self.assertContains(self.client.get(reverse("ops_sources")), 'id="view-switch"')
        self.assertNotContains(self.client.get(reverse("ops_publications")), 'id="view-switch"')

    def test_manual_review_disabled_and_logo_search_does_not_approve_source(self):
        path = reverse("ops_source", args=[self.source.pk])
        self.client.force_login(self.editor)
        response = self.client.get(path)
        self.assertNotContains(response, "Registra esito")
        self.assertEqual(self.client.post(path, {"review": "fluid", "confirm_review": "on"}).status_code, 400)
        self.assertContains(response, "https://www.google.com/search?q=Fonte%20verificata%20radio%20icon%20jpg")
        self.source.refresh_from_db()
        self.assertFalse(self.source.review)

    def test_upload_logo_before_publication_then_replace_only_public_logo(self):
        def image(color):
            output = BytesIO()
            Image.new("RGB", (380, 190), color).save(output, "JPEG")
            return SimpleUploadedFile("station.jpg", output.getvalue(), content_type="image/jpeg")

        path = reverse("ops_source", args=[self.source.pk])
        self.client.force_login(self.listener)
        self.assertEqual(self.client.post(path, {"action": "logo", "thumbnail": image("red")}).status_code, 403)
        self.client.force_login(self.editor)
        self.assertRedirects(
            self.client.post(path, {"action": "logo", "thumbnail": image("red")}), path + "#logo-stazione",
        )
        self.source.refresh_from_db()
        self.assertEqual(live_rows("web")[1], [])
        self.assertFalse(self.source.review)
        with Image.open(BytesIO(bytes(self.source.station.logo))) as logo:
            self.assertEqual((logo.format, logo.size), ("PNG", (192, 96)))
        self.add(self.client.get(path).context["observed"])
        _, previous = live_rows("web")
        self.assertIn("logo", previous[0])
        public_url = previous[0]["logo"]["url"]
        self.assertEqual(self.client.get(public_url).status_code, 200)

        Station.objects.filter(pk=self.source.station_id).update(name="Bozza non pubblicata")
        self.assertRedirects(
            self.client.post(path, {"action": "logo", "thumbnail": image("blue")}), path + "#logo-stazione",
        )
        _, after = live_rows("web")
        self.assertNotEqual(after[0]["logo"]["url"], public_url)
        self.assertEqual({**after[0], "logo": previous[0]["logo"]}, previous[0])

        edit = reverse("ops_station", args=[self.source.station_id])
        self.assertContains(self.client.get(edit), 'id="logo-stazione"')
        self.assertRedirects(
            self.client.post(edit, {"action": "logo", "version": self.client.get(edit).context["version"], "thumbnail": image("green")}), edit + "#logo-stazione",
        )
        self.assertNotEqual(live_rows("web")[1][0]["logo"], after[0]["logo"])
        self.assertContains(self.client.get("/"), 'data-can-edit="1"')
        self.client.force_login(self.listener)
        self.assertContains(self.client.get("/"), 'data-can-edit="0"')

    def test_invalid_upload_does_not_create_draft(self):
        self.client.force_login(self.editor)
        bad = SimpleUploadedFile("invalid.jpg", b"not an image", content_type="image/jpeg")
        response = self.client.post(reverse("ops_source", args=[self.source.pk]), {
            "action": "logo", "thumbnail": bad,
        })
        self.assertTrue(response.context["logo_form"].errors)
        self.source.refresh_from_db()
        self.assertIsNone(self.source.station_id)
