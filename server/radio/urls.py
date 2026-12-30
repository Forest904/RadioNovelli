from django.contrib.auth import views as auth
from django.urls import path, re_path, reverse_lazy

from . import directory, favorites, listeners, maintenance, operations as ops, portal, views, workflows
from .agcom import views as agcom

urlpatterns = [
    path("operazioni/qualita/", maintenance.quality, name="ops_quality"),
    path("operazioni/rapida/", maintenance.quick, name="ops_quick"),
    path("operazioni/generi/", maintenance.genres, name="ops_genres"),
    path("operazioni/cronologia/", maintenance.history, name="ops_history"),
    path("operazioni/duplicati/", maintenance.pairs, name="ops_pairs"),
    path("operazioni/stazioni/<uuid:pk>/confronto/", maintenance.compare, name="ops_compare"),
    path("operazioni/stazioni/<uuid:pk>/diretta/", listeners.configure, name="ops_metadata"),
    path("operazioni/supporto/web/", listeners.inbox, name="ops_inbox"),
    path("api/v1/web/<uuid:pk>/issue", listeners.report_issue, name="web_issue"),
    path("api/v1/web/<uuid:pk>/playing", listeners.now_playing, name="web_playing"),
    path("api/v1/web/discover", directory.discover, name="web_discover"),
    path("", portal.home, name="portal_home"),
    path("preferiti/", portal.home, {"favorites_view": True}, name="portal_favorites"),
    path("preferiti/profilo/", favorites.profile, name="favorites_profile"),
    path("preferiti/profilo/<uuid:pk>/", favorites.change, name="favorites_change"),
    path("preferiti/stazioni/", favorites.browser_lookup, name="favorites_lookup"),
    path("account/", portal.account, name="portal_account"),
    path("account/login/", auth.LoginView.as_view(
        template_name="portal/login.html", next_page=reverse_lazy("portal_account")
    ), name="portal_login"),
    path("account/logout/", auth.LogoutView.as_view(next_page=reverse_lazy("portal_home")), name="portal_logout"),
    path("account/password/", portal.PortalPasswordChange.as_view(), name="portal_password"),
    path("account/password/done/", auth.PasswordChangeDoneView.as_view(
        template_name="portal/password_done.html"
    ), name="portal_password_done"),
    path("health/sync", views.health_sync),
    path("health/music", views.health_music),
    path("operazioni/", ops.index, name="ops_index"),
    path("operazioni/fm/", ops.stations, {"fm": True}, name="ops_fm"),
    path("operazioni/fm/nuova/", ops.station, {"fm": True}, name="ops_fm_add"),
    path("operazioni/completa/", workflows.start, name="ops_complete"),
    path("operazioni/percorso/avvia/<str:kind>/", workflows.start, name="ops_start"),
    path("operazioni/percorso/<uuid:pk>/", workflows.navigate, name="ops_move"),
    path("operazioni/stazioni/", ops.stations, name="ops_stations"),
    path("operazioni/stazioni/nuova/", ops.station, name="ops_station_add"),
    path("operazioni/stazioni/<uuid:pk>/", ops.station, name="ops_station"),
    path("operazioni/storico-stream/<str:kind>/<uuid:pk>/", maintenance.history_stream, name="ops_stream_history"),
    path("operazioni/fonti/", ops.directory, name="ops_sources"),
    path("operazioni/fonti/<uuid:pk>/stabilita/", ops.stability, name="ops_stability"),
    path("operazioni/fonti/<uuid:pk>/", ops.source, name="ops_source"),

    re_path(r"^(?:operazioni/cataloghi|admin/radio/station/review)/(?:fm|web|web-directory)/$",
            ops.legacy, {"destination": "ops_stations"}),
    path("operazioni/pubblicazioni/", ops.publications, name="ops_publications"),
    path("operazioni/pubblicazioni/<int:pk>/", ops.publication, name="ops_publication"),
    path("operazioni/account/", ops.accounts, name="ops_accounts"),
    path("operazioni/account/nuovo/", ops.account, name="ops_account_add"),
    path("operazioni/account/<int:pk>/", ops.account, name="ops_account"),
    path("operazioni/dispositivi/", ops.devices, name="ops_devices"),
    path("operazioni/dispositivi/nuovo/", ops.device_add, name="ops_device_add"),
    re_path(r"^operazioni/dispositivi/(?P<pk>[0-9a-f]{64})/$", ops.device, name="ops_device"),
    path("operazioni/supporto/", ops.support, name="ops_support"),
    path("operazioni/supporto/<uuid:pk>/", ops.report, name="ops_report"),
    path("operazioni/supporto/<uuid:pk>/elimina/", ops.delete_report, name="ops_report_delete"),
    path("operazioni/catasto/", agcom.overview, name="ops_agcom"),
    path("operazioni/catasto/<int:run_id>/", agcom.detail, name="ops_agcom_detail"),
    path("operazioni/catasto/<int:run_id>/report/", agcom.report, name="ops_agcom_report"),
    path("operazioni/catasto/<int:run_id>/export/<int:export_id>/impianti/", agcom.export_plants, name="ops_agcom_export_plants"),
    path("operazioni/catasto/<int:run_id>/original/<int:export_id>/", agcom.original, name="ops_agcom_original"),
    path("api/v1/sync", views.sync),
    path("api/v1/device/status", views.device_status),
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


# Bookmarks from the previous operations panel.
for old, destination in {
    "": "ops_index", "login/": "portal_login", "password_change/": "portal_password",
    "auth/user/": "ops_accounts", "auth/user/add/": "ops_account_add",
    "auth/user/<int:pk>/change/": "ops_account",
    "radio/station/": "ops_stations", "radio/station/add/": "ops_station_add",
    "radio/station/<uuid:pk>/change/": "ops_station",
    "radio/directorystation/": "ops_sources", "radio/directorystation/<uuid:pk>/change/": "ops_source",
    "radio/publication/": "ops_publications", "radio/publication/<int:pk>/change/": "ops_publication",
    "radio/device/": "ops_devices", "radio/device/add/": "ops_device_add", "radio/device/<str:pk>/change/": "ops_device",
    "radio/supportreport/": "ops_support", "radio/supportreport/<uuid:pk>/change/": "ops_report",
    "radio/agcomrun/": "ops_agcom", "radio/agcomrun/<int:run_id>/": "ops_agcom_detail",
    "radio/agcomrun/<int:run_id>/report/": "ops_agcom_report",
    "radio/agcomrun/<int:run_id>/original/<int:export_id>/": "ops_agcom_original",
}.items():
    urlpatterns.append(path(f"admin/{old}", ops.legacy, {"destination": destination}))
