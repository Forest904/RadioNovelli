from django.urls import path, re_path

from . import directory, views
from .admin import site

urlpatterns = [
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
