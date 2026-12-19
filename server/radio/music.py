"""Local AcoustID pilot. Raw Chromaprint words are uint32 little endian."""

import gzip
import io
import json
import os
import sqlite3
import struct
import subprocess
import tempfile
import time
import wave
from collections import Counter
from datetime import date, timedelta
from pathlib import Path

SCHEMA = """
CREATE TABLE IF NOT EXISTS fingerprint(id INTEGER PRIMARY KEY, words BLOB);
CREATE TABLE IF NOT EXISTS anchor(key INTEGER, fp INTEGER, pos INTEGER);
CREATE INDEX IF NOT EXISTS anchor_key ON anchor(key);
CREATE INDEX IF NOT EXISTS anchor_fp ON anchor(fp);
CREATE TABLE IF NOT EXISTS meta(id INTEGER PRIMARY KEY, title TEXT, artist TEXT, album TEXT, year INTEGER);
CREATE TABLE IF NOT EXISTS track_fingerprint(track_id INTEGER, fingerprint_id INTEGER, PRIMARY KEY(track_id,fingerprint_id));
CREATE INDEX IF NOT EXISTS by_fp ON track_fingerprint(fingerprint_id);
CREATE TABLE IF NOT EXISTS track_meta(track_id INTEGER,meta_id INTEGER, PRIMARY KEY(track_id,meta_id));
CREATE TABLE IF NOT EXISTS track_mbid(track_id INTEGER,mbid TEXT, PRIMARY KEY(track_id,mbid));
CREATE TABLE IF NOT EXISTS checkpoint(day TEXT PRIMARY KEY);
"""
TABLES = ("fingerprint", "meta", "track_fingerprint", "track_meta", "track_mbid")


def ingest(db, table, r):
    if table == "fingerprint":
        fid = r["id"]
        words = [w & 0xFFFFFFFF for w in r["fingerprint"]]
        db.execute("DELETE FROM anchor WHERE fp=?", (fid,))
        db.execute(
            "INSERT OR REPLACE INTO fingerprint VALUES (?,?)",
            (fid, struct.pack(f"<{len(words)}I", *words)),
        )
        db.executemany(
            "INSERT INTO anchor VALUES (?,?,?)",
            ((w >> 16, fid, i) for i, w in enumerate(words) if i % 4 == 0),
        )
    elif table == "meta":
        db.execute(
            "INSERT OR REPLACE INTO meta VALUES (?,?,?,?,?)",
            (r["id"], r.get("track"), r.get("artist"), r.get("album"), r.get("year")),
        )
    else:
        key = {
            "track_fingerprint": "fingerprint_id",
            "track_meta": "meta_id",
            "track_mbid": "mbid",
        }[table]
        pair = (r["track_id"], r[key])
        if r.get("disabled") or r.get("deleted"):
            db.execute(f"DELETE FROM {table} WHERE track_id=? AND {key}=?", pair)
        else:
            db.execute(f"INSERT OR IGNORE INTO {table} VALUES (?,?)", pair)


def import_day(state, folder, day):
    import fcntl

    date.fromisoformat(day)
    with (state / "import.lock").open("w") as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        db = sqlite3.connect(state / "working.sqlite3")
        try:
            db.executescript(SCHEMA)
            last = db.execute("SELECT max(day) FROM checkpoint").fetchone()[0]
            if day != last:
                if last and date.fromisoformat(day) != date.fromisoformat(
                    last
                ) + timedelta(days=1):
                    raise ValueError("Incremento fuori sequenza")
                with db:
                    for table in TABLES:
                        with gzip.open(
                            folder / f"{day}-{table}-update.jsonl.gz", "rt"
                        ) as source:
                            for line in source:
                                ingest(db, table, json.loads(line))
                    db.execute("INSERT INTO checkpoint VALUES (?)", (day,))
            # Open queries retain the old inode throughout publication.
            with tempfile.NamedTemporaryFile(dir=state, delete=False) as temp:
                target = Path(temp.name)
            try:
                snapshot = sqlite3.connect(target)
                try:
                    db.backup(snapshot)
                    if snapshot.execute("PRAGMA quick_check").fetchone() != ("ok",):
                        raise ValueError("Indice non integro")
                finally:
                    snapshot.close()
                active = state / "music.sqlite3"
                if active.exists():
                    previous = state / "music.previous.tmp"
                    previous.unlink(missing_ok=True)
                    os.link(active, previous)
                    os.replace(previous, state / "music.previous.sqlite3")
                os.replace(target, active)
            finally:
                target.unlink(missing_ok=True)
        finally:
            db.close()


def validate_clip(body):
    try:
        with wave.open(io.BytesIO(body)) as stream:
            frames = stream.getnframes()
            if (
                stream.getnchannels(),
                stream.getsampwidth(),
                stream.getframerate(),
            ) != (1, 2, 16000):
                raise ValueError("Formato PCM")
            if (
                not 8 * 16000 <= frames <= 20 * 16000
                or len(stream.readframes(frames)) != frames * 2
            ):
                raise ValueError("Durata")
    except (wave.Error, EOFError, struct.error) as exc:
        raise ValueError("WAV") from exc


def extract(body):
    validate_clip(body)
    return fingerprint(body)


def fingerprint(body):
    raw = subprocess.run(
        [
            "ffmpeg",
            "-v",
            "error",
            "-f",
            "wav",
            "-i",
            "pipe:0",
            "-f",
            "chromaprint",
            "-fp_format",
            "raw",
            "pipe:1",
        ],
        input=body,
        capture_output=True,
        timeout=4,
        check=True,
    ).stdout
    return [w for (w,) in struct.iter_unpack("<I", raw)]


def match(db, query, lookup=None):
    deadline = time.monotonic() + 2.5
    db.set_progress_handler(lambda: int(time.monotonic() > deadline), 1000)
    if len(set(query)) < 8:
        return None
    votes = Counter()
    for i, w in enumerate(query):
        hits = db.execute(
            "SELECT fp,pos FROM anchor WHERE key=? LIMIT 257", (w >> 16,)
        ).fetchall()
        if len(hits) <= 256:
            votes.update((fid, pos - i) for fid, pos in hits if pos >= i)
    candidates = {}
    for (fid, offset), support in votes.most_common(32):
        if support < 3:
            break
        data = db.execute(
            "SELECT substr(words,?,?) FROM fingerprint WHERE id=?",
            (offset * 4 + 1, len(query) * 4, fid),
        ).fetchone()[0]
        if len(data) != len(query) * 4:
            continue
        distance = sum(
            (q ^ w).bit_count()
            for q, (w,) in zip(query, struct.iter_unpack("<I", data))
        ) / (32 * len(query))
        if distance > 0.18:
            continue
        for (track,) in db.execute(
            "SELECT track_id FROM track_fingerprint WHERE fingerprint_id=?", (fid,)
        ):
            candidates[track] = min(distance, candidates.get(track, 1))
    identities = {}
    for track, distance in candidates.items():
        ids = db.execute(
            "SELECT mbid FROM track_mbid WHERE track_id=?", (track,)
        ).fetchall()
        identity = ids[0][0] if len(ids) == 1 else track
        if identity not in identities or distance < identities[identity][0]:
            identities[identity] = (distance, track)
    ranked = sorted(identities, key=lambda k: identities[k][0])
    if not ranked or (
        len(ranked) > 1 and identities[ranked[1]][0] - identities[ranked[0]][0] < 0.045
    ):
        return None
    identity = ranked[0]
    track = identities[identity][1]
    if isinstance(identity, str) and lookup:
        metadata = lookup(identity)
        if metadata:
            return dict(
                metadata,
                musicbrainz_id=identity,
                action={"type": "youtube_search", "query": metadata["primary_artist"]},
            )
    rows = db.execute(
        """SELECT DISTINCT title,artist,album,year FROM meta JOIN track_meta
                         ON meta.id=meta_id WHERE track_id=? AND title<>'' AND artist<>''""",
        (track,),
    ).fetchall()
    if len({(r[0], r[1]) for r in rows}) != 1:
        return None
    title, artist = rows[0][:2]
    result = {
        "title": title,
        "artist": artist,
        "action": {"type": "youtube_search", "query": artist},
    }
    for i, key in [(2, "album"), (3, "year")]:
        if rows[0][i] and all(r[i] == rows[0][i] for r in rows):
            result[key] = rows[0][i]
    if isinstance(identity, str):
        result["musicbrainz_id"] = identity
    return result


from contextlib import contextmanager


@contextmanager
def audio_slot(state):
    import fcntl

    for i in range(4):
        with (state / f"audio-{i}.lock").open("a") as lock:
            try:
                fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
            except BlockingIOError:
                continue
            yield
            return
    raise BlockingIOError
