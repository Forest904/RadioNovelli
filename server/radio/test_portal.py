from django.contrib.auth.models import Group, User
from django.test import TestCase
from django.urls import reverse
from django_otp.plugins.otp_totp.models import TOTPDevice

from .roles import STAFF_GROUP


class PortalTests(TestCase):
    @classmethod
    def setUpTestData(cls):
        cls.admin = User.objects.create_superuser("admin")
        cls.staff = User.objects.create_user("editor", is_staff=True)
        cls.staff.groups.add(Group.objects.get(name=STAFF_GROUP))
        cls.listener = User.objects.create_user("listener", password="Listener_test_42")

    def otp_login(self, user):
        self.client.force_login(user)
        device = TOTPDevice.objects.create(user=user, name="test")
        session = self.client.session
        session["otp_device_id"] = device.persistent_id
        session.save()

    def test_public_and_account_access(self):
        self.assertContains(self.client.get("/"), "Stazioni web")
        self.assertRedirects(self.client.get("/account/"), "/account/login/?next=/account/")
        self.assertRedirects(self.client.post("/account/login/", {
            "username": "listener", "password": "Listener_test_42",
        }), "/account/")
        self.assertContains(self.client.get("/account/"), "Cambia password")
        self.assertNotContains(self.client.get("/account/"), "Redazione")
        self.assertEqual(self.client.get("/admin/").status_code, 302)
        self.assertEqual(self.client.get("/account/logout/").status_code, 405)
        self.assertRedirects(self.client.post("/account/logout/"), "/")
        self.listener.is_active = False
        self.listener.save()
        self.assertContains(self.client.post("/account/login/", {
            "username": "listener", "password": "Listener_test_42",
        }), "errorlist")

    def test_staff_requires_otp_and_cannot_publish(self):
        station_list = reverse("radio_admin:radio_station_changelist")
        review = reverse("radio_admin:station_review", args=["fm"])
        self.client.force_login(self.staff)
        self.assertEqual(self.client.get(station_list).status_code, 302)
        self.otp_login(self.staff)
        self.assertContains(self.client.get("/account/"), "Redazione")
        self.assertEqual(self.client.get(station_list).status_code, 200)
        self.assertNotContains(self.client.get(review), "Pubblica questa revisione")
        self.assertEqual(self.client.post(review, {"review_token": "x"}).status_code, 403)
        for route in ("auth_user", "radio_publication", "radio_device", "radio_supportreport", "radio_agcomrun"):
            self.assertEqual(self.client.get(reverse(f"radio_admin:{route}_changelist")).status_code, 403)

    def test_admin_creation_role_assignment_and_last_admin(self):
        self.otp_login(self.admin)
        self.assertContains(self.client.get("/account/"), "Account e ruoli")
        review = reverse("radio_admin:station_review", args=["fm"])
        self.assertContains(self.client.get(review), "Pubblica questa revisione")
        add = reverse("radio_admin:auth_user_add")
        response = self.client.post(add, {
            "username": "new-operator", "usable_password": "true",
            "password1": "Operator_test_42", "password2": "Operator_test_42",
        })
        self.assertEqual(response.status_code, 302, response.context and response.context.get("errors"))
        operator = User.objects.get(username="new-operator")
        change = reverse("radio_admin:auth_user_change", args=[operator.pk])
        self.assertEqual(self.client.post(change, {
            "username": operator.username, "portal_role": "staff", "is_active": "on",
        }).status_code, 302)
        operator.refresh_from_db()
        self.assertTrue(operator.is_staff and operator.groups.filter(name=STAFF_GROUP).exists())
        self.assertFalse(operator.is_superuser)
        own = reverse("radio_admin:auth_user_change", args=[self.admin.pk])
        response = self.client.post(own, {"username": "admin", "portal_role": "user"})
        self.assertContains(response, "Deve rimanere almeno un amministratore attivo.")
        self.admin.refresh_from_db()
        self.assertTrue(self.admin.is_superuser and self.admin.is_active)
