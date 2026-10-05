#!/usr/bin/env python3
"""PC-only integration: actual reduced decoder, controlled HTTP/TLS/HLS and AAC."""
import functools
import http.server
from http.server import ThreadingHTTPServer
import json
import os
from pathlib import Path
import ssl
import socket
import struct
import subprocess
import sys
import tempfile
import threading
import time

decoder, worker, deps, evidence = map(Path, sys.argv[1:])
evidence.mkdir(parents=True, exist_ok=True)
def command(args):
    subprocess.run(args, check=True, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)

with tempfile.TemporaryDirectory() as tmp:
    root=Path(tmp)
    def encode(name, rate=44100, codec='aac', extra=()):
        command(['ffmpeg','-v','error','-f','lavfi','-i',f'sine=frequency=997:sample_rate={rate}',
                 '-t','5','-ac','2','-c:a',codec,*extra,str(root/name)])
    encode('lc.aac')
    encode('mono32.aac',32000,extra=('-ac','1'))
    encode('six-channel.aac',extra=('-ac','6'))
    encode('test.mp3',codec='libmp3lame')
    encode('media.m3u8',extra=('-f','hls','-hls_time','1','-hls_list_size','0'))
    encode('fmp4.m3u8',extra=('-f','hls','-hls_time','1','-hls_list_size','0','-hls_segment_type','fmp4'))
    (root/'v1.mp4').write_bytes((deps/'he-aac-v1.mp4').read_bytes())
    (root/'v2.aac').write_bytes((deps/'aacPlusDecoderCheckPackage_v2.1/bitstreams/File1.aac').read_bytes())
    (root/'wrong.mp3').write_bytes((root/'lc.aac').read_bytes())
    (root/'changing.aac').write_bytes((root/'lc.aac').read_bytes()+(root/'mono32.aac').read_bytes())
    (root/'low.m3u8').write_text((root/'media.m3u8').read_text())
    (root/'master.m3u8').write_text('#EXTM3U\n#EXT-X-STREAM-INF:BANDWIDTH=256000,CODECS="mp4a.40.2"\nmedia.m3u8\n#EXT-X-STREAM-INF:BANDWIDTH=128000,CODECS="mp4a.40.2"\nlow.m3u8\n')
    (root/'broken.m3u8').write_text('#EXTM3U\n#EXT-X-TARGETDURATION:2\n#EXTINF:2,\nmissing.ts\n#EXT-X-ENDLIST\n')
    text=(root/'media.m3u8').read_text()
    for segment in root.glob('media*.ts'): (root/(segment.stem+'.bin')).write_bytes(segment.read_bytes())
    (root/'opaque.m3u8').write_text(text.replace('.ts','.bin'))
    (root/'discontinuity.m3u8').write_text(text.replace('#EXTINF:', '#EXT-X-DISCONTINUITY\n#EXTINF:'))
    command(['openssl','req','-x509','-newkey','rsa:2048','-nodes','-keyout',str(root/'key.pem'),
             '-out',str(root/'ca.pem'),'-days','1','-subj','/CN=localhost','-addext','subjectAltName=DNS:localhost'])
    trust=root/'trust'
    trust.write_text(f'{int(time.time())} {int(time.monotonic())} {Path("/proc/sys/kernel/random/boot_id").read_text().strip()}\n')
    env=dict(os.environ,RADIO_WEB_TEST_CA=str(root/'ca.pem'),RADIO_WEB_TEST_TIME_FILE=str(trust))
    class Handler(http.server.SimpleHTTPRequestHandler):
        renewals=0
        def log_message(self,*args): pass
        def do_GET(self):
            if self.path=='/renew.m3u8':
                seq=min(Handler.renewals,3); Handler.renewals+=1
                body=f'#EXTM3U\n#EXT-X-TARGETDURATION:1\n#EXT-X-MEDIA-SEQUENCE:{seq}\n'
                for i in (seq,seq+1): body+=f'#EXTINF:1,\nmedia{i}.ts\n'
                if seq==3: body+='#EXT-X-ENDLIST\n'
                self.send_response(200); self.end_headers(); self.wfile.write(body.encode()); return
            if self.path=='/tls-redirect':
                self.send_response(302); self.send_header('Location',https+'/test.mp3'); self.end_headers(); return
            if self.path=='/http-redirect':
                self.send_response(302); self.send_header('Location',http+'/lc.aac'); self.end_headers(); return
            if self.path in ('/stall','/stall.m3u8','/stall.ts'):
                time.sleep(10); return
            try: super().do_GET()
            except (BrokenPipeError,ConnectionResetError): pass
    handler=functools.partial(Handler,directory=tmp)
    plain=http.server.ThreadingHTTPServer(('127.0.0.1',0),handler)
    secure=http.server.ThreadingHTTPServer(('127.0.0.1',0),handler)
    context=ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER); context.load_cert_chain(root/'ca.pem',root/'key.pem')
    secure.socket=context.wrap_socket(secure.socket,server_side=True)
    for server in (plain,secure): threading.Thread(target=server.serve_forever,daemon=True).start()
    http=f'http://127.0.0.1:{plain.server_port}'
    https=f'https://localhost:{secure.server_port}'
    (root/'segment-stall.m3u8').write_text('#EXTM3U\n#EXT-X-TARGETDURATION:5\n#EXTINF:5,\nstall.ts\n#EXT-X-ENDLIST\n')
    (root/'nested-tls.m3u8').write_text('#EXTM3U\n#EXT-X-TARGETDURATION:5\n#EXTINF:5,\n'+https.replace('localhost','127.0.0.1')+'/media0.ts\n#EXT-X-ENDLIST\n')
    command(['openssl','x509','-in',str(root/'ca.pem'),'-signkey',str(root/'key.pem'),'-days','-1','-out',str(root/'expired.pem')])
    expired=ThreadingHTTPServer(('127.0.0.1',0),handler)
    expired_context=ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    expired_context.load_cert_chain(root/'expired.pem',root/'key.pem')
    expired.socket=expired_context.wrap_socket(expired.socket,server_side=True)
    threading.Thread(target=expired.serve_forever,daemon=True).start()
    results=[]
    def run(name,url,expected=None,custom_env=None):
        p=subprocess.run([str(decoder),url],capture_output=True,env=custom_env or env,timeout=20)
        (evidence/(name+'.log')).write_bytes(p.stderr)
        data=p.stdout; pcm=bytearray(); errors=[]
        while data:
            assert len(data)>=16,(name,len(data))
            magic,kind,rate,n=struct.unpack('=4I',data[:16]); data=data[16:]
            assert magic==0x55313550 and n<=1152
            if kind==2:
                assert rate==48000 and len(data)>=4*n
                pcm.extend(data[:4*n]); data=data[4*n:]
            elif kind==3: errors.append(rate)
        samples=struct.unpack(f'<{len(pcm)//2}h',pcm)
        result=dict(name=name,frames=len(pcm)//4,errors=errors,
                    peak=max(map(abs,samples),default=0),saturated=sum(x in (-32768,32767) for x in samples))
        results.append(result); print(json.dumps(result),flush=True)
        if expected is None: assert len(pcm)>48000*4,(name,p.stderr)
        else: assert not pcm and expected in errors,(name,p.stderr,errors)
        return p
    for path in ('lc.aac','mono32.aac','v1.mp4','v2.aac','wrong.mp3','changing.aac','master.m3u8','opaque.m3u8','fmp4.m3u8','discontinuity.m3u8','renew.m3u8'):
        run(path,http+'/'+path)
    assert Handler.renewals>1,Handler.renewals
    assert 'stream=1' in (evidence/'master.m3u8.log').read_text()
    run('unsupported-channels',http+'/six-channel.aac',4)
    run('https',https+'/test.mp3')
    run('http-to-https',http+'/tls-redirect')
    run('https-to-http',https+'/http-redirect')
    run('wrong-host',https.replace('localhost','127.0.0.1')+'/test.mp3',2)
    run('unknown-ca',https+'/test.mp3',2,dict(env,RADIO_WEB_TEST_CA=str(deps/'cacert.pem')))
    run('expired-certificate',f'https://localhost:{expired.server_port}/test.mp3',2,dict(env,RADIO_WEB_TEST_CA=str(root/'expired.pem')))
    run('nested-wrong-host',http+'/nested-tls.m3u8',2)
    run('untrusted-time',https+'/test.mp3',3,dict(env,RADIO_WEB_TEST_TIME_FILE=str(root/'absent')))
    original=trust.read_text()
    for value in ('invalid',f'{int(time.time())-100} {int(time.monotonic())} {Path("/proc/sys/kernel/random/boot_id").read_text().strip()}',
                  f'{int(time.time())} {int(time.monotonic())} other-boot'):
        trust.write_text(value)
        run('invalid-clock-'+str(len(value)),https+'/test.mp3',3)
    trust.write_text(original)
    run('unreachable',http+'/missing',1)
    run('failed-segment',http+'/broken.m3u8',1)
    for url in (http+'/stall',https+'/stall',http+'/stall.m3u8',http+'/segment-stall.m3u8'):
        p=subprocess.run([str(worker),url,'stop-connect'],capture_output=True,env=env,timeout=5)
        assert p.returncode==0,p.stderr
    # Stall the resolver only in this PC test process and its decoder child.
    (root/'dns.c').write_text('#define _GNU_SOURCE\n#include <netdb.h>\n#include <unistd.h>\nint getaddrinfo(const char*a,const char*b,const struct addrinfo*c,struct addrinfo**d){(void)a;(void)b;(void)c;(void)d;sleep(30);return EAI_AGAIN;}\n')
    command(['gcc','-shared','-fPIC',str(root/'dns.c'),'-o',str(root/'dns.so')])
    p=subprocess.run([str(worker),'http://dns-stall.invalid/','stop-connect'],capture_output=True,
                     env=dict(env,LD_PRELOAD=str(root/'dns.so')),timeout=5)
    assert p.returncode==0,p.stderr
    stall=socket.socket(); stall.bind(('127.0.0.1',0)); stall.listen()
    held=[]
    threading.Thread(target=lambda: held.append(stall.accept()[0]),daemon=True).start()
    p=subprocess.run([str(worker),f'https://localhost:{stall.getsockname()[1]}/','stop-connect'],capture_output=True,env=env,timeout=5)
    assert p.returncode==0,p.stderr
    for connection in held: connection.close()
    stall.close()
    (evidence/'results.json').write_text(json.dumps(results,indent=2)+'\n')
    plain.shutdown(); secure.shutdown(); expired.shutdown()
