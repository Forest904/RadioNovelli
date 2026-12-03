import asyncio
import json
from pathlib import Path
import time

from django.core.management.base import BaseCommand, CommandError
from django.db import close_old_connections

from ...agcom.browser import Portal, RegionalLimit, browser_context, load_profile, probe
from ...agcom.geography import PROVINCES
from ...agcom.workbook import CountMismatch, InvalidExport, parse
from ...agcom.worker import exclusive_worker, next_run, recover_interrupted


async def verify_region(region, output):
    profile = load_profile()
    output.mkdir(mode=0o700)
    async with browser_context() as (context, temporary):
        portal = Portal(context, temporary, profile)

        async def sample(province):
            result = await portal.acquire(region, province)
            stem = region + (f"-{province}" if province else "")
            if result.content:
                (output / f"{stem}.xls").write_bytes(result.content)
            (output / f"{stem}.json").write_text(json.dumps({
                "region": region, "province": province,
                "count": result.count, "original_name": result.name,
            }), encoding="utf-8")
            return parse(result.content, region, province, result.count)

        regional_total = None
        try:
            regional = await sample("")
        except (RegionalLimit, CountMismatch) as exc:
            regional = None
            if isinstance(exc, RegionalLimit):
                regional_total = exc.total
            else:
                regional_total = json.loads((output / f"{region}.json").read_text(encoding="utf-8"))["count"]
            (output / "regional-limit.txt").write_text(str(exc), encoding="utf-8")
        provincial = {}
        for province in PROVINCES[region]:
            rows = await sample(province)
            if rows.keys() & provincial.keys():
                raise InvalidExport("ID condivisi fra più province")
            provincial.update(rows)
        if regional is not None and regional != provincial:
            raise InvalidExport("I contenuti dell’export regionale e quelli provinciali divergono")
        if regional_total is not None and regional_total != len(provincial):
            raise InvalidExport("Il totale regionale diverge dall’unione delle province")
        return {"region": region, "plant_count": len(provincial), "export_mode": (
            "regional" if regional is not None else "provincial"
        )}


class Command(BaseCommand):
    help = "Elabora richieste AGCOM accodate dal pannello oppure verifica il portale con Playwright."

    def add_arguments(self, parser):
        mode = parser.add_mutually_exclusive_group()
        mode.add_argument("--watch", action="store_true")
        mode.add_argument("--probe", action="store_true")
        mode.add_argument("--verify-region", choices=PROVINCES)
        parser.add_argument("--output", type=Path)

    def handle(self, *args, **options):
        try:
            with exclusive_worker():
                if options["probe"]:
                    self.stdout.write(json.dumps(asyncio.run(probe()), ensure_ascii=False, indent=2))
                    return
                if options["verify_region"]:
                    if not options["output"]:
                        raise CommandError("Specificare --output con una directory nuova")
                    result = asyncio.run(verify_region(options["verify_region"], options["output"]))
                    self.stdout.write(json.dumps(result, ensure_ascii=False))
                    return
                recover_interrupted()
                while True:
                    close_old_connections()
                    next_run()
                    if not options["watch"]:
                        return
                    time.sleep(2)
        except (InvalidExport, OSError) as exc:
            raise CommandError(str(exc)) from exc
