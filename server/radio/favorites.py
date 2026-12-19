from uuid import UUID

from django.http import HttpResponse, JsonResponse
from django.views.decorators.cache import never_cache
from django.views.decorators.http import require_GET, require_POST

from .directory import published
from .models import FavoriteStation


def catalog_index():
    _, stations = published()
    return {station["id"]: station for station in stations}


@never_cache
@require_GET
def profile(request):
    if not request.user.is_authenticated:
        return HttpResponse(status=401)
    items = FavoriteStation.objects.filter(user=request.user).order_by("id")
    if request.GET.get("stations") != "1":
        return JsonResponse({"ids": list(items.values_list("station_id", flat=True))})
    rows = catalog_index()
    return JsonResponse({"stations": [
        rows.get(str(item.station_id), {"id": item.station_id, "name": item.name, "removed": True})
        for item in items
    ]})


@never_cache
@require_POST
def change(request, pk):
    if not request.user.is_authenticated:
        return HttpResponse(status=401)
    action = request.POST.get("action")
    if action == "remove":
        FavoriteStation.objects.filter(user=request.user, station_id=pk).delete()
    elif action == "add":
        row = catalog_index().get(str(pk))
        if not row:
            return HttpResponse(status=404)
        FavoriteStation.objects.get_or_create(
            user=request.user, station_id=pk, defaults={"name": row["name"]},
        )
    else:
        return HttpResponse(status=400)
    return HttpResponse(status=204)


@require_GET
def browser_lookup(request):
    values = request.GET.getlist("id")
    if len(values) > 50:
        return HttpResponse(status=400)
    try:
        ids = {str(UUID(value)) for value in values}
    except ValueError:
        return HttpResponse(status=400)
    rows = catalog_index()
    return JsonResponse({"stations": [rows[pk] for pk in ids if pk in rows]})
