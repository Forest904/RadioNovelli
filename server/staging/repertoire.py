"""Count radio playlist credits with at least one locally indexed fingerprint."""

import argparse
import csv
import json
import sqlite3
import unicodedata
from pathlib import Path


def normalized(text):
    return " ".join(unicodedata.normalize("NFKC", text).casefold().split())


def report(index, playlist):
    with playlist.open(encoding="utf-8-sig", newline="") as f:
        requested = {
            (normalized(r["title"]), normalized(r["artist"])) for r in csv.DictReader(f)
        }
    if not requested:
        raise ValueError("Empty station sample")
    confirmed = set()
    db = sqlite3.connect(index.resolve().as_uri() + "?mode=ro&immutable=1", uri=True)
    try:
        for title, artist in db.execute("""SELECT DISTINCT m.title,m.artist FROM meta m
                    JOIN track_meta tm ON tm.meta_id=m.id
                    JOIN track_fingerprint tf ON tf.track_id=tm.track_id
                    JOIN fingerprint f ON f.id=tf.fingerprint_id WHERE m.title IS NOT NULL AND m.artist IS NOT NULL"""):
            pair = normalized(title), normalized(artist)
            if pair in requested:
                confirmed.add(pair)
        day = db.execute("SELECT max(day) FROM checkpoint").fetchone()[0]
    finally:
        db.close()
    print(
        json.dumps(
            {
                "index_day": day,
                "distinct_credits": len(requested),
                "linked_exact_credits": len(confirmed),
                "unconfirmed": len(requested - confirmed),
            },
            indent=2,
        )
    )


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("index", type=Path)
    parser.add_argument("playlist", type=Path)
    args = parser.parse_args()
    report(args.index, args.playlist)
