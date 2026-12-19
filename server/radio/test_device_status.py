import hashlib

from django.contrib.auth.models import Group, User
from django.test import TestCase
from django.urls import reverse

from .access import confirm_operator_password
from .catalog import artifact
from .models import Device, Publication
from .roles import STAFF_GROUP


class DeviceStatusTests(TestCase):
    @classmethod
    def setUpTestData(cls):
        cls.device = Device.objects.create(digest=hashlib.sha256(b"device-one").hexdigest())
        cls.other = Device.objects.create(digest=hashlib.sha256(b"device-two").hexdigest())
        cls.admin = User.objects.create_superuser("admin")
        cls.staff = User.objects.create_user("editor", is_staff=True)
        cls.staff.groups.add(Group.objects.get(name=STAFF_GROUP))
        for user in (cls.admin, cls.staff):
            confirm_operator_password(user)

    def send(self, *, token="device-one", **data):
        return self.client.post("/api/v1/device/status", {
            "model": "Radio4G", "app": "connected-1", "cohort": 12, **data,
        }, "application/json", headers={"Authorization": f"Bearer {token}"})

    def test_running_download_install_and_rollback_are_distinct(self):
        self.assertEqual(self.send().status_code, 204)
        self.device.refresh_from_db()
        self.assertEqual(self.device.running_version, "connected-1")
        self.assertIsNotNone(self.device.last_seen_at)
        self.assertIsNone(self.device.downloaded_at)

        self.assertEqual(self.send(downloaded="connected-2").status_code, 204)
        self.device.refresh_from_db()
        received = self.device.downloaded_at
        self.assertEqual(self.device.downloaded_version, "connected-2")
        self.assertEqual(self.device.running_version, "connected-1")

        self.assertEqual(self.send(app="connected-2").status_code, 204)
        self.client.force_login(self.admin)
        detail = reverse("ops_device", args=[self.device.pk])
        self.assertContains(self.client.get(detail), "Versione in esecuzione")
        self.assertNotContains(self.client.get(detail), "Avvio della versione scaricata da confermare")

        self.assertEqual(self.send(app="connected-1").status_code, 204)
        self.device.refresh_from_db()
        self.assertEqual(self.device.downloaded_at, received)
        self.assertContains(self.client.get(detail), "Avvio della versione scaricata da confermare")
        self.other.refresh_from_db()
        self.assertIsNone(self.other.last_seen_at)

    def test_invalid_or_disabled_reports_do_not_update_status(self):
        self.assertEqual(self.send(token="unknown").status_code, 401)
        self.assertEqual(self.send(cohort=True).status_code, 400)
        self.assertEqual(self.send(downloaded={"version": "bad"}).status_code, 400)
        self.assertEqual(self.send(app="x" * 600).status_code, 413)
        self.assertEqual(self.send(name="cannot change label").status_code, 400)
        Device.objects.filter(pk=self.device.pk).update(enabled=False)
        self.assertEqual(self.send().status_code, 401)
        self.device.refresh_from_db()
        self.assertIsNone(self.device.last_seen_at)

    def test_admin_can_name_and_search_devices_with_rollout_aware_status(self):
        self.assertEqual(self.send(downloaded="connected-2").status_code, 204)
        release = Publication.objects.create(
            kind="release", model="Radio4G", version="connected-2", compatible_apps=["connected-1"],
            rollout_percent=12, artifact=artifact(b"test release", "application/json"),
        )
        detail = reverse("ops_device", args=[self.device.pk])
        self.client.force_login(self.staff)
        self.assertEqual(self.client.post(detail, {"action": "rename", "name": "Banco"}).status_code, 403)

        self.client.force_login(self.admin)
        self.assertRedirects(self.client.post(detail, {"action": "rename", "name": "Banco"}), detail)
        self.assertContains(self.client.get(reverse("ops_devices"), {"q": "banco"}), "Banco")
        self.assertContains(self.client.get(reverse("ops_support")), "Banco")
        self.assertContains(self.client.get(detail), "Nessuna versione disponibile per questa radio")
        release.rollout_percent = 13
        release.save(update_fields=["rollout_percent"])
        self.assertNotContains(self.client.get(detail), "Nessuna versione disponibile per questa radio")
        self.assertContains(self.client.get(detail), "Avvio della versione scaricata da confermare")

        response = self.client.post(reverse("ops_device_add"), {"name": "Salotto"})
        self.assertEqual(response.status_code, 200)
        self.assertEqual(response.context["device"].name, "Salotto")
        self.assertContains(response, response.context["token"])


    def test_staff_reads_devices_and_releases_without_mutation_controls(self):
        release = Publication.objects.create(
            kind="release", model="Radio4G", version="connected-2", compatible_apps=["connected-1"],
            rollout_percent=35, artifact=artifact(b"test release", "application/json"),
        )
        self.client.force_login(self.staff)
        detail = reverse("ops_device", args=[self.device.pk])
        release_detail = reverse("ops_publication", args=[release.pk])
        upload = reverse("ops_device_add")
        self.assertContains(self.client.get(reverse("ops_publications")), "connected-2")
        self.assertContains(self.client.get(release_detail), "35%")
        self.assertNotContains(self.client.get(release_detail), 'name="rollout_percent"')
        self.assertEqual(self.client.post(release_detail, {"rollout_percent": 100}).status_code, 403)
        self.assertNotContains(self.client.get(reverse("ops_devices")), upload)
        self.assertNotContains(self.client.get(detail), "Salva nome")
        self.assertNotContains(self.client.get(detail), "Elimina dispositivo")
        self.assertEqual(self.client.get(upload).status_code, 403)
        self.assertEqual(self.client.post(upload, {"name": "Nascosto"}).status_code, 403)
        self.assertEqual(self.client.post(detail, {"enabled": "0"}).status_code, 403)
        self.assertEqual(self.client.post(detail, {"action": "delete"}).status_code, 403)
        release.refresh_from_db()
        self.device.refresh_from_db()
        self.assertEqual(release.rollout_percent, 35)
        self.assertTrue(self.device.enabled)
