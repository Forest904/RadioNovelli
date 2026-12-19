from django.contrib.auth import views as auth
from django.urls import path, re_path, reverse_lazy

from . import directory, portal, views
from .admin import site

urlpatterns = [
    path("", portal.home, name="portal_home"),
    path("account/", portal.account, name="portal_account"),
    path("account/login/", auth.LoginView.as_view(
        template_name="portal/login.html", next_page=reverse_lazy("portal_account")
    ), name="portal_login"),
    path("account/logout/", auth.LogoutView.as_view(next_page=reverse_lazy("portal_home")), name="portal_logout"),
    path("account/password/", auth.PasswordChangeView.as_view(
        template_name="portal/password.html", success_url=reverse_lazy("portal_password_done")
    ), name="portal_password"),
    path("account/password/done/", auth.PasswordChangeDoneView.as_view(
        template_name="portal/password_done.html"
    ), name="portal_password_done"),
    path("health/sync", views.health_sync),
    path("health/music", views.health_music),
    path("admin/", site.urls),
    path("api/v1/sync", views.sync),
    path("api/v1/web/stations", directory.stations),
    path("api/v1/web/facets", directory.facets),
    re_path(r"^artifacts/(?P<digest>[0-9a-f]{64})$", views.download),
    path("api/v1/music/recognize", views.recognize),
    path("youtube/", views.search_page),
    path("youtube/player/", views.youtube_player_page),
    path("api/v1/youtube/search", views.youtube),
    path("api/v1/diagnostics", views.diagnostics),
    path("api/v1/support/report", views.support_report),
]
