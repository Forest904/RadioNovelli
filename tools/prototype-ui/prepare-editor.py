#!/usr/bin/env python3
"""Prepare WSL IntelliSense from isolated CMake configurations; never deploy."""
import argparse
import fcntl
import hashlib
import json
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import sys
import tarfile


def run(args, **kwargs):
    print('+', shlex.join(map(str, args)), flush=True)
    return subprocess.run(list(map(str, args)), check=True, **kwargs)


def write_json(path, value):
    temporary = path.with_suffix('.tmp')
    temporary.write_text(json.dumps(value, indent=2) + '\n')
    temporary.replace(path)


def index(entries):
    result = {}
    for entry in entries:
        source = Path(entry['file'])
        if not source.is_absolute():
            source = Path(entry['directory']) / source
        # First target wins: normal libraries precede test variants in CMake.
        result.setdefault(str(source.resolve()), entry)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check', action='store_true', help='Syntax-check every project source in both profiles')
    args = parser.parse_args()
    repo = Path(__file__).resolve().parents[2]
    work = Path(os.environ.get('RADIONOVELLI_BUILD_ROOT', str(Path.home() / 'radionovelli-6.18')))
    output = repo / 'firmware/ui-prototype/editor'
    output.mkdir(parents=True, exist_ok=True)
    key = hashlib.sha256(str(repo).encode()).hexdigest()[:12]
    tinyalsa = Path(os.environ.get('TINYALSA_ROOT', str(work / 'tinyalsa')))
    for command in ('cmake', 'ninja', 'gcc', 'arm-linux-gnueabihf-gcc'):
        if not shutil.which(command):
            raise SystemExit(f'Missing WSL tool: {command}')
    lock = (output / 'prepare.lock').open('w')
    try:
        fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    except BlockingIOError:
        raise SystemExit('Editor preparation is already running')
    databases = {}
    for arch in ('host', 'arm'):
        build = work / f'firmware/ui-prototype/build-editor-{key}-{arch}'
        options = [
            f'-DRADIO_UI_LINUX={"ON" if arch == "arm" else "OFF"}',
            f'-DBUILD_TESTING={"OFF" if arch == "arm" else "ON"}',
            f'-DRADIO_MEDIA_ROOT={work}/firmware/ui-prototype/media-{arch}/install',
            f'-DRADIO_DBUS_ROOT={work}/firmware/ui-prototype',
        ]
        if arch == 'arm':
            options += [f'-DCMAKE_TOOLCHAIN_FILE={repo}/tools/prototype-ui/cmake/arm-linux.cmake',
                        f'-DRADIO_TINYALSA_ROOT={tinyalsa}']
        run(['cmake', '-S', repo / 'tools/prototype-ui', '-B', build, '-G', 'Ninja',
             '-DCMAKE_BUILD_TYPE=Debug', '-DCMAKE_EXPORT_COMPILE_COMMANDS=ON',
             f'-DRADIO_DEPS_DIR={repo}/firmware/ui-prototype/deps', *options])
        # Generate the sources and headers used by the syntax checks.
        run(['cmake', '--build', build, '--target', 'web_catalog_data.c'])
        run([sys.executable, repo / 'tools/prototype-ui/compile-catalog-fold.py',
             build / 'catalog-fold.inc'])
        if arch == 'arm':
            run([sys.executable, repo / 'tools/prototype-ui/cmake/embed-local-video.py',
                 build / 'local_video_assets.h'])
        if arch == 'host':
            run(['cmake', '--build', build, '--target', 'SDL2-static', '--parallel', '8'])
        databases[arch] = index(json.loads((build / 'compile_commands.json').read_text()))
    sources = sorted(path.resolve() for path in (repo / 'tools').rglob('*')
                     if path.suffix in ('.c', '.cc', '.cpp', '.cxx'))
    known = databases['host'].keys() | databases['arm'].keys()
    supplemental = {}
    legacy = repo / 'tools/prototype-ui/services/web_decode.c'
    browser = repo / 'tools/prototype-ui/browser'
    standalone_browser = {
        browser / 'probe_video_timing.c': [
            shutil.which('arm-linux-gnueabihf-gcc'), '-std=gnu11', '-fPIC',
        ],
        browser / 'test_audio_adapter.c': [
            shutil.which('gcc'), '-std=c11', '-D_POSIX_C_SOURCE=200809L',
            '-I' + str(browser.parent), '-DBROWSER_PCM_DIRECTORY="/tmp/radio4g-editor-pcm"',
        ],
    }
    curl_headers = output / 'legacy-curl'
    with tarfile.open(repo / 'firmware/ui-prototype/deps/curl-8.18.0.tar.xz') as archive:
        for member in archive.getmembers():
            parts = Path(member.name).parts
            if member.isfile() and parts[:3] == ('curl-8.18.0', 'include', 'curl') and len(parts) == 4:
                target = curl_headers / 'curl' / parts[3]
                target.parent.mkdir(parents=True, exist_ok=True)
                target.write_bytes(archive.extractfile(member).read())
    for source in sources:
        if str(source) in known:
            continue
        if source in standalone_browser:
            supplemental[str(source)] = {
                'directory': str(repo), 'file': str(source),
                'arguments': [*standalone_browser[source], '-c', str(source)],
            }
            continue
        # Standalone RAM helpers have shell builders, not CMake targets.
        # Keep this explicit instead of inventing flags for unknown future files.
        if not source.is_relative_to(repo / 'tools/ram-test-6.18') and source not in (
                legacy, repo / 'tools/prototype-ui/persistent/boot-exchange.c'):
            raise SystemExit(f'Source has no build configuration: {source}')
        supplemental[str(source)] = {
            'directory': str(repo), 'file': str(source),
            'arguments': [shutil.which('arm-linux-gnueabihf-gcc'), '-std=gnu11',
                          '-I' + str(repo / 'tools/prototype-ui'),
                          '-I' + str(tinyalsa / 'include'), '-c', str(source)],
        }
        if source == legacy:
            supplemental[str(source)]['arguments'] = [shutil.which('gcc'), '-std=gnu11',
                '-I' + str(repo / 'tools/prototype-ui'), '-I' + str(curl_headers),
                '-I' + str(repo / 'firmware/ui-prototype/deps'), '-c', str(source)]
    report = {'supplemental_ram_helpers': list(supplemental), 'profiles': {}}
    for arch, other in (('host', 'arm'), ('arm', 'host')):
        # Unique hardware files retain ARM commands; unique simulator/tests retain host commands.
        merged = {**supplemental, **databases[other], **databases[arch]}
        merged = {str(source): merged[str(source)] for source in sources}
        if args.check:
            for source in sources:
                entry = merged[str(source)]
                command = entry.get('arguments') or shlex.split(entry['command'])
                filtered = []
                skip = False
                for argument in command:
                    if skip:
                        skip = False
                    elif argument in ('-o', '-MF', '-MT', '-MQ'):
                        skip = True
                    elif argument not in ('-c', '-MD', '-MMD'):
                        filtered.append(argument)
                result = subprocess.run([*filtered, '-fsyntax-only'], cwd=entry['directory'],
                                        text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
                if result.returncode:
                    raise SystemExit(f'{arch}: {source}\n{result.stdout}')
            print(f'{arch}: syntax OK for {len(sources)} project sources', flush=True)
        write_json(output / f'compile_commands-{arch}.json', list(merged.values()))
        report['profiles'][arch] = {'project_sources': len(sources), 'entries': len(merged),
                                    'syntax_checked': args.check}
    write_json(output / 'coverage.json', report)
    print(f'IntelliSense ready: {output}', flush=True)


if __name__ == '__main__':
    main()
