"""Offline final runtime, ARM ELF dependency audit and deterministic squashfs."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--chromium', type=Path, required=True, help='Completed pinned source tree')
parser.add_argument('--root', type=Path, required=True, help='Previously assembled runtime root')
parser.add_argument('--output', type=Path, required=True)
parser.add_argument('--wayland-kit', type=Path,
                    help='ARM shell, controls and KMS helper built with build-youtube-wayland-kit.sh')
args = parser.parse_args()
source = args.chromium.resolve()
source_patch = Path(__file__).with_name('chromium-service-worker-recovery.patch')
subprocess.run(['patch', '--force', '--dry-run', '--silent', '--reverse', '-p1',
                '-d', str(source)], input=source_patch.read_bytes(), check=True)
root = args.root.resolve()
wayland = args.wayland_kit is not None
chromium_target = 'chrome' if wayland else 'headless_shell'
build = source / ('out/radio4g-arm-wayland' if wayland else 'out/radio4g-arm')
destination = root / 'opt/chromium'
if args.output.exists():
    raise ValueError('Refusing to overwrite image')
expected_args = Path(__file__).with_name('args.gn').read_bytes()
if wayland:
    expected_args = expected_args.replace(b'ozone_platform_wayland = false', b'ozone_platform_wayland = true')
if (build / 'args.gn').read_bytes() != expected_args:
    raise ValueError('Chromium was configured with different GN arguments')
net_flags = (build / 'gen/net/net_buildflags.h').read_text()
if '#define BUILDFLAG_INTERNAL_CHROME_ROOT_STORE_ONLY() (1)' not in net_flags:
    raise ValueError('Expected built-in Chrome Root Store configuration')
resources = ('chrome_crashpad_handler', 'resources.pak', 'chrome_100_percent.pak',
             'chrome_200_percent.pak') if wayland else (
    'headless_command_resources.pak', 'headless_lib_data.pak', 'headless_lib_strings.pak')
required = (chromium_target, *resources, 'icudtl.dat', 'v8_context_snapshot.bin',
            'libEGL.so', 'libGLESv2.so', 'libvk_swiftshader.so', 'libvulkan.so.1',
            'vk_swiftshader_icd.json')
for name in required:
    target = destination / ('chrome' if name == 'headless_shell' else name)
    shutil.copyfile(build / name, target)
    os.chmod(target, 0o755 if name in ('headless_shell', 'chrome', 'chrome_crashpad_handler') else 0o644)
hyphenation = build / 'hyphen-data'
if not hyphenation.is_dir() or not any(hyphenation.rglob('*')):
    raise ValueError('Chromium hyphenation resources missing')
shutil.copytree(hyphenation, destination / 'hyphen-data', dirs_exist_ok=True)
wayland_tools = []
if wayland:
    locales = destination / 'locales'
    locales.mkdir(exist_ok=True)
    for locale in ('it.pak', 'en-US.pak'):
        shutil.copyfile(build / 'locales' / locale, locales / locale)
    for name in ('radio4g-youtube-shell.so', 'radio4g-youtube-controls', 'radio4g-youtube-kms'):
        output = root / 'opt/bridge' / name
        shutil.copyfile(args.wayland_kit / name, output)
        output.chmod(0o755)
        wayland_tools.append(output)
    shutil.copyfile(Path(__file__).with_name('radio4g-weston.ini'),
                    root / 'opt/bridge/radio4g-weston.ini')
    wayland_tools.extend((root / 'usr/bin/weston', destination / 'chrome_crashpad_handler'))
    platform_libs = root / 'usr/lib/arm-linux-gnueabihf'
    if not (platform_libs / 'libweston-13/drm-backend.so').is_file():
        raise ValueError('Weston DRM backend is missing')
    # This runtime uses DRM/Pixman and the Radio4G shell. Other Weston
    # modules would pull in unused display, streaming and input stacks.
    for path in (platform_libs / 'libweston-13').glob('*.so'):
        if path.name != 'drm-backend.so':
            path.unlink()
    for path in (platform_libs / 'weston').glob('*.so'):
        if path.name != 'libexec_weston.so':
            path.unlink()
for name in ('bridge.py', 'cdp.py', 'url.py', 'video_player.py'):
    shutil.copyfile(Path(__file__).with_name(name), root / 'opt/bridge' / name)
shutil.copyfile(Path(__file__).resolve().parents[2] / 'config/mpv-output.json',
                root / 'opt/bridge/mpv-output.json')
policy_dir = root / 'etc/chromium/policies/managed'
if 'const char kPolicyPath[] = "/etc/chromium/policies";' not in (
        source / 'components/policy/core/common/policy_paths.cc').read_text():
    raise ValueError('Chromium policy path differs from runtime image')
policy_dir.mkdir(parents=True, exist_ok=True)
shutil.copyfile(Path(__file__).with_name('policies.json'), policy_dir / 'radio4g.json')
licenses = root / 'usr/share/radio4g-browser/licenses'
licenses.mkdir(parents=True, exist_ok=True)
shutil.copyfile(source / 'LICENSE', licenses / 'Chromium-LICENSE')
if (build / 'LICENSE.headless_shell').exists():
    shutil.copyfile(build / 'LICENSE.headless_shell', licenses / 'Chromium-headless-shell-LICENSE')
credits = build / 'radio4g-credits.html'
subprocess.run(['python3', 'tools/licenses/licenses.py', 'credits', '--target-os', 'linux',
                '--gn-out-dir', str(build.relative_to(source)), '--gn-target',
                '//chrome:chrome' if wayland else '//headless:headless_shell',
                str(credits)], cwd=source, check=True)
shutil.copyfile(credits, licenses / 'Chromium-third-party.html')
for name in ('args.gn', 'kernel.fragment'):
    shutil.copyfile(Path(__file__).with_name(name), root / 'usr/share/radio4g-browser' / name)
trust = source / 'net/data/ssl/chrome_root_store'
trust_files = {str(p.relative_to(trust)): hashlib.sha256(p.read_bytes()).hexdigest()
               for p in sorted(trust.rglob('*')) if p.is_file() and p.suffix in ('.pem', '.textproto')}
if not trust_files:
    raise ValueError('Chrome Root Store source evidence missing')
(root / 'usr/share/radio4g-browser/root-store.json').write_text(json.dumps(trust_files, sort_keys=True, indent=2) + '\n')
for name, target in (('fd', '/proc/self/fd'), ('stdin', '/proc/self/fd/0'),
                     ('stdout', '/proc/self/fd/1'), ('stderr', '/proc/self/fd/2')):
    link = root / 'dev' / name
    if not link.is_symlink():
        link.symlink_to(target)
# Resolve absolute symlinks against the image, never the host filesystem.
def resolve(path):
    for _ in range(32):
        if not path.is_symlink():
            return path
        target = os.readlink(path)
        path = root / target.lstrip('/') if target.startswith('/') else path.parent / target
    raise ValueError('Symlink loop')

libraries = {}
for directory in (root / 'usr/lib/arm-linux-gnueabihf',
                  root / 'usr/lib/arm-linux-gnueabihf/gconv', root / 'usr/lib', destination):
    for path in directory.glob('*.so*'):
        libraries[path.name] = resolve(path)
if wayland:
    for path in (root / 'usr/lib/arm-linux-gnueabihf/weston').glob('*.so*'):
        libraries[path.name] = resolve(path)
queue = [destination / 'chrome', destination / 'libEGL.so', destination / 'libGLESv2.so',
         destination / 'libvulkan.so.1', root / 'usr/bin/python3.13']
queue.append(destination / 'libvk_swiftshader.so')
queue.extend(wayland_tools)
# Python imports extensions through dlopen rather than the executable's NEEDED.
queue.extend(sorted((root / 'usr/lib/python3.13/lib-dynload').glob('*.so')))
for path in sorted((root / 'usr/lib').rglob('*.so*')):
    if path.is_symlink() or not path.is_file():
        continue
    with path.open('rb') as library:
        if library.read(4) == b'\x7fELF':
            queue.append(path)
toolchain = (build / 'toolchain.ninja').read_text()
if '--target=arm-linux-gnueabihf' not in toolchain or '-mfloat-abi=hard' not in toolchain:
    raise ValueError('Chromium ARM hard-float compilation flags missing')
seen = {}
while queue:
    path = queue.pop()
    relative = str(path.relative_to(root))
    if relative in seen:
        continue
    data = path.read_bytes()
    if data[:5] != b'\x7fELF\x01' or data[18:20] != b'\x28\0':
        raise ValueError('Non-ARM ELF in dependency closure: ' + relative)
    # Clang/LLD Chromium outputs omit EF_ARM_ABI_FLOAT_HARD even with hard ABI.
    # Debian libraries retain that flag; require it for every non-Chromium ELF.
    if not relative.startswith('opt/chromium/') and not int.from_bytes(data[36:40], 'little') & 0x400:
        raise ValueError('Expected ARM hard-float ABI: ' + relative)
    dynamic = subprocess.check_output(['arm-linux-gnueabihf-readelf', '-d', str(path)], text=True)
    dependencies = re.findall(r'\(NEEDED\).*\[(.*?)\]', dynamic)
    seen[relative] = {'sha256': hashlib.sha256(data).hexdigest(), 'needed': dependencies}
    for library in dependencies:
        if library not in libraries:
            raise ValueError(f'Missing runtime dependency {library} needed by {relative}')
        queue.append(libraries[library])
version = subprocess.check_output(['qemu-arm', '-cpu', 'cortex-a9', '-L', str(root),
                                   '-E', 'LD_LIBRARY_PATH=' + str(root / 'usr/lib/arm-linux-gnueabihf'),
                                   str(destination / 'chrome'), '--version'],
                                  text=True, timeout=120).strip()
if '155.0.8059.84' not in version:
    raise ValueError('ARM executable version differs from pinned source')
report = {'chromium': '155.0.8059.84',
          'source_patches': {source_patch.name: hashlib.sha256(source_patch.read_bytes()).hexdigest()},
          'browser_variant': 'Chromium Wayland / Weston DRM' if wayland else 'Chromium headless_shell',
          'source_sha256': 'e2073b7171d9b8b05f4d024ad84f8ae65c568e7514b3cb7a5e80fb824d761104',
          'dependencies_verified': True, 'verification': 'static ELF32 ARM DT_NEEDED closure, not sandbox execution',
          'dependencies': seen, 'root_store_source_sha256': trust_files,
          'arm_version_smoke': version, 'arm_emulation_cpu': 'cortex-a9',
          'clang_revision': (source / 'third_party/llvm-build/Release+Asserts/cr_build_revision').read_text().strip(),
          'rust_revision': (source / 'third_party/rust-toolchain/VERSION').read_text().strip(),
          'gn_args_sha256': hashlib.sha256((build / 'args.gn').read_bytes()).hexdigest(),
          'debian_packages': json.loads((root / 'usr/share/radio4g-browser/packages.json').read_text()),
          'public_ca_assets': json.loads((root / 'usr/share/radio4g-browser/trust-assets.json').read_text()),
          'chrome_root_store_only': True,
          'managed_policy': json.loads((policy_dir / 'radio4g.json').read_text()),
          'policy_enforcement': 'headless_shell may not load Chrome managed policies; bridge denies downloads/permissions and has no TLS bypass',
          'sandbox': 'user namespaces and seccomp required; no setuid helper or bypass',
          'licenses': 'usr/share/radio4g-browser/licenses and Debian usr/share/doc/*/copyright',
          'live_validated': False}
(root / 'usr/share/radio4g-browser/runtime.json').write_text(json.dumps(report, sort_keys=True, indent=2) + '\n')
subprocess.run(['mksquashfs', str(root), str(args.output), '-noappend', '-all-root', '-comp', 'xz',
                '-b', '131072', '-no-xattrs', '-mkfs-time', '1792022400', '-all-time', '1792022400',
                '-processors', '2'], check=True)
report['runtime_sha256'] = hashlib.sha256(args.output.read_bytes()).hexdigest()
args.output.with_suffix('.json').write_text(json.dumps(report, sort_keys=True, indent=2) + '\n')
print('PASS: complete ARM runtime, dependency closure, licenses and squashfs image')
