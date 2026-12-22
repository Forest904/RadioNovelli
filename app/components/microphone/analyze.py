"""Verify a WAV or a captured serial export. Statistics are NOT an audibility gate."""
import argparse
import array
import base64
import gzip
import hashlib
import io
import json
import math
from pathlib import Path
import re
import sys
import wave


def digest(data):
    return hashlib.sha256(data).hexdigest()


def levels(values):
    n = len(values)
    mean = sum(values) / n
    rms = math.sqrt(sum(x * x for x in values) / n)
    ac = math.sqrt(max(0, rms * rms - mean * mean))
    peak = max(abs(x) for x in values)
    return dict(samples=n, minimum=min(values), maximum=max(values), dc=mean,
                rms=rms, ac_rms=ac, peak=peak,
                peak_dbfs=20 * math.log10(max(peak, 1) / 32768),
                ac_dbfs=20 * math.log10(max(ac, 1e-12) / 32768),
                clipped=sum(abs(x) >= 32760 for x in values),
                positive=sum(x > 0 for x in values), negative=sum(x < 0 for x in values))


def analyze(data):
    with wave.open(io.BytesIO(data)) as w:
        assert w.getcomptype() == 'NONE' and w.getsampwidth() == 2 and w.getnchannels() == 2
        assert w.getframerate() == 48000 and 0 < w.getnframes() <= 480000
        frames = w.getnframes()
        raw = w.readframes(frames)
        assert len(raw) == frames * 4
    values = array.array('h', raw)
    if sys.byteorder != 'little':
        values.byteswap()
    channels = [values[0::2], values[1::2]]
    stats = [levels(c) for c in channels]
    cross = sum((l-stats[0]['dc'])*(r-stats[1]['dc']) for l, r in zip(*channels))
    denominator = frames * stats[0]['ac_rms'] * stats[1]['ac_rms']
    report = dict(sha256=digest(data), format='S16_LE', channels=2, rate=48000,
                  frames=frames, seconds=frames/48000, channel_stats=stats,
                  correlation=cross/denominator if denominator else None,
                  windows=[dict(start=i/48000, channels=[levels(c[i:i+24000]) for c in channels])
                           for i in range(0, frames, 24000)],
                  recognizable_voice='UNVERIFIED', physical_side='UNASSIGNED',
                  pc_listening='NOT_PERFORMED', radio_listening='NOT_PERFORMED')
    return report, channels


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('input', type=Path)
    p.add_argument('output', type=Path, help='New evidence directory; never overwrite')
    p.add_argument('--serial-name', help='Extract this exact WAV basename from captured rx.bin/readable.log')
    p.add_argument('--sha256', help='Required target hash when analyzing a transferred standalone WAV')
    a = p.parse_args()
    source = a.input.read_bytes()
    expected = a.sha256
    if a.serial_name:
        assert re.fullmatch(r'm\d{6}-s[0-3]-g[01]-f[01]\.wav', a.serial_name)
        text = source.decode('ascii', errors='replace').replace('\r', '')
        name = re.escape(a.serial_name)
        match = list(re.finditer(r'^MIC_EXPORT_BEGIN '+name+r' ([0-9a-f]{64}) (\d+)\n([A-Za-z0-9+/=\n]+)\nMIC_EXPORT_END '+name+r'$', text, re.M))
        assert len(match) == 1, 'Need exactly one complete export, without interleaved console output'
        m = match[0]
        expected = m[1]
        packed = base64.b64decode(''.join(m[3].split()), validate=True)
        with gzip.GzipFile(fileobj=io.BytesIO(packed)) as stream:
            data = stream.read(1920045)
            assert len(data) <= 1920044 and not stream.read(1), 'Export too large'
        assert len(data) == int(m[2])
    else:
        data = source
    assert expected and re.fullmatch('[0-9a-fA-F]{64}', expected), 'Supply the independently recorded target SHA-256'
    assert digest(data) == expected.lower(), 'Target/host hash mismatch'
    report, channels = analyze(data)
    report['input_evidence_sha256'] = digest(source)
    a.output.mkdir(parents=True, exist_ok=False)
    (a.output/'original.wav').write_bytes(data)
    # Derivatives are clearly named and never replace raw evidence. No normalization.
    for channel, values in enumerate(channels):
        dc = report['channel_stats'][channel]['dc']
        centered = array.array('h', (max(-32768, min(32767, int(x-dc))) for x in values))
        if sys.byteorder != 'little':
            centered.byteswap()
        with wave.open(str(a.output/f'listen-channel-{channel+1}-dc-removed.wav'), 'wb') as w:
            w.setparams((1, 2, 48000, 0, 'NONE', 'not compressed')); w.writeframes(centered.tobytes())
    report['listening_derivatives'] = 'Per-channel constant mean removed; gain=1; no speech recognition performed'
    (a.output/'analysis.json').write_text(json.dumps(report, indent=2)+'\n', encoding='utf-8')
    (a.output/'MANIFEST.sha256').write_text(''.join(f'{digest(f.read_bytes())}  {f.name}\n'
        for f in sorted(a.output.iterdir()) if f.is_file()), encoding='ascii')
    print(json.dumps({k:report[k] for k in ('sha256','seconds','channel_stats','correlation','recognizable_voice')}, indent=2))


if __name__ == '__main__':
    main()
