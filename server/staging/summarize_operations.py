"""Summarize an operator-selected window of staging application logs."""

import argparse
import json
import math
import re
from collections import Counter, defaultdict


def summarize(lines):
    latency = defaultdict(Counter)
    statuses = defaultdict(Counter)
    jobs = defaultdict(dict)
    signals = Counter()
    for line in lines:
        request = re.search(r"endpoint=(\w+) status=(\d{3}) duration_ms=(\d+)", line)
        if request:
            name, status, duration = request.groups()
            latency[name][int(duration)] += 1
            statuses[name][status] += 1
        job = re.search(
            r"job=(\w+) outcome=(ok|failed) duration_ms=(\d+) maxrss_kib=(\d+)", line
        )
        if job:
            name, outcome, duration, rss = job.groups()
            last = jobs[name]
            last.update(
                last_outcome=outcome,
                last_duration_ms=int(duration),
                last_maxrss_kib=int(rss),
                failures=last.get("failures", 0) + (outcome == "failed"),
            )
        for signal in ["audio_pool=saturated", "youtube_budget=exhausted"]:
            if signal in line:
                signals[signal] += 1
    endpoints = {}
    for name, buckets in latency.items():
        target = math.ceil(buckets.total() * 0.95)
        seen = 0
        for ms, n in sorted(buckets.items()):
            seen += n
            if seen >= target:
                break
        endpoints[name] = {"statuses": statuses[name], "p95_ms": ms}
    return {"endpoints": endpoints, "jobs": jobs, "signals": signals}


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("log", nargs="?", type=argparse.FileType("r"), default="-")
    args = parser.parse_args()
    print(json.dumps(summarize(args.log), indent=2))
