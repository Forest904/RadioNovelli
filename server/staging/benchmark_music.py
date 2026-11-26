"""Exercise the HTTP endpoint on staging from an authorized local WAV corpus."""

import argparse
import hashlib
import json
import math
import os
import time
from collections import Counter, defaultdict
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from urllib.error import HTTPError
from urllib.request import Request, urlopen


def evaluate(manifest, base, split):
    rows = json.loads(manifest.read_text())
    groups = {}
    digests = set()
    selected = []
    negatives_categories = {"absent", "speech", "silence", "jingle", "ad", "ambiguous"}
    for row in rows:
        category = row["category"]
        if category not in negatives_categories | {
            "clean_covered",
            "fm",
            "web",
            "fm_simulated",
            "web_simulated",
        }:
            raise ValueError("Unknown category")
        expected = row["expected"]
        if category in negatives_categories:
            if expected is not None:
                raise ValueError("Negative clip must expect an empty result")
        elif not isinstance(expected, dict) or not (
            expected.get("musicbrainz_id")
            or (expected.get("title") and expected.get("artist"))
        ):
            raise ValueError(
                "Positive clip must specify a recording ID or title and artist"
            )
        group = row["recording_group"]
        if not group or not row["rights"] or row["split"] not in {"tune", "evaluation"}:
            raise ValueError("Missing split, group or rights")
        if groups.setdefault(group, row["split"]) != row["split"]:
            raise ValueError("Recording appears in both splits")
        clip = (manifest.parent / row["file"]).read_bytes()
        digest = hashlib.sha256(clip).digest()
        if digest in digests:
            raise ValueError("Duplicate WAV")
        digests.add(digest)
        if row["split"] == split:
            selected.append(row)
    repertoire = {}
    for row in selected:
        if "covered" in row:
            if type(row["covered"]) is not bool:
                raise ValueError("covered must be a verified boolean")
            group = row["recording_group"]
            if repertoire.setdefault(group, row["covered"]) != row["covered"]:
                raise ValueError("Inconsistent reference coverage")
    tokens = os.environ.get("RADIO_BENCH_TOKENS", "").split() or [
        os.environ["RADIO_BENCH_TOKEN"]
    ]
    if len(tokens) != len(set(tokens)):
        raise ValueError("Duplicate simulated device")
    batch_size = 24 * len(tokens)

    def query(item):
        index, row = item
        token = tokens[index % len(tokens)]
        data = (manifest.parent / row["file"]).read_bytes()
        req = Request(
            base.rstrip("/") + "/api/v1/music/recognize",
            data=data,
            headers={"Content-Type": "audio/wav", "Authorization": "Bearer " + token},
        )
        # A benchmark token has the ordinary device budget. Pace between batches.
        start = time.monotonic()
        try:
            with urlopen(req, timeout=15) as r:
                if r.status == 204:
                    outcome = "miss" if row["expected"] else "empty"
                else:
                    song = json.load(r)
                    outcome = (
                        "correct"
                        if row["expected"]
                        and all(song.get(k) == v for k, v in row["expected"].items())
                        else "wrong"
                    )
        except (HTTPError, OSError, ValueError):
            outcome = "error"
        return row["category"], outcome, time.monotonic() - start

    stats = defaultdict(Counter)
    latencies = []
    with ThreadPoolExecutor(max_workers=4) as pool:
        for i in range(0, len(selected), batch_size):
            if i:
                time.sleep(61)
            for category, outcome, duration in pool.map(
                query, enumerate(selected[i : i + batch_size])
            ):
                stats[category][outcome] += 1
                latencies.append(duration)
    p95 = sorted(latencies)[math.ceil(len(latencies) * 0.95) - 1] if latencies else None
    clean = stats["clean_covered"]
    negatives = sum(
        stats[k].total()
        for k in ("absent", "speech", "silence", "jingle", "ad", "ambiguous")
    )
    passed = bool(
        split == "evaluation"
        and clean.total()
        and clean["correct"] / clean.total() >= 0.9
        and negatives >= 1000
        and all(not c["wrong"] and not c["error"] for c in stats.values())
        and p95 is not None
        and p95 < 3
    )
    print(
        json.dumps(
            {
                "split": split,
                "groups": stats,
                "negatives": negatives,
                "p95_s": p95,
                "workers": 4,
                "verified_reference_coverage": {
                    "present": sum(repertoire.values()),
                    "checked": len(repertoire),
                },
                "pass": passed,
            },
            indent=2,
        )
    )
    return passed


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("manifest", type=Path)
    parser.add_argument("base")
    parser.add_argument("--split", choices=["tune", "evaluation"], default="evaluation")
    args = parser.parse_args()
    raise SystemExit(0 if evaluate(args.manifest, args.base, args.split) else 1)
