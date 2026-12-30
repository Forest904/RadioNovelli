from django.contrib.auth.models import Group, User
from django.test import Client, TestCase
from django.urls import reverse

from .access import confirm_operator_password
from .catalog import live_rows
from .models import Device, Station, Stream, SupportReport
from .roles import STAFF_GROUP


class PortalTests(TestCase):
    @classmethod
    def setUpTestData(cls):
        cls.admin = User.objects.create_superuser("admin", password="old-admin")
        cls.staff = User.objects.create_user("editor", password="old-editor", is_staff=True)
        cls.staff.groups.add(Group.objects.get(name=STAFF_GROUP))
        cls.listener = User.objects.create_user("listener", password="12345678")

    def access_as(self, user):
        confirm_operator_password(user)
        self.client.force_login(user)

    def change_password(self, old, new):
        return self.client.post(reverse("portal_password"), {
            "old_password": old, "new_password1": new, "new_password2": new,
        })

    def test_public_and_user_access(self):
        self.assertContains(self.client.get("/"), "Esplora")
        self.assertRedirects(self.client.get("/account/"), "/account/login/?next=/account/")
        self.assertRedirects(self.client.post("/account/login/", {
            "username": "listener", "password": "12345678",
        }), "/account/")
        self.assertNotContains(self.client.get("/account/"), "Operazioni")
        self.assertEqual(self.client.get(reverse("ops_index")).status_code, 403)
        self.assertRedirects(self.change_password("12345678", "87654321"), reverse("portal_password_done"))
        self.assertEqual(self.client.get("/account/logout/").status_code, 405)
        self.assertRedirects(self.client.post("/account/logout/"), "/")
        self.listener.is_active = False
        self.listener.save()
        self.assertContains(self.client.post("/account/login/", {
            "username": "listener", "password": "87654321",
        }), "errorlist")

    def test_staff_changes_password_from_existing_session(self):
        station_list = reverse("ops_stations")
        self.client.force_login(self.staff)
        self.assertRedirects(self.client.get(station_list), reverse("portal_password"))
        self.assertRedirects(self.client.post(reverse("ops_support"), {}), reverse("portal_password"))
        self.assertContains(self.change_password("old-editor", "lower-length"), "errorlist")
        self.assertContains(self.change_password("old-editor", "1234567890123456"), "errorlist")
        self.assertRedirects(
            self.change_password("old-editor", "Verde brina racchiude 78"),
            reverse("portal_password_done"),
        )
        self.assertContains(self.client.get(reverse("ops_index")), "Catalogo radio")
        self.assertEqual(self.client.get(station_list).status_code, 200)
        self.assertEqual(self.client.get(reverse("ops_accounts")).status_code, 403)
        for route in ("ops_publications", "ops_devices", "ops_agcom"):
            self.assertEqual(self.client.get(reverse(route)).status_code, 200)

    def test_admin_creation_role_assignment_and_last_admin(self):
        self.client.force_login(self.admin)
        self.assertRedirects(self.client.get(reverse("ops_index")), reverse("portal_password"))
        self.access_as(self.admin)
        self.assertContains(self.client.get(reverse("ops_index")), "Account e permessi")
        sample = {"username": "new-operator", "is_active": "on", "password": "12345678", "confirmation": "12345678"}
        add = reverse("ops_account_add")
        self.assertContains(self.client.post(add, {**sample, "portal_role": "staff"}), "errorlist")
        self.assertRedirects(self.client.post(add, {**sample, "portal_role": "user"}), reverse("ops_accounts"))
        operator = User.objects.get(username="new-operator")
        change = reverse("ops_account", args=[operator.pk])
        self.assertRedirects(self.client.post(change, {
            "username": operator.username, "portal_role": "staff", "is_active": "on",
        }), reverse("ops_accounts"))
        operator.refresh_from_db()
        self.assertTrue(operator.is_staff and operator.groups.filter(name=STAFF_GROUP).exists())
        self.assertFalse(operator.is_superuser)
        own = reverse("ops_account", args=[self.admin.pk])
        self.assertContains(self.client.post(own, {"username": "admin", "portal_role": "user"}),
                            "Deve rimanere almeno un amministratore attivo.")
        self.client.force_login(operator)
        self.assertRedirects(self.client.get(reverse("ops_index")), reverse("portal_password"))

    def test_staff_support_and_legacy_routes(self):
        device = Device.objects.create(digest="a" * 64)
        self.access_as(self.staff)
        support = reverse("ops_support")
        self.assertContains(self.client.get(support), device.pk[:16])
        self.assertNotContains(self.client.get(support), device.pk)
        detail = self.client.get(reverse("ops_device", args=[device.pk]))
        self.assertContains(detail, "Ultimo download verificato")
        self.assertNotContains(detail, device.pk)
        self.assertRedirects(self.client.post(support, {"device": device.pk[:16]}), support)
        report = SupportReport.objects.get(device=device)
        self.assertNotContains(self.client.get(reverse("ops_report", args=[report.pk])), device.pk)
        remove = reverse("ops_report_delete", args=[report.pk])
        self.assertEqual(self.client.post(remove).status_code, 403)
        self.assertRedirects(self.client.get("/admin/radio/station/"), reverse("ops_stations"))
        self.assertEqual(self.client.post("/admin/radio/station/").status_code, 405)
        self.access_as(self.admin)
        self.assertRedirects(self.client.post(remove), support)
        self.assertFalse(SupportReport.objects.filter(pk=report.pk).exists())

    def test_support_post_requires_csrf(self):
        device = Device.objects.create(digest="b" * 64)
        confirm_operator_password(self.staff)
        client = Client(enforce_csrf_checks=True)
        client.force_login(self.staff)
        response = client.post(reverse("ops_support"), {"device": device.pk[:16]})
        self.assertEqual(response.status_code, 403)
        self.assertFalse(SupportReport.objects.exists())

    def test_staff_can_save_and_remove_station_and_stream(self):
        self.access_as(self.staff)
        response = self.client.post(reverse("ops_station_add"), {
            "kind": "web", "name": "Test radio", "country": "IT", "source": "Test", "rights": "Test",
            "streams-TOTAL_FORMS": 1, "streams-INITIAL_FORMS": 0,
            "streams-0-url": "https://example.test/stream", "streams-0-priority": 0,
        })
        station = Station.objects.get(name="Test radio")
        edit = reverse("ops_station", args=[station.pk])
        self.assertRedirects(response, edit)
        self.assertTrue(Stream.objects.filter(station=station, url="https://example.test/stream").exists())
        self.assertEqual(live_rows("web")[1][0]["id"], str(station.pk))
        self.assertRedirects(self.client.post(edit, {"action": "delete", "confirm": "yes", "version": self.client.get(edit).context["version"]}), reverse("ops_stations"))
        self.assertEqual(live_rows("web")[1], [])

    def test_device_token_is_issued_only_to_admin_and_shown_once(self):
        import hashlib

        issue = reverse("ops_device_add")
        self.access_as(self.staff)
        self.assertEqual(self.client.post(issue).status_code, 403)
        self.access_as(self.admin)
        response = self.client.post(issue)
        token = response.context["token"]
        self.assertIn("no-store", response["Cache-Control"])
        digest = hashlib.sha256(token.encode()).hexdigest()
        self.assertTrue(Device.objects.get(pk=digest).enabled)
        self.assertNotContains(self.client.get(reverse("ops_device", args=[digest])), token)
