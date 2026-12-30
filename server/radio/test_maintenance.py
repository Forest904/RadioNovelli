from datetime import timedelta
from types import SimpleNamespace
from unittest.mock import patch

from django.core.exceptions import ValidationError
from django.test import TestCase, override_settings
from django.urls import reverse
from django.utils import timezone

from . import analysis_jobs, editorial, maintenance, scans, test_live_catalog
from .catalog import live_rows, update_catalog
from .management.commands.analyze_streams import claim
from .management.commands.catalog_services import service_title
from .models import (CatalogScan, EditorialEvent, Genre, IssueNote, LiveMetadata, Station,
                     Stream, StreamAcknowledgment, StreamAnalysis, WebIssue)
from .title_reader import extract


@override_settings(STREAM_STABILITY=True, LIVE_METADATA=True)
class MaintenanceTests(TestCase):
    @classmethod
    def setUpTestData(cls):
        test_live_catalog.LiveCatalogTests.setUpTestData.__func__(cls)
        cls.a = Station.objects.create(name="Radio Alpha", kind="web", region="Lazio", genre="Rock")
        cls.b = Station.objects.create(name="Radio Alpha", kind="web", region="Lazio", genre="Rock")
        for item in (cls.a, cls.b):
            Stream.objects.create(station=item, url=f"https://example.test/{item.pk}", bitrate=128)
        update_catalog([cls.a, cls.b])

    def setUp(self):
        self.client.force_login(self.editor)

    def test_staff_pages(self):
        for name in ("ops_quick", "ops_pairs", "ops_genres", "ops_history", "ops_index", "ops_inbox", "ops_quality", "ops_fm"):
            self.assertEqual(self.client.get(reverse(name)).status_code, 200, name)
        for name in ("ops_compare", "ops_metadata"):
            self.assertEqual(self.client.get(reverse(name, args=[self.a.pk])).status_code, 200)
        self.client.force_login(self.listener)
        for name in ("ops_quick", "ops_pairs", "ops_genres", "ops_history", "ops_inbox", "ops_quality", "ops_fm"):
            self.assertEqual(self.client.get(reverse(name)).status_code, 403)

    def test_batch_and_partial_restore(self):
        url = reverse("ops_quick")
        preview = self.client.post(url, dict(all="on", field="activity", mode="add", value="study,work"))
        self.assertEqual(preview.context["count"], 2)
        token = preview.context["token"]
        self.assertEqual(self.client.post(url, {"token": token}).status_code, 302)
        event = EditorialEvent.objects.get()
        self.assertEqual(len(event.changes), 2)
        self.a.refresh_from_db()
        self.assertEqual(self.a.activity, ["study", "work"])
        self.a.activity = ["relax"]
        self.a.save()
        update_catalog([self.a])
        with self.assertRaises(ValidationError):
            editorial.apply(self.editor, token)
        preview = self.client.post(reverse("ops_history"), {"event": event.pk})
        self.assertEqual(preview.context["conflicts"], 1)
        self.client.post(url, {"token": preview.context["token"]})
        self.b.refresh_from_db()
        self.assertEqual(self.b.activity, [])
        self.assertEqual(EditorialEvent.objects.count(), 2)
        self.assertContains(self.client.get(reverse("ops_history")), "Ripristino")
        scans.cleanup(timezone.now() + timedelta(days=31))
        self.assertFalse(EditorialEvent.objects.exists())

    def test_merge_and_collisions(self):
        url = reverse("ops_genres")
        target = Genre.objects.get(name="Pop")
        old = Genre.objects.get(name="Rock")
        data = {"id": target.pk, "merge": old.pk, "name": target.name}
        response = self.client.post(url, data)
        self.client.post(url, dict(data, stamp=response.context["stamp"]))
        target.refresh_from_db()
        self.assertIn("Rock", target.synonyms)
        self.assertEqual({r["genre"] for r in live_rows("web")[1]}, {"Pop"})
        self.client.post(url, {"name": "rock"})
        self.assertFalse(Genre.objects.filter(name="rock").exists())

    def test_copy_and_compare(self):
        entry = next(maintenance.duplicates(maintenance.published()))
        data = dict(source=self.a.pk, signature=entry["signature"], action="copy",
                    key=analysis_jobs.fingerprint(self.a.streams.first().url))
        self.client.post(reverse("ops_pairs"), data)
        self.assertEqual(self.b.streams.count(), 2)
        self.client.post(reverse("ops_pairs"), dict(data, action="retire", confirm="yes"))
        self.assertEqual(len(live_rows("web")[1]), 2)  # changed signature
        entry = next(maintenance.duplicates(maintenance.published()))
        self.client.post(reverse("ops_pairs"), dict(data, signature=entry["signature"], action="retire", confirm="yes"))
        self.assertEqual(len(live_rows("web")[1]), 1)
        path = reverse("ops_compare", args=[self.b.pk])
        page = self.client.get(path)
        url = self.a.streams.first().url
        form = dict(observed=page.context["observed"], stream_url=url, heard=data["key"],
                    analysis_revision="0-missing")
        self.client.post(path, form)
        self.assertNotEqual(live_rows("web")[1][0]["streams"][0]["url"], url)
        self.client.post(path, dict(form, accept_risk="yes"))
        self.assertEqual(live_rows("web")[1][0]["streams"][0]["url"], url)
        self.assertEqual(StreamAcknowledgment.objects.get().station_id, self.b.pk)

    def test_daily_queue(self):
        items = [Station(kind="web", name=str(i)) for i in range(98)]
        Station.objects.bulk_create(items)
        Stream.objects.bulk_create([Stream(station=item, url=f"https://example.test/{item.pk}") for item in items])
        update_catalog(items)
        now = timezone.now().replace(hour=10)
        scans.schedule(now)
        scans.schedule(now)
        self.assertEqual(len(CatalogScan.objects.get().jobs), 100)
        self.assertEqual(StreamAnalysis.objects.count(), 100)
        job = analysis_jobs.enqueue(self.b, self.b.streams.first().url, "repeat")
        self.assertEqual(claim().pk, job.pk)
        StreamAnalysis.objects.filter(pk=job.pk).update(deadline=timezone.now() - timedelta(seconds=1))
        self.assertEqual(job.origin, "system")
        retry = claim()
        self.assertIn(retry.pk, CatalogScan.objects.get().jobs.values())
        self.assertNotEqual(retry.pk, job.pk)
        self.assertEqual(retry.origin, "system")
        job.refresh_from_db()
        self.assertEqual(job.grade, "unknown")
        StreamAnalysis.objects.update(grade="good", finished=now)
        failure = StreamAnalysis.objects.exclude(pk__in=[job.pk, retry.pk]).first()
        failure.grade = "unknown"
        failure.save(update_fields=["grade"])
        scans.reconcile(now)
        self.assertIsNone(CatalogScan.objects.get().finished)
        scans.reconcile(now + timedelta(minutes=16))
        self.assertEqual(StreamAnalysis.objects.count(), 102)
        StreamAnalysis.objects.filter(grade="queued").update(grade="good", finished=now)
        scans.reconcile(now + timedelta(minutes=18))
        self.assertIsNotNone(CatalogScan.objects.get().finished)

    def test_report_and_triage(self):
        path = reverse("web_issue", args=[self.a.pk])
        data = dict(category="buffer", description="Prova")
        self.client.logout()
        self.assertEqual(self.client.post(path, data).status_code, 302)
        self.client.force_login(self.listener)
        self.assertEqual(self.client.post(path, data).status_code, 201)
        self.assertEqual(self.client.post(path, data).status_code, 429)
        self.client.force_login(self.editor)
        self.assertEqual(self.client.post(path, data).status_code, 201)
        issue = WebIssue.objects.get()
        self.assertEqual(issue.notes.count(), 2)
        self.assertContains(self.client.get(reverse("ops_inbox")), "2 utenti")
        self.client.post(reverse("ops_inbox"), dict(issue=issue.pk, state="resolved"))
        scans.cleanup(timezone.now() + timedelta(days=91))
        self.assertFalse(IssueNote.objects.exists())

    def test_title_and_expiry(self):
        self.assertEqual(extract(b'{"ice":[{"name":"Artista","song":"Titolo"}]}', "json",
                                 "ice.0.name", "ice.0.song"), "Artista — Titolo")
        self.assertFalse(extract(b"<html>", "text", "", ""))
        path = reverse("web_playing", args=[self.a.pk])
        self.assertEqual(self.client.get(path).status_code, 204)
        self.client.post(reverse("ops_metadata", args=[self.a.pk]),
                         dict(format="text", url="https://example.test/info"))
        with patch("radio.management.commands.catalog_services.subprocess.run",
                   return_value=SimpleNamespace(stdout="Titolo", returncode=0)) as run:
            self.assertTrue(service_title())
            self.assertFalse(service_title())
            self.assertEqual(run.call_count, 1)
        self.assertEqual(self.client.get(path).json()["title"], "Titolo")
        LiveMetadata.objects.update(received=timezone.now() - timedelta(minutes=2))
        self.assertFalse(self.client.get(path).json()["title"])

    def test_random_respects_filters_and_current(self):
        path = reverse("web_discover")
        self.assertIsNone(self.client.get(path, {"genre": "jazz"}).json()["station"])
        self.assertEqual(self.client.get(path, {"genre": "rock", "current": self.b.pk}).json()["station"]["id"],
                         str(self.a.pk))

    def test_expired_history_and_tampered_preview(self):
        rows = maintenance.published()
        with self.assertRaises(ValidationError):
            editorial.plan(rows, {str(self.a.pk)}, "mood", "set", "invalid")
        changes = editorial.plan(rows, set(rows), "language", "add", "it")
        token = editorial.preview(self.editor, changes, "Lingua")
        with self.assertRaises(ValidationError):
            editorial.apply(self.listener, token)
        with self.assertRaises(ValidationError):
            editorial.apply(self.editor, token + "invalid")
        self.b.language = "Spagnolo"
        self.b.save()
        with self.assertRaises(ValidationError):
            editorial.apply(self.editor, token)
        self.a.refresh_from_db()
        self.assertEqual(self.a.language, "")
        self.assertFalse(EditorialEvent.objects.exists())

    def test_daily_boundaries_and_disabled_titles(self):
        early = timezone.now().replace(hour=0, minute=0)
        scans.schedule(early)
        self.assertFalse(CatalogScan.objects.exists())
        with self.settings(LIVE_METADATA=False):
            self.assertEqual(self.client.get(reverse("web_playing", args=[self.a.pk])).status_code, 204)

    def test_duplicate_exclusion_is_scoped_to_compared_data(self):
        pair = next(maintenance.duplicates(maintenance.published()))
        self.client.post(reverse("ops_pairs"), {"signature": pair["signature"], "action": "ignore"})
        self.assertFalse(list(maintenance.duplicates(maintenance.published())))
        self.a.aliases = ["Nuovo alias"]
        self.a.save()
        update_catalog([self.a])
        self.assertTrue(list(maintenance.duplicates(maintenance.published())))

    def test_promote_one_endpoint_without_publishing_drafts(self):
        path = reverse("ops_compare", args=[self.a.pk])
        old = self.a.streams.get().url
        selected = Stream.objects.create(station=self.a, url="https://example.test/selected", priority=1)
        Stream.objects.create(station=self.a, url="https://example.test/draft", priority=2)
        form = dict(observed=self.client.get(path).context["observed"], stream_url=selected.url,
                    heard=analysis_jobs.fingerprint(selected.url), analysis_revision="0-missing", accept_risk="yes")
        selected.bitrate = 256
        selected.save()
        self.client.post(path, form)
        self.assertFalse(StreamAcknowledgment.objects.exists())
        form["observed"] = self.client.get(path).context["observed"]
        self.client.post(path, form)
        row = maintenance.published()[str(self.a.pk)]
        self.assertEqual([s["url"] for s in row["streams"]], [selected.url, old])
        self.assertEqual(self.a.streams.count(), 3)

    def test_staff_writes_and_invalid_form_keys(self):
        actions = [("ops_inbox", dict(issue="bad", state="resolved")),
                   ("ops_genres", dict(id="9"*40, name="Test")),
                   ("ops_history", dict(event="-1"))]
        for name, data in actions:
            self.assertEqual(self.client.post(reverse(name), data).status_code, 404)
        self.client.force_login(self.listener)
        for name, data in actions + [("ops_quick", dict(all="yes", field="region", mode="clear"))]:
            self.assertEqual(self.client.post(reverse(name), data).status_code, 403)
        for name in ("ops_compare", "ops_metadata"):
            self.assertEqual(self.client.post(reverse(name, args=[self.a.pk]), {}).status_code, 403)

    def test_report_daily_cap_and_escaped_notes(self):
        self.client.force_login(self.listener)
        path = reverse("web_issue", args=[self.a.pk])
        self.assertEqual(self.client.post(path, dict(category="buffer", description="x"*501)).status_code, 400)
        self.assertEqual(self.client.post(path, dict(category="buffer", description="<b>Test</b>")).status_code, 201)
        issue = WebIssue.objects.get()
        IssueNote.objects.bulk_create([IssueNote(issue=issue, user=self.listener) for _ in range(9)])
        self.assertEqual(self.client.post(reverse("web_issue", args=[self.b.pk]), dict(category="buffer")).status_code, 429)
        self.client.force_login(self.editor)
        self.assertContains(self.client.get(reverse("ops_inbox")), "&lt;b&gt;Test&lt;/b&gt;")

    def test_genre_batch_modes_limit_and_restore(self):
        rows = maintenance.published()
        selected = {str(self.a.pk), str(self.b.pk)}
        for mode, value, expected in [("add", "Synthpop,rock", "Rock,Synth Pop"),
                                     ("remove", "Rock", ""), ("set", "DnB", "Drum & Bass")]:
            changes = editorial.plan(rows, selected, "genre", mode, value)
            self.assertEqual(changes[str(self.a.pk)]["genre"], ["Rock", expected])
        with self.assertRaises(ValidationError):
            editorial.plan(rows, selected, "genre", "set", "Falso genere")
        with self.assertRaises(ValidationError):
            editorial.plan(rows, selected, "genre", "set", ",".join(editorial.genres().values()))
        token = editorial.preview(self.editor, changes, "Modifica Genere")
        Genre.objects.filter(name="Drum & Bass").update(active=False)
        with self.assertRaises(ValidationError):
            editorial.apply(self.editor, token)
        Genre.objects.filter(name="Drum & Bass").update(active=True)
        editorial.apply(self.editor, token)
        event = EditorialEvent.objects.get()
        restore, conflicts = editorial.restore_plan(event, maintenance.published())
        self.assertEqual(conflicts, 0)
        editorial.apply(self.editor, editorial.preview(self.editor, restore, "Ripristino"))
        self.assertEqual(maintenance.published(), rows)

    def test_staff_custom_family(self):
        self.client.post(reverse("ops_genres"), dict(name="Test musica", family="Sperimentale",
                                                     synonyms="Test sound"))
        self.assertIn(dict(name="Test musica", family="Sperimentale", synonyms=["Test sound"]),
                      editorial.genre_options())
        self.assertEqual(editorial.checked_genres("test sound"), "Test musica")

    def test_staff_retire_edit_republish_and_guard_concurrent_change(self):
        path = reverse("ops_station", args=[self.a.pk])
        page = self.client.get(path)
        key = page.context["version"]
        self.assertEqual(self.client.post(path, {"action": "delete", "version": key}).status_code, 404)
        self.client.post(path, dict(action="delete", confirm="yes", version=key))
        self.a.refresh_from_db()
        self.assertTrue(self.a.withdrawn)
        self.assertNotIn(str(self.a.pk), maintenance.published())
        listing = reverse("ops_stations")
        for state, expected in (("online", 1), ("withdrawn", 1), ("draft", 0)):
            self.assertEqual(self.client.get(listing, {"state": state}).context["page_obj"].paginator.count, expected)
        self.client.post(path, dict(action="publish", confirm="yes", version=key))
        self.assertNotIn(str(self.a.pk), maintenance.published())
        self.a.aliases = ["Un altro nome"]
        self.a.coverage = "national"
        self.a.save()
        stream = self.a.streams.get()
        data = {"version": self.client.get(path).context["version"], "name": "Nuova scheda", "country": "IT",
                "kind": "fm", "aliases": "[]", "coverage": "local", "source": "Falsa", "rights": "Falsi",
                "streams-TOTAL_FORMS": 1, "streams-INITIAL_FORMS": 1, "streams-0-id": stream.pk,
                "streams-0-url": stream.url, "streams-0-priority": 88}
        self.assertEqual(self.client.post(path, data).status_code, 302)
        self.a.refresh_from_db()
        stream.refresh_from_db()
        self.assertEqual(stream.priority, 0)
        self.assertEqual(self.a.name, "Nuova scheda")
        self.assertEqual(self.a.aliases, ["Un altro nome"])
        self.assertEqual(self.a.coverage, "national")
        self.assertNotEqual(self.a.source, "Falsa")
        self.assertEqual(self.a.kind, "web")
        self.assertNotIn(str(self.a.pk), maintenance.published())
        self.client.post(path, dict(action="publish", confirm="yes", version=self.client.get(path).context["version"]))
        self.a.refresh_from_db()
        self.assertFalse(self.a.withdrawn)
        self.assertEqual(maintenance.published()[str(self.a.pk)]["name"], "Nuova scheda")

    def test_dashboard_groups_issues_and_completes_in_order(self):
        issue = reverse("web_issue", args=[self.a.pk])
        for category in ("buffer", "start"):
            self.assertEqual(self.client.post(issue, dict(category=category)).status_code, 201)
        tasks = self.client.get(reverse("ops_index")).context["tasks"]
        self.assertEqual(len(tasks), 2)
        self.assertEqual(tasks[0]["level"], 0)
        self.assertEqual(len(self.client.get(tasks[0]["url"]).context["page_obj"]), 2)
        first = self.client.post(reverse("ops_complete"), follow=True)
        self.assertEqual(first.context["step"]["total"], 2)
        self.assertEqual(first.context["step"]["number"], 1)
        job = first.context["step"]["job"]
        path = reverse("ops_move", args=[job.pk])
        second = self.client.post(path, {"position": 0, "move": "skip"}, follow=True)
        self.assertEqual(second.context["step"]["number"], 2)
        self.assertContains(self.client.get(reverse("ops_index")), "Riprendi")
        self.assertRedirects(self.client.post(path, {"position": 1, "move": "done"}), reverse("ops_index"))
        self.assertNotEqual(first.context["web_station"].pk, second.context["web_station"].pk)
        self.client.force_login(self.listener)
        self.assertEqual(self.client.get(reverse("ops_complete")).status_code, 403)

    def test_work_sessions_are_private_expire_and_skip_withdrawals(self):
        from .models import StaffWorkSession
        path = reverse("ops_start", args=["stations"]) + "?state=online&q=Alpha&page=2"
        first = self.client.post(path, follow=True)
        job = first.context["step"]["job"]
        self.assertEqual(len(job.items), 2)
        move = reverse("ops_move", args=[job.pk])
        self.client.post(move, {"position": 0, "move": "pause"})
        self.client.logout()
        self.client.force_login(self.editor)
        update_catalog(remove=[("web", job.items[0])])
        resumed = self.client.post(move, {"position": 0, "move": "resume"}, follow=True)
        self.assertEqual(resumed.context["step"]["number"], 2)
        self.client.post(move, {"position": 0, "move": "done"})
        job.refresh_from_db()
        self.assertEqual(job.outcomes, {job.items[0]: "gone"})
        StaffWorkSession.objects.filter(pk=job.pk).update(owner=self.listener)
        self.assertEqual(self.client.post(move, {"position": 1, "move": "resume"}).status_code, 404)
        StaffWorkSession.objects.filter(pk=job.pk).update(owner=self.editor, updated=timezone.now()-timedelta(days=31))
        self.assertEqual(self.client.post(move, {"position": 1, "move": "resume"}).status_code, 404)
        scans.cleanup(timezone.now())
        self.assertFalse(StaffWorkSession.objects.exists())

    def test_work_routes_and_no_implicit_actions(self):
        self.client.post(reverse("web_issue", args=[self.a.pk]), dict(category="buffer"))
        for kind, view in (("quick", "ops_station"), ("quality", "ops_compare"),
                           ("inbox", "ops_inbox"), ("pairs", "ops_pairs")):
            response = self.client.post(reverse("ops_start", args=[kind]), follow=True)
            self.assertEqual(response.resolver_match.url_name, view)
            job = response.context["step"]["job"]
            self.assertContains(response, "Verificato, continua")
            self.client.post(reverse("ops_move", args=[job.pk]), {"position": 0, "move": "skip"})
        self.assertEqual(len(maintenance.published()), 2)
        self.assertIsNone(WebIssue.objects.get().closed)

    def test_essential_fields_and_conflict_preview(self):
        row = dict(name="Test", logo=True, country="IT", language="Italiano", genre="Rock", streams=[{}])
        self.assertEqual(maintenance.completeness(row), 100)
        self.assertEqual(maintenance.completeness(dict(row, genre="")), 83)
        path = reverse("ops_station", args=[self.a.pk])
        version = self.client.get(path).context["version"]
        self.a.name = "Aggiornamento concorrente"
        self.a.save()
        response = self.client.post(path, {"name":"Mia proposta", "version":version, "streams-TOTAL_FORMS":1})
        self.assertContains(response, "Aggiornamento concorrente", status_code=409)
        self.assertContains(response, "Mia proposta", status_code=409)
        self.a.refresh_from_db()
        self.assertEqual(self.a.name, "Aggiornamento concorrente")

    def test_queue_includes_all_pages_and_preserves_return_filters(self):
        items = [Station(kind="web", name=f"Sessione {i:02}") for i in range(31)]
        Station.objects.bulk_create(items)
        page = self.client.post(reverse("ops_start", args=["stations"]) +
                                "?q=Sessione&state=draft&page=2", follow=True)
        step = page.context["step"]
        self.assertEqual(step["total"], 31)
        self.assertEqual(step["job"].items[-1], str(items[-1].pk))
        self.assertIn("page=2", step["back"])
        path = reverse("ops_move", args=[step["job"].pk])
        self.client.post(path, {"position": 0, "move": "skip"})
        previous = self.client.post(path, {"position": 1, "move": "previous"}, follow=True)
        self.assertEqual(previous.context["step"]["key"], str(items[0].pk))
