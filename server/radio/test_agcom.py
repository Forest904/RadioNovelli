from pathlib import Path
import tempfile
from unittest.mock import patch

from django.contrib.auth import get_user_model
from django.contrib.auth.models import Group
from django.test import SimpleTestCase, TestCase
from django.urls import reverse
from django.utils import timezone
from django_otp.plugins.otp_totp.models import TOTPDevice

from .agcom.browser import PortalError, Result, TransientPortalError
from .agcom.geography import PROVINCES
from .agcom.pipeline import (
    Status, activate, active_revision, archive_path, changes, queue, read_original, upload,
)
from .agcom.worker import acquire_run, exclusive_worker, next_run, recover_interrupted
from .agcom.workbook import CountMismatch, InvalidExport, parse
from .models import AgcomPlant, AgcomRevision, AgcomRun, Station
from .roles import STAFF_GROUP


def fixture(scope):
    return (Path(__file__).parent / "testdata" / f"agcom-synthetic-{scope}.xls").read_bytes()


class WorkbookTests(SimpleTestCase):
    def test_strict_scope_format_and_count(self):
        data = fixture("region")
        plants = parse(data, "12", "", 2)
        self.assertEqual(plants["TEST-0001"]["frequency_khz"], 98700)
        self.assertEqual(plants["TEST-0001"]["details"]["latitude"], 41.9)
        self.assertEqual(plants["TEST-0001"]["details"]["longitude"], 12.5)
        self.assertEqual(plants["TEST-0002"]["details"]["operator"], "Operatore Due")
        with self.assertRaises(CountMismatch):
            parse(data, "12", "", 3)
        with self.assertRaisesRegex(InvalidExport, "dati discordanti"):
            parse(data.replace(b"TEST-0002", b"TEST-0001"), "12", "", 2)
        with self.assertRaisesRegex(InvalidExport, "Colonne mancanti"):
            parse(data.replace(b"ID impianto", b"Altro campo"), "12", "", 2)
        for content, region, province in [(data, "03", ""), (data, "12", "RM"),
                                          (data[:600], "12", ""), (b"<html>Error</html>", "12", "")]:
            with self.subTest(region=region, province=province, length=len(content)):
                with self.assertRaises(InvalidExport):
                    parse(content, region, province, 2)


class PipelineTests(TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.enterContext(self.settings(STATE=Path(temp.name), AGCOM_PROFILE=""))

    def run_record(self, status=Status.DRAFT):
        return AgcomRun.objects.create(author="tester", snapshot_date=timezone.localdate(), status=status)

    def upload_national(self, run, lazio, count):
        for region in PROVINCES:
            data = lazio if region == "12" else b""
            upload(run.pk, region, "", data, count if data else 0, "original.xls" if data else "", "tester")
        queue(run.pk, "validate")
        self.assertTrue(next_run())
        run.refresh_from_db()
        self.assertEqual(run.status, Status.READY)
        return run.revision

    def test_idempotence_diff_and_restore_with_editorial_station(self):
        station = Station.objects.create(kind="fm", name="Editoriale", source="Redazione", rights="")
        first_run = self.run_record()
        first = self.upload_national(first_run, fixture("region"), 2)
        activate(first_run.pk, 0, "tester")
        duplicate = self.upload_national(self.run_record(), fixture("region"), 2)
        self.assertEqual(first.pk, duplicate.pk)
        self.assertEqual(AgcomPlant.objects.count(), 2)
        second_run = self.run_record()
        changed = fixture("rm").replace(b"98,70", b"98,80").replace(b"TEST-0001", b"TEST-0003")
        second = self.upload_national(second_run, changed, 1)
        self.assertEqual(changes(second, first), {
            "Aggiunti": ["TEST-0003"], "Modificati": [], "Assenti": ["TEST-0001", "TEST-0002"],
        })
        third_run = self.run_record()
        third = self.upload_national(third_run, fixture("region").replace(b"98,70", b"98,80"), 2)
        self.assertEqual(changes(third, first)["Modificati"], ["TEST-0001"])
        self.assertEqual(AgcomPlant.objects.count(), 4)
        with self.assertRaisesRegex(InvalidExport, "è cambiata"):
            activate(second_run.pk, 0, "tester")
        activate(second_run.pk, first.pk, "tester")
        self.assertEqual(active_revision().pk, second.pk)
        item = first_run.exports.get(region="12")
        archive_path(item.digest).write_bytes(b"corrupt")
        with self.assertRaisesRegex(InvalidExport, "SHA-256"):
            activate(first_run.pk, second.pk, "tester")
        self.assertEqual(active_revision().pk, second.pk)
        archive_path(item.digest).write_bytes(fixture("region"))
        activate(first_run.pk, second.pk, "tester")
        self.assertEqual(active_revision().pk, first.pk)
        self.assertEqual(Station.objects.get(pk=station.pk).name, "Editoriale")

    def test_missing_and_corrupt_checkpoints_do_not_activate(self):
        first_run = self.run_record()
        first = self.upload_national(first_run, fixture("region"), 2)
        activate(first_run.pk, 0, "tester")
        run = self.run_record()
        upload(run.pk, "12", "", fixture("region"), 2, "original.xls", "tester")
        queue(run.pk, "validate")
        next_run()
        run.refresh_from_db()
        self.assertEqual(run.status, Status.INCOMPLETE)
        self.assertIn("Aree mancanti", run.error)
        with self.assertRaises(InvalidExport):
            activate(run.pk, first.pk, "tester")
        item = run.exports.get()
        archive_path(item.digest).write_bytes(b"corrupt")
        with self.assertRaises(InvalidExport):
            read_original(item.digest, item.size)
        for region in PROVINCES:
            if region != "12":
                upload(run.pk, region, "", b"", 0, "", "tester")
        queue(run.pk, "validate")
        next_run()
        run.refresh_from_db()
        self.assertIn("SHA-256", run.error)
        self.assertEqual(active_revision().pk, first.pk)
        upload(run.pk, "12", "", fixture("region"), 2, "original.xls", "tester")
        self.assertEqual(read_original(item.digest, item.size), fixture("region"))
        self.assertEqual(archive_path(item.digest).stat().st_mode & 0o777, 0o600)

    def test_browser_regional_count_fallback_resume_and_digest(self):
        run = self.run_record(Status.RUNNING)
        seen = []

        def query(region, province):
            seen.append((region, province))
            if region != "12":
                return Result(0)
            if not province:
                return Result(2, "truncated.xls", fixture("rm"))
            if province == "LT":
                return Result(1, "latina.xls", fixture("lt"))
            if province == "RM":
                return Result(1, "roma.xls", fixture("rm"))
            return Result(0)

        def interrupt(region, province):
            if (region, province) == ("12", "RM"):
                raise PortalError("HTTP 403")
            return query(region, province)

        with self.assertRaisesRegex(InvalidExport, "RM.*403"):
            acquire_run(run, interrupt, [])
        self.assertEqual(run.region_totals, {"12": 2})
        recover_interrupted()
        run.refresh_from_db()
        self.assertEqual(run.status, Status.INTERRUPTED)
        seen.clear()
        queue(run.pk, "crawl")
        with patch("radio.agcom.worker.crawl", side_effect=lambda run: acquire_run(run, query, [])):
            next_run()
        run.refresh_from_db()
        self.assertEqual(run.status, Status.READY)
        self.assertEqual(run.revision.plants.count(), 2)
        self.assertEqual(seen[0], ("12", "RM"))
        self.assertNotIn(("12", "LT"), seen)
        self.assertNotIn(("12", ""), seen)

    def test_retry_only_transient_and_queue_exclusion(self):
        run = self.run_record()
        other = self.run_record()
        queue(run.pk, "crawl")
        with self.assertRaises(InvalidExport):
            queue(other.pk, "validate")
        with exclusive_worker():
            with self.assertRaises(InvalidExport):
                with exclusive_worker():
                    self.fail("second worker acquired lock")
        attempts = 0

        def query(region, province):
            nonlocal attempts
            attempts += 1
            if attempts == 1:
                raise TransientPortalError("temporary")
            raise PortalError("HTTP 403")

        with patch("radio.agcom.worker.crawl", side_effect=lambda run: acquire_run(run, query, [])), \
             patch("radio.agcom.worker.time.sleep") as pause:
            next_run()
        pause.assert_called_once_with(10)
        self.assertEqual(attempts, 2)
        self.assertEqual(AgcomRevision.objects.count(), 0)

    def verify_otp(self, user):
        self.client.force_login(user)
        device = TOTPDevice.objects.create(user=user, name="test", confirmed=True)
        session = self.client.session
        session["otp_device_id"] = device.persistent_id
        session.save()

    def test_admin_requires_superuser_otp_and_accepts_upload(self):
        users = get_user_model().objects
        superuser = users.create_superuser("root", password="password")
        staff = users.create_user("staff", password="password", is_staff=True)
        staff.groups.add(Group.objects.get(name=STAFF_GROUP))
        overview = reverse("radio_admin:radio_agcomrun_changelist")
        self.assertEqual(self.client.get(overview).status_code, 302)
        self.client.force_login(superuser)
        self.assertEqual(self.client.get(overview).status_code, 302)
        self.verify_otp(staff)
        self.assertEqual(self.client.get(overview).status_code, 403)
        self.verify_otp(superuser)
        self.assertContains(self.client.get(overview), "Catasto FM AGCOM")
        created = self.client.post(overview, {"date": str(timezone.localdate())})
        run = AgcomRun.objects.get()
        detail = reverse("radio_admin:agcom_detail", args=[run.pk])
        self.assertRedirects(created, detail)
        path = Path(__file__).parent / "testdata" / "agcom-synthetic-region.xls"
        with path.open("rb") as file:
            response = self.client.post(detail, {"action": "upload", "area": "12", "count": 2, "attest": "on", "file": file})
        self.assertRedirects(response, detail)
        item = run.exports.get()
        response = self.client.get(reverse("radio_admin:agcom_original", args=[run.pk, item.pk]))
        self.assertEqual(b"".join(response.streaming_content), fixture("region"))
        report = self.client.get(reverse("radio_admin:agcom_report", args=[run.pk])).json()
        self.assertEqual(report["exports"][0]["origin"], "manual")
        response = self.client.post(detail, {"action": "activate", "base": 0}, follow=True)
        self.assertContains(response, "Verificare la run")
        self.assertIsNone(active_revision())
