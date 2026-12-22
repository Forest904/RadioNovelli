#!/usr/bin/env python3
"""Offline decoded-reply replay. No device, network, or target storage access.

Serial logs contain decoded frames, not UART wire captures: re-encoding them
tests the current parser/transaction contract, not electrical timing or RF.
"""
import argparse
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import re
import subprocess
import struct
import sys
import tarfile

ROOT = Path(__file__).resolve().parents[3]
APP = ROOT / 'app'
SESSIONS = ('2026-10-07T-dab-r5-live', '2026-10-07T-dab-r5-live-reconnect',
            '2026-10-09T-dab-r8-r9-live', '2026-10-09T-dab-r9-ui-repeat',
            'r07-pending-live-20261104-01-console',
            'r07-pending-live-20261104-01-fast',
            'r07-pending-live-20261104-01-candidate')


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def manifest(directory):
    path = next(p for p in (directory/'SHA256SUMS', directory/'MANIFEST.sha256') if p.exists())
    checked = {}
    for line in path.read_text().splitlines():
        if not line.strip() or line.startswith('#'):
            continue
        expected, name = line.split(maxsplit=1)
        item = (directory/name.lstrip('*')).resolve()
        assert directory.resolve() in item.parents, name
        assert sha(item) == expected.lower(), str(item)
        checked[name] = expected
    return checked


def gpio_table(data):
    """Inspect the five-word control records in these static ARM ELF32 files."""
    assert data[:6] == b'\x7fELF\x01\x01'
    phoff = struct.unpack_from('<I', data, 28)[0]
    entsize, count = struct.unpack_from('<HH', data, 42)
    loads = []
    for i in range(count):
        kind, offset, address, _, size, _, _, _ = struct.unpack_from('<8I', data, phoff+i*entsize)
        if kind == 1:
            loads.append((offset, address, size))
    def string(address):
        for offset, start, size in loads:
            if start <= address < start+size:
                pos = offset+address-start
                end = data.find(b'\0', pos, min(pos+80, offset+size))
                if end != -1:
                    return data[pos:end].decode('ascii', errors='replace')
        return None
    result = {}
    for name in ('dab_enable', 'dab_power', 'dab_reset_n'):
        positions = [m.start() for m in re.finditer(re.escape(name.encode()+b'\0'), data)]
        records = set()
        for pos in positions:
            for offset, address, size in loads:
                if not offset <= pos < offset+size:
                    continue
                pointer = struct.pack('<I', address+pos-offset)
                for match in re.finditer(re.escape(pointer), data):
                    at = match.start()
                    if at % 4 or at+20 > len(data):
                        continue
                    _, chip, pin, initial, fd = struct.unpack_from('<5I', data, at)
                    label = string(chip)
                    if label and label.endswith('.gpio') and pin < 32 and initial <= 1 and fd == 0xffffffff:
                        records.add((label, pin, initial))
        assert len(records) == 1, (name, records)
        result[name] = list(records.pop())
    return result


HARNESS = r'''
#include "src/services/protocols/t4b_transaction.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(int argc,char **argv) {
    assert(argc==2); FILE *f=fopen(argv[1],"r"); assert(f);
    unsigned type,msg,serial,len,rt,rm,n=0,totals57=0; char hex[1025];
    while(fscanf(f,"%u %u %u %u %u %u %1024s",&type,&msg,&serial,&len,&rt,&rm,hex)==7) {
        assert(len<=512); t4b_frame_t reply={.type=type,.message=msg,.serial=serial,.length=len};
        for(unsigned i=0;i<len;i++) { unsigned v; assert(sscanf(hex+2*i,"%2x",&v)==1); reply.payload[i]=v; }
        size_t minimum=len,maximum=len;
        if(rt==1 && rm==0x10) { minimum=1; maximum=3; }
        if(rt==1 && rm==0x13) { minimum=maximum=4; }
        if(rt==0 && rm==1) minimum=maximum=0;
        if(rt==0 && rm==2) minimum=maximum=4;
        t4b_transaction_t t={.next_serial=serial}; uint8_t wire[519],request[519];
        t4b_frame_t q={.type=type,.message=msg};
        assert(t4b_begin(&t,&q,rt,rm,minimum,maximum,0,4000,request,sizeof(request)));
        /* Negative control: a valid reply for another transaction is ignored. */
        reply.serial=(uint8_t)(serial+1);
        size_t size=t4b_encode(wire,sizeof(wire),&reply); assert(size);
        t4b_receive(&t,wire,size,10); assert(t.status==T4B_WAITING);
        reply.serial=serial; size=t4b_encode(wire,sizeof(wire),&reply);
        for(size_t i=0;i<size;i++) t4b_receive(&t,wire+i,1,20);
        assert(t.status==T4B_DONE || (type==0 && msg==2 && len==1 && t.status==T4B_NAK));
        assert(t.reply.length==len && !memcmp(t.reply.payload,reply.payload,len));
        if(type==1 && msg==0x13) {
            unsigned total=0; for(unsigned i=0;i<4;i++) total=(total<<8)|t.reply.payload[i];
            if(total==57) totals57++;
        }
        n++;
    }
    assert(feof(f)); fclose(f); assert(n && totals57);
    printf("PASS decoded replies=%u total57=%u wrong-serial controls=%u\n",n,totals57,n);
}
'''


def historical_bytes(path):
    # The migration changed only include paths in these pinned sources.
    return re.sub(rb'(?m)^#include "src/([a-z]+)/[a-z]+/', rb'#include "\1/', path.read_bytes())

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    base = Path(os.environ['RADIONOVELLI_BUILD_ROOT']).resolve()
    out = args.output.resolve()
    assert base in out.parents and ROOT not in out.parents
    out.mkdir(parents=True, exist_ok=False)
    report = {'status':'OPEN', 'live':'NOT EXECUTED', 'captures':{}, 'steps':{}}
    replies = []
    frame = re.compile(r'(TX|RX) type=(\d+) msg=(\d+) serial=(\d+) len=(\d+)(?: data=([0-9a-f]*))?')
    for name in SESSIONS:
        directory = ROOT/'firmware/evidence/serial'/name
        files = manifest(directory)
        log = (directory/'readable.log').read_bytes().decode('utf-8', errors='replace')
        pending = {}
        count = unmatched = 0
        for direction, typ, msg, serial, length, data in frame.findall(log):
            if direction == 'TX':
                rt, rm = int(typ), int(msg)
                if (rt == 0 and rm in (0, 1)) or (rt == 1 and rm in (0, 2, 4, 0x20, 0x22)):
                    rt, rm = 0, 1
                pending[serial] = rt, rm
                continue
            if serial not in pending:
                unmatched += 1
                continue
            rt, rm = pending.pop(serial)
            assert len(data) == 2*int(length), (name, data)
            replies.append(f'{typ} {msg} {serial} {length} {rt} {rm} {data or "-"}\n')
            count += 1
        markers = sorted(set(re.findall(r'(?:RESULT fresh_dab_total=\d+[^\r\n]*|SCAN status=\d+[^\r\n]*|DAB_RF_STATE[^\r\n]*|DAB_RF_COMPLETE[^\r\n]*|DAB_DB_TOTAL[^\r\n]*)', log)))
        report['captures'][name] = {'manifest':files, 'paired_decoded_replies':count,
            'unpaired_replies_not_replayed':unmatched, 'markers':markers}
    (out/'replies.txt').write_text(''.join(replies))
    old = ROOT/'firmware/ram-test-6.18/artifacts-dab-r9-final'
    report['r9_artifact_manifest'] = manifest(old)
    report['earlier_artifacts'] = {}
    for label in ('r5', 'r8'):
        directory = ROOT/('firmware/ram-test-6.18/artifacts-dab-'+label)
        verified = manifest(directory)
        provenance = json.loads((directory/'verification.json').read_text())
        report['earlier_artifacts'][label] = {'manifest':verified,
            'diagnostic_sha256':sha(directory/'overlay/usr/bin/dab-diagnostic'),
            'source_sha256':provenance['source_sha256']}
        for name in ('src/platform/tuner/t4b_uart.c', 'src/services/protocols/t4b_transaction.c', 'src/services/protocols/t4b_frame.c'):
            historical='tools/prototype-ui/'+name.split('/')[1]+'/'+Path(name).name
            previous=subprocess.check_output(['git','show','bf2bf31:'+historical],cwd=ROOT)
            assert hashlib.sha256(previous).hexdigest()==provenance['source_sha256'][historical]
            assert previous==historical_bytes(APP/name)
    original = json.loads((old/'verification.json').read_text())['source_sha256']
    report['source_comparison'] = {}
    for name, expected in original.items():
        path = ROOT/name
        if name.startswith('tools/prototype-ui/'):
            path, = (APP/'src').rglob(Path(name).name)
        raw = sha(path)
        normalized = hashlib.sha256(path.read_bytes().replace(b'\r\n', b'\n')).hexdigest()
        report['source_comparison'][name] = {'r9':expected, 'current':raw,
            'lf_current':normalized, 'same_as_r9':expected in (raw, normalized)}
    # Use the exact compile/strip recipe in the canonical historical builder.
    diagnostic_sources = [ROOT/'tools/ram-test-6.18/dab/dab-diagnostic.c',
        APP/'src/platform/tuner/t4b_uart.c', APP/'src/services/protocols/t4b_transaction.c', APP/'src/services/protocols/t4b_frame.c']
    binaries = []
    for variant in ('a', 'b'):
        binary = out/('dab-diagnostic-'+variant)
        subprocess.run(['arm-linux-gnueabihf-gcc', '-std=c11', '-O2', '-Wall', '-Wextra',
            '-Werror', '-static', '-I', str(APP), *map(str, diagnostic_sources), '-o', str(binary)], check=True)
        subprocess.run(['arm-linux-gnueabihf-strip', str(binary)], check=True)
        binaries.append(sha(binary))
    historical = sha(old/'overlay/usr/bin/dab-diagnostic')
    report['diagnostic_binary'] = {'historical':historical, 'rebuilt':binaries,
        'reproducible':binaries[0] == binaries[1], 'identical_to_r9':binaries[0] == historical}
    assert binaries[0] == binaries[1]
    candidate = ROOT/'firmware/ui-prototype/r07-pending-20261104-01-delivery/bundle'
    report['candidate_manifest'] = manifest(candidate)
    report['candidate_sources'] = {}
    with tarfile.open(candidate/'sources.tar.gz') as archive:
        for suffix in ('src/platform/tuner/fm_scan.c', 'src/platform/tuner/t4b_uart.c',
                       'src/services/protocols/t4b_transaction.c', 'src/services/protocols/t4b_frame.c',
                       'src/platform/linux/board_port.c', 'src/platform/tuner/fm_catalog_runner.c'):
            name = 'tools/prototype-ui/'+suffix.split('/')[1]+'/'+Path(suffix).name
            entries = [p for p in archive.getnames() if p.endswith(name)]
            assert len(entries) == 1, name
            data = archive.extractfile(entries[0]).read()
            assert data.replace(b'\r\n', b'\n') == historical_bytes(APP/suffix).replace(b'\r\n', b'\n'), name
            report['candidate_sources'][name] = hashlib.sha256(data).hexdigest()
    report['system_comparison'] = {}
    spec = importlib.util.spec_from_file_location('persistent_package', APP/'packaging/package-persistent.py')
    package = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(package)
    for label, directory in (('r9', old/'system'), ('candidate', candidate/'system')):
        dts = subprocess.run(['dtc', '-I', 'dtb', '-O', 'dts', str(directory/'board.dtb')],
            capture_output=True, text=True, check=True).stdout
        uart = re.search(r'serial@21f4000\s*\{([^}]+)', dts).group(1)
        assert 'dmas' not in uart and 'dma-names' not in uart and '"okay"' in uart
        assert 'CONFIG_COMPAT_32BIT_TIME=y' in (directory/'kernel.config').read_text()
        pins = {name:re.search(r'fsl,pins = <([^>]+)>', re.search(name+r'\s*\{([^}]+)', dts).group(1)).group(1)
                for name in ('uart5grp', 'testcontrolsgrp')}
        boardctl = package.entries(directory/'initramfs.cpio.gz')['usr/bin/boardctl'][1]
        report['system_comparison'][label] = {'uart5':uart, 'pio':True, 'compat_time32':True,
            'resolved_pin_groups':pins, 'boardctl_sha256':hashlib.sha256(boardctl).hexdigest(),
            'boardctl_tuner_controls':gpio_table(boardctl),
            'hashes':{name:sha(directory/name) for name in ('zImage', 'board.dtb', 'initramfs.cpio.gz', 'kernel.config')}}
    for field in ('resolved_pin_groups', 'boardctl_tuner_controls'):
        assert report['system_comparison']['r9'][field] == report['system_comparison']['candidate'][field], field
    (out/'replay.c').write_text(HARNESS)
    sources = [str(out/'replay.c'), str(APP/'src/services/protocols/t4b_frame.c'), str(APP/'src/services/protocols/t4b_transaction.c')]
    for label, compiler, flags, runner in (
        ('host', 'gcc', [], []),
        ('sanitizer', 'gcc', ['-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-no-pie'], []),
        ('arm', 'arm-linux-gnueabihf-gcc', ['-static'], ['qemu-arm'])):
        binary = out/label
        subprocess.run([compiler, '-std=c11', '-Wall', '-Wextra', '-Werror', '-I'+str(APP), *flags, *sources, '-o', str(binary)], check=True)
        result = subprocess.run([*runner, str(binary), str(out/'replies.txt')], capture_output=True, text=True)
        (out/(label+'.log')).write_text(result.stdout+result.stderr)
        report['steps'][label] = {'exit':result.returncode, 'output':result.stdout, 'binary_sha256':sha(binary)}
        assert result.returncode == 0, result.stderr
    test_binary = out/'diagnostic-pty'
    subprocess.run(['gcc', '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-DDAB_TEST',
        '-I', str(APP), *map(str, diagnostic_sources), '-o', str(test_binary)], check=True)
    for label, arguments in (
        ('diagnostic-pty', ['test-diagnostic.py', str(test_binary)]),
        ('harness', ['test-harness.py']), ('fifo', ['test-fifo.py'])):
        command = [sys.executable, str(ROOT/'tools/ram-test-6.18/dab'/arguments[0]), *arguments[1:]]
        result = subprocess.run(command, capture_output=True, text=True, timeout=120)
        (out/(label+'.log')).write_text(result.stdout+result.stderr)
        report['steps'][label] = {'exit':result.returncode, 'command':command, 'output':result.stdout}
        assert result.returncode == 0, result.stderr
    report['status'] = 'PASS'
    report['limits'] = ['Decoded replies re-encoded, not raw UART bytes or original timing.',
        'No November raw RX payload is inferred from status/length logs.',
        'No discovery, identity enumeration, RF, codec or audible audio qualification.',
        'No product fix demonstrated by this replay; no FAIL-before/PASS-after claim.']
    report['replay_source_sha256'] = sha(Path(__file__))
    (out/'report.json').write_text(json.dumps(report, indent=2)+'\n')
    print(json.dumps({'status':report['status'], 'replies':len(replies), 'report':str(out/'report.json')}))


if __name__ == '__main__':
    main()
