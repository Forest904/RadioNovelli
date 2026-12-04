"""Bench transport, partition table and ARM ext4 regression checks."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import struct
import subprocess
import tarfile
import tempfile
import threading
import unittest.mock

import storage25_delivery as delivery
import storage25_lan as lan


def checked(*args, **kwargs):
    return subprocess.run(args, check=True, stdout=subprocess.PIPE, stderr=subprocess.PIPE, **kwargs)


def transport_test(root, before, curl):
    creds = root / "credentials"
    lan.credentials(creds, "127.0.0.1")
    fixture = root / "artifact"
    fixture.write_bytes(bytes(range(256)) * 16384)
    tls = (creds / "server.pem", creds / "server.key", creds / "ca.pem")
    # Keep the real sector set while making the filesystem portions small for this protocol test.
    part = b"part of a synthetic p10" * 100
    sizes = {**{f"partition-lba-{n:08d}.bin": 512 for n in lan.SECTORS}, "p10-00.bin": len(part)}
    with unittest.mock.patch.multiple(lan, PARTS=sizes, CHUNKS=1), \
         lan.server("127.0.0.1", 0, root / "backup", {"artifact": fixture}, *tls) as server:
        metrics = {}
        worker = threading.Thread(target=server.serve_forever)
        worker.start()
        try:
            origin = f"https://127.0.0.1:{server.server_port}"
            base = [*curl, "--disable", "--noproxy", "*", "--silent", "--show-error", "--fail",
                    "--cacert", str(creds / "ca.pem")]
            unauth = subprocess.run([*base, origin + "/health"], capture_output=True)
            assert unauth.returncode, "Missing client certificate accepted"
            base += ["--cert", str(creds / "client.pem"), "--key", str(creds / "client.key")]
            assert checked(*base, origin + "/health").stdout == b"radio4g-storage25\n"
            premature = subprocess.run([*base, origin + "/receipt"], capture_output=True)
            assert premature.returncode == 22
            assert hashlib.sha256(checked(*base, origin + "/artifacts/artifact").stdout).digest() == hashlib.sha256(fixture.read_bytes()).digest()
            posts = {f"partition-lba-{n:08d}.bin": (before / f"partition-lba-{n:08d}.bin").read_bytes()
                     for n in lan.SECTORS}
            posts["p10-00.bin"] = part
            for name, data in posts.items():
                sample = root / "sample"
                sample.write_bytes(data)
                sha = hashlib.sha256(data).hexdigest()
                target = origin + "/backup/" + name
                invalid = subprocess.run([*base, "-H", "X-Content-SHA256: " + "0" * 64,
                                          "-T", str(sample), target], capture_output=True)
                assert invalid.returncode == 22 and not (root / "backup" / name).exists()
                for _ in range(2):
                    checked(*base, "-H", "X-Content-SHA256: " + sha, "-T", sample, target)
                assert checked(*base, target).stdout == data
            result = checked(*base, origin + "/receipt").stdout.decode()
            assert f"{lan.OLD_TABLE}  table\n" in result
            assert f"{hashlib.sha256(part).hexdigest()}  p10\n" in result
            metrics["sha"] = hashlib.sha256(part).hexdigest()
        finally:
            server.shutdown()
            worker.join()
    print("STORAGE25_ARM_LAN_PASS mTLS, download, resume, rejected digest, complete receipt", metrics["sha"])


def filesystem_test(root, capture, qemu, bins):
    sectors = delivery.table(capture)
    disk = root / "table"
    with disk.open("wb") as stream:
        stream.truncate(15269888 * 512)
        for lba, data in sectors.items():
            stream.seek(lba * 512)
            stream.write(data)
    checked("sfdisk", "--verify", disk)
    output = checked("sfdisk", "--json", disk).stdout
    geometry = json.loads(output)["partitiontable"]["partitions"]
    by_number = {int(part["node"].split("table")[1]): part for part in geometry}
    assert (by_number[10]["start"], by_number[10]["size"]) == (3272704, 5242880)
    assert (by_number[4]["start"], by_number[4]["size"]) == (8523776, 6356992)
    image = root / "p10.img"
    snapshot = root / "old.img"
    image.touch()
    # Sparse representative filesystem. Rehearse a whole-image save/grow/restore.
    subprocess.run(["truncate", "-s", "2048M", image], check=True)
    uuid = "0d52e73e-cf1f-43d0-a574-ae29aab6fb90"
    checked(qemu, bins/"mke2fs", "-t", "ext4", "-F", "-b", "1024", "-U", uuid, image)
    seed = root / "preserved"
    seed.write_text("test filesystem state\n")
    checked("debugfs", "-w", "-R", f"write {seed} /preserved", image)
    checked(qemu, bins/"e2fsck", "-f", "-n", image)
    checked("cp", "--sparse=always", image, snapshot)
    before = checked(qemu, bins/"dumpe2fs", "-h", image).stdout
    checked("truncate", "-s", "2560M", image)
    checked(qemu, bins/"resize2fs", image)
    checked(qemu, bins/"e2fsck", "-f", "-n", image)
    after = checked(qemu, bins/"dumpe2fs", "-h", image).stdout
    assert b"2621440" in after and before != after
    assert checked("debugfs", "-R", "cat /preserved", image).stdout == seed.read_bytes()
    checked("cp", "--sparse=always", snapshot, image)
    checked(qemu, bins/"e2fsck", "-f", "-n", image)
    assert checked("debugfs", "-R", "cat /preserved", image).stdout == seed.read_bytes()
    assert checked(qemu, bins/"dumpe2fs", "-h", image).stdout == before
    checked("truncate", "-s", "3104M", image)
    p4_uuid = "436b6660-170a-4ad0-b345-cf950b83b59f"
    checked(qemu, bins/"mke2fs", "-t", "ext4", "-F", "-U", p4_uuid,
            "-L", "data", "-E", "lazy_itable_init=0,lazy_journal_init=0", image)
    checked(qemu, bins/"e2fsck", "-f", "-n", image)
    assert p4_uuid.encode() in checked(qemu, bins/"dumpe2fs", "-h", image).stdout
    print("STORAGE25_ARM_EXT4_PASS table, p10 grow/restore, p4 recreate, UUID checks")


def cache_test(root, qemu, tool):
    identity = b"150100384753443452137d1358903400|0d52e73e-cf1f-43d0-a574-ae29aab6fb90|"
    prior = hashlib.sha256(identity + b"radio4g-u28a-v2-2gib|3272704|4194304|7475200|7405568").digest()
    current = hashlib.sha256(identity + b"radio4g-u28a-v3-2p5gib|3272704|5242880|8523776|6356992").digest()
    for kind in (1, 2):
        data = bytearray(192 + 196)
        struct.pack_into("<8s6I", data, 0, b"R4GCACHE", 1, kind, len(data), 1, 0x80a, kind)
        data[96:128] = prior
        data[192:] = bytes(range(196))
        data[160:192] = hashlib.sha256(data).digest()
        source, target, replay = (root / f"cache-{kind}-{name}" for name in ("source", "target", "replay"))
        source.write_bytes(data)
        source.chmod(0o600)
        checked(qemu, tool, source, target)
        translated = target.read_bytes()
        assert translated[:96] == data[:96] and translated[96:128] == current
        assert translated[128:160] == data[128:160] and translated[192:] == data[192:]
        assert hashlib.sha256(translated[:160] + bytes(32) + translated[192:]).digest() == translated[160:192]
        checked(qemu, tool, target, replay)
        assert replay.read_bytes() == translated
        data[-1] ^= 1
        source.write_bytes(data)
        rejected = subprocess.run([qemu, tool, source, root / "bad"], capture_output=True)
        assert rejected.returncode and not (root / "bad").exists()
    print("STORAGE25_ARM_CACHE_PASS FM/DAB records, new binding, retry, corrupt input")


def stage_test(root, bundle, legacy_runtime):
    """Run the real stage shell with dummy disk nodes and recorded mount operations."""
    from shutil import copyfile
    stage_root = root / "fake"
    for name in ("bin", "dev", "proc", "persist/bundles", "etc", "run/storage25-net", "tmp"):
        (stage_root / name).mkdir(parents=True, exist_ok=True)
    (stage_root / "proc/cmdline").touch()
    (stage_root / "proc/mounts").touch()
    (stage_root / "proc/sys/kernel").mkdir(parents=True)
    (stage_root / "proc/sys/kernel/tainted").write_text("0")
    (stage_root / "run/storage25-net/origin").write_text("https://127.0.0.1:9443\n")
    (stage_root / "init").write_text("RADIO4G_STORAGE_RESCUE_RAM_ONLY\n")
    disk = stage_root / "sys/class/block/mmcblk2"
    for suffix in ("", "p4", "p10", "boot0", "boot1"):
        Path(str(disk) + suffix).mkdir(parents=True)
    for name, value in {"2/device/cid": delivery.CID, "2/size": 15269888,
                        "2/queue/logical_block_size": 512, "2boot0/force_ro": 1, "2boot1/force_ro": 1,
                        "2p4/start": 8523776, "2p4/size": 6356992,
                        "2p10/start": 3272704, "2p10/size": 5242880}.items():
        path = stage_root / "sys/class/block" / ("mmcblk" + name)
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(str(value))
    image = stage_root / "dev/mmcblk2"
    # Use the same preserved sectors as the recorded fixture with the three reviewed replacements.
    import runpy
    entries = runpy.run_path(str(delivery.APP / "package-persistent.py"))["entries"](
        bundle / "rescue/initramfs.cpio.gz")
    with image.open("wb") as stream:
        stream.truncate(15269888 * 512)
        for lba in lan.SECTORS:
            changed = bundle / f"table-after-{lba}.bin"
            data = changed.read_bytes() if changed.exists() else (root / f"original-{lba}").read_bytes()
            stream.seek(lba * 512)
            stream.write(data)
    for name in ("p4", "p10"):
        Path(str(image) + name).touch()
    marker = stage_root / "persist/radio4g-layout"
    marker.write_text("radio4g-u28a-v2-2gib\n")
    current = stage_root / "persist/bundles" / delivery.OLD_SLOT
    (current / "boot").mkdir(parents=True)
    (current / "browser").mkdir()
    with tarfile.open(bundle / "fallback.tar.gz") as payload:
        for name in ("zImage", "board.dtb"):
            (current / "boot" / name).write_bytes(payload.extractfile("boot/" + name).read())
    copyfile(legacy_runtime, current / "browser/runtime.squashfs")
    (stage_root / "etc/storage25-delivery.conf").write_bytes(entries["etc/storage25-delivery.conf"][1])
    script = entries["usr/bin/storage25-maintenance"][1].decode()
    prefixes = ("/proc/", "/sys/", "/dev/mmcblk2", "/persist", "/data", "/run/",
                "/tmp/", "/etc/storage25-delivery.conf", "/init ||")
    script = re.sub("|".join(map(re.escape, prefixes)),
                    lambda match: str(stage_root) + match[0], script)
    path = stage_root / "maintenance.sh"
    path.write_text(script)
    stub = {
        "curl": """while [ "$#" -gt 1 ]; do
 case "$1" in --output) dest=$2; shift;; esac; shift
done
case "$1" in */health) echo radio4g-storage25;; *) cp "$ARTIFACTS/${1##*/}" "$dest";; esac""",
        "df": """printf 'Filesystem blocks used available\nfixture 0 0 %s\n' "$AVAILABLE" """,
        "pidof": "exit 1",
        "mount": """last=
for item do last=$item; done
case "$*" in *remount,ro*|*ro,noload*) mode=ro;; *) mode=rw;; esac
printf '%s/dev/mmcblk2p10 %s ext4 %s,nosuid 0 0\n' "$STAGE_ROOT" "$last" "$mode" > "$STAGE_ROOT/proc/mounts"
echo "$mode" >> "$STAGE_ROOT/mount-actions" """,
        "umount": """: > "$STAGE_ROOT/proc/mounts" """,
        "blkid": """case "$1" in *p10) echo 'UUID="0d52e73e-cf1f-43d0-a574-ae29aab6fb90"';;
*) echo 'UUID="436b6660-170a-4ad0-b345-cf950b83b59f"';; esac""",
        "sync": "exit 0",
    }
    for name, body in stub.items():
        file = stage_root / "bin" / name
        file.write_text("#!/bin/sh\nset -eu\n" + body + "\n")
        file.chmod(0o700)
    env = dict(os.environ, STAGE_ROOT=str(stage_root), PATH=f"{stage_root}/bin:/usr/bin:/bin",
               ARTIFACTS=str(bundle))
    failure = subprocess.run(["sh", path, "stage"], env=dict(env, AVAILABLE="1000"), capture_output=True)
    assert failure.returncode and b"insufficient p10 space" in failure.stderr, failure.stderr
    assert (stage_root / "mount-actions").read_text().splitlines() == ["ro"]
    assert marker.read_text() == "radio4g-u28a-v2-2gib\n"
    result = subprocess.run(["sh", path, "stage"], env=dict(env, AVAILABLE="1000000"),
                            capture_output=True)
    assert result.returncode == 0, (result.stdout, result.stderr)
    assert b"STORAGE25_PAIR_READY" in result.stdout, result.stdout
    assert marker.read_text() == "radio4g-u28a-v3-2p5gib\n"
    assert (stage_root / "proc/mounts").read_text() == ""
    releases = json.loads((bundle / "slots.json").read_bytes())
    for slot in releases.values():
        stored = stage_root / "persist/bundles" / slot["id"]
        assert delivery.digest(stored / "app/current/radio4g-ui") == slot["components"]["app/radio4g-ui"]["sha256"]
        assert delivery.digest(stored / "browser/runtime.squashfs") == slot["components"]["browser/runtime.squashfs"]["sha256"]
        assert delivery.digest(stored / "boot/initramfs.cpio.gz") == slot["components"]["boot/initramfs.cpio.gz"]["sha256"]
    print("STORAGE25_STAGE_PASS insufficient-space refusal, both verified slots, RO and unmount")


def p4_disposition_test(root):
    """Exercise the pre-format guard against an ordinary Camera archive."""
    data = root / "data"
    records = data / "radio4g/v1"
    for relative in ("lost+found", "radio4g/v1/camera/00000001",
                     "radio4g/v1/camera/.00000002.tmp",
                     "radio4g/v1/camera-orientation", "radio4g/v1/microphone"):
        (data / relative).mkdir(parents=True)
    for relative in ("camera/00000001/raw.uyvy", "camera/.00000002.tmp/record",
                     "camera-orientation/00000001", "microphone/m000001-s0-g0-f0.wav.sha256"):
        (records / relative).touch()
    script = (delivery.HERE / "storage25-maintenance.sh").read_text()
    guard = script.split("verify_discardable_p4() {", 1)[1].split("\nprepare_caches()", 1)[0]
    guard = re.sub(r"/data(?=/|[\s|)])", str(data), guard)
    guard = guard.replace('mount -t ext4 -o ro,noload,nosuid,nodev,noexec "$p4"', "test -d", 1)
    runner = ("set -eu\nwork=" + str(root) +
              '\nfail() { echo "$*" >&2; exit 1; }\nclose_mount() { :; }\n' +
              "verify_discardable_p4() {" + guard + "\nverify_discardable_p4\n")
    checked("sh", input=runner, text=True)
    for name in ("unexpected.txt", "first.uyvy"):
        foreign = records / "camera/00000001" / name
        if name == "first.uyvy":
            foreign.symlink_to("/dev/null")
            expected = "unexpected p4 link"
        else:
            foreign.touch()
            expected = "unexpected p4 photo entry"
        rejected = subprocess.run(["sh"], input=runner, text=True, capture_output=True)
        assert rejected.returncode and expected in rejected.stderr, rejected.stderr
        foreign.unlink()
    print("STORAGE25_P4_DISPOSITION_PASS photo directories, orientation, WAV sidecars, unexpected entries")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("capture", "qemu", "curl", "ext4", "cache"):
        parser.add_argument("--" + name, required=True, type=Path)
    parser.add_argument("--delivery", type=Path)
    parser.add_argument("--legacy-runtime", type=Path)
    args = parser.parse_args()
    if bool(args.delivery) != bool(args.legacy_runtime):
        parser.error("--delivery and --legacy-runtime must be used together")
    with tempfile.TemporaryDirectory(prefix="storage25-test-", dir="/dev/shm") as temp:
        root = Path(temp)
        transport_test(root, args.capture, [str(args.qemu), str(args.curl)])
        filesystem_test(root, args.capture, str(args.qemu), args.ext4)
        cache_test(root, str(args.qemu), args.cache)
        p4_disposition_test(root)
        if args.delivery:
            for lba in lan.SECTORS:
                (root / f"original-{lba}").write_bytes((args.capture / f"partition-lba-{lba:08d}.bin").read_bytes())
            stage_test(root, args.delivery.resolve(), args.legacy_runtime.resolve())


if __name__ == "__main__":
    main()
