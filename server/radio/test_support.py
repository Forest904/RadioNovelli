import hashlib
import json
from datetime import timedelta

from django.core.management import call_command
from django.test import TestCase
from django.utils import timezone

from .models import Device, SupportReport
from .support import SOURCES, request_report


class SupportTest(TestCase):
    def setUp(self):
        self.path = "/api/v1/support/report"
        self.device = Device.objects.create(digest=hashlib.sha256(b"radio-one").hexdigest())
        Device.objects.create(digest=hashlib.sha256(b"radio-two").hexdigest())
        self.one = {"Authorization": "Bearer radio-one"}
        self.two = {"Authorization": "Bearer radio-two"}
        self.report = {"app": "connected-13", "sources": {name: [] for name in SOURCES}}
        self.report["sources"]["ui"] = ["BROWSER_EXIT errno=2 signal=0", "BROWSER_YOUTUBE_NAVIGATE"]

    def test_isolation_and_idempotent_upload(self):
        self.assertEqual(self.client.get(self.path).status_code, 401)
        self.assertEqual(self.client.get(self.path, headers=self.one).status_code, 204)
        self.assertTrue(request_report(self.device, "operator"))
        self.assertFalse(request_report(self.device, "operator"))
        self.assertEqual(self.client.get(self.path, headers=self.two).status_code, 204)
        offer = self.client.get(self.path, headers=self.one)
        self.assertEqual(offer["Cache-Control"], "no-store")
        payload = {"request": offer.json()["request"], "report": self.report}

        def upload(headers):
            return self.client.post(self.path, payload, "application/json", headers=headers)

        self.assertEqual(upload(self.two).status_code, 404)
        self.assertEqual(upload(self.one).status_code, 204)
        self.assertEqual(upload(self.one).status_code, 204)
        self.report["sources"]["ui"].append("BROWSER_EXIT errno=3")
        self.assertEqual(upload(self.one).status_code, 409)
        self.assertEqual(self.client.get(self.path, headers=self.one).status_code, 204)
        self.assertEqual(SupportReport.objects.get().operator, "operator")

    def test_expiry_redaction_and_limits(self):
        self.assertTrue(request_report(self.device, "operator"))
        entry = SupportReport.objects.get()
        payload = {"request": entry.pk.hex, "report": self.report}
        self.report["sources"]["ui"].append("BROWSER_SEARCH query=sensitive")
        self.assertEqual(self.client.post(self.path, payload, "application/json", headers=self.one).status_code, 400)
        self.assertEqual(self.client.post(self.path, b"x" * 49153, "application/json", headers=self.one).status_code, 413)
        self.report["sources"]["ui"].pop()
        SupportReport.objects.update(expires_at=timezone.now() - timedelta(days=8))
        self.assertEqual(self.client.post(self.path, json.dumps(payload), "application/json",
                                          headers=self.one).status_code, 404)
        call_command("purge_diagnostics")
        self.assertFalse(SupportReport.objects.exists())
