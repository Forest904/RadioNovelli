"""Read-only r7 audit. Output is evidence, not hardware qualification."""
import argparse
import hashlib
import importlib.util
import json
import re
import uuid
from pathlib import Path

SOURCE = Path(__file__).resolve().parent.parent
REPO = SOURCE.parent.parent


def sha(data):
    return hashlib.sha256(data).hexdigest()


def config(path):
    result = {}
    for line in path.read_text().splitlines():
        match = re.fullmatch(r'(CONFIG_\w+)=(.*)', line)
        disabled = re.fullmatch(r'# (CONFIG_\w+) is not set', line)
        if match:
            result[match[1]] = match[2]
        elif disabled:
            result[disabled[1]] = 'n'
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--baseline', type=Path, default=REPO / 'firmware/ui-prototype/v1-wifi-r7')
    parser.add_argument('--kernel-config', type=Path)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    verified = {}
    for manifest in ('SHA256SUMS', 'TRANSFER-SHA256SUMS'):
        for line in (args.baseline / manifest).read_text().splitlines():
            expected, name = line.split('  ', 1)
            path = (args.baseline / name).resolve()
            if not path.is_relative_to(args.baseline.resolve()):
                raise ValueError('Manifest path outside baseline')
            actual = sha(path.read_bytes())
            if actual != expected:
                raise ValueError('Baseline hash mismatch: ' + name)
            verified[name] = actual
    spec = importlib.util.spec_from_file_location('cpio', SOURCE / 'package-persistent.py')
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    entries = module.entries(args.baseline / 'system/initramfs.cpio.gz')
    target = json.loads((args.baseline / 'target.json').read_text())
    programs = {}
    for name in ('radio4g-ui', 'radio4g-camera', 'radio4g-microphone'):
        data = entries['usr/bin/' + name][1]
        if data[:5] != b'\x7fELF\x01' or data[18:20] != b'\x28\0':
            raise ValueError('Expected ELF32 ARM: ' + name)
        if target['cid'].encode() not in data or uuid.UUID(target['p4_uuid']).bytes not in data:
            raise ValueError('Identity mismatch: ' + name)
        if uuid.UUID('2050957e-f703-4505-9f4c-41047bf8f2c6').bytes in data:
            raise ValueError('Old identity remains: ' + name)
        programs[name] = sha(data)
    changes = {}
    if args.kernel_config:
        before = config(args.baseline / 'system/kernel.config')
        after = config(args.kernel_config)
        allowed = set('CGROUPS USER_NS PID_NS NET_NS UTS_NS SYSVIPC IPC_NS SECCOMP SECCOMP_FILTER '
                      'CGROUP_FREEZER CGROUP_PIDS MEMCG MEMCG_NMI_SAFETY_REQUIRES_ATOMIC '
                      'PAGE_COUNTER SCHED_MM_CID SLAB_OBJ_EXT SYSVIPC_SYSCTL '
                      'BLK_DEV_LOOP SQUASHFS SQUASHFS_XZ SQUASHFS_FILE_CACHE '
                      'SQUASHFS_DECOMP_SINGLE SQUASHFS_COMPILE_DECOMP_SINGLE MISC_FILESYSTEMS '
                      'XZ_DEC XZ_DEC_ARM XZ_DEC_ARM64 XZ_DEC_ARMTHUMB XZ_DEC_BCJ '
                      'XZ_DEC_POWERPC XZ_DEC_RISCV XZ_DEC_SPARC XZ_DEC_X86'.split())
        allowed_values = {'CONFIG_BLK_DEV_LOOP_MIN_COUNT': '8', 'CONFIG_SQUASHFS_FRAGMENT_CACHE_SIZE': '3'}
        for key in sorted(before.keys() | after.keys()):
            old, new = before.get(key, 'n'), after.get(key, 'n')
            if old != new:
                if not ((key.removeprefix('CONFIG_') in allowed and new == 'y') or allowed_values.get(key) == new):
                    raise ValueError('Unreviewed kernel config change: ' + key)
                changes[key] = [old, new]
        if after.get('CONFIG_COMPAT_32BIT_TIME') != 'y':
            raise ValueError('Time32 baseline changed')
    report = {'baseline': 'r7 / p4-f18f3d3cd80c5b95', 'live_validated': False,
              'target': target, 'verified_files': verified, 'identity_programs': programs,
              'kernel_config_changes': changes,
              'initramfs_entries': {k: {'mode': v[0], 'sha256': sha(v[1])} for k, v in sorted(entries.items())},
              'runtime_candidates': [k for k in sorted(entries) if any(s in k.lower() for s in
                                     ('libc.so', 'ld-musl', 'libegl', 'libgles', 'libgbm', 'weston', 'xorg', 'cert'))]}
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(report, indent=2) + '\n')
    print(f'PASS: {len(verified)} file hashes, three ARM identities, {len(changes)} reviewed kernel options')


if __name__ == '__main__':
    main()
