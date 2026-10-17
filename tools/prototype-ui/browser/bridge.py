#!/usr/bin/env python3
"""Chromium worker for LVGL. Binary stdout; bounded JSON commands on stdin.

Packet: one type byte, four little-endian length bytes, then payload.
S=status UTF-8, F=PNG, U=current URL. No page data is written to logs.
This worker has no access to framebuffer, touch, audio or application storage.
"""
import argparse
import base64
import json
import os
from pathlib import Path
import queue
import select
import shutil
import struct
import sys
import tempfile
import threading
import time
from cdp import Chromium, ProtocolError
from url import navigation

MAX_FRAME = 4 * 1024 * 1024
WELCOME = '''<!doctype html><html lang="it"><meta charset="utf-8">
<title>Browser Radio4G</title><style>
body{margin:48px;font:24px sans-serif;background:#f7faf8;color:#25322b}
h1{font-size:36px}p{max-width:850px;line-height:1.5}
</style><h1>Internet sulla radio</h1>
<p>Scrivi un indirizzo o una ricerca nella barra in alto e premi Vai.</p>
<p>Per scrivere in una pagina, tocca il campo e poi Tastiera.
Usa Su e Giu per scorrere.</p>
<p>Back chiude il browser e torna alle Impostazioni.
I dati di navigazione vengono cancellati alla chiusura.</p></html>'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--executable', required=True)
    parser.add_argument('--runtime', required=True, type=Path)
    args = parser.parse_args()
    commands = queue.Queue(maxsize=32)
    stop = threading.Event()
    graceful_stop = threading.Event()
    os.set_blocking(1, False)

    def send(kind, data):
        if isinstance(data, str):
            data = data.encode('utf-8')
        if len(data) > MAX_FRAME:
            raise ProtocolError('Frame exceeds limit')
        packet = memoryview(kind + struct.pack('<I', len(data)) + data)
        deadline = time.monotonic() + 3
        while packet:
            if stop.is_set() or time.monotonic() >= deadline:
                raise ProtocolError('UI unavailable')
            if select.select([], [1], [], .1)[1]:
                try:
                    packet = packet[os.write(1, packet):]
                except BlockingIOError:
                    pass

    def read_commands():
        pending = bytearray()
        try:
            while not stop.is_set():
                if not select.select([0], [], [], .1)[0]:
                    continue
                chunk = os.read(0, 4096)
                if not chunk:
                    graceful_stop.set()
                    break
                pending.extend(chunk)
                while b'\n' in pending:
                    end = pending.index(b'\n')
                    if end > 16383:
                        return
                    command = json.loads(pending[:end])
                    del pending[:end + 1]
                    if not isinstance(command, dict):
                        return
                    if command.get('command') == 'close':
                        graceful_stop.set()
                        return
                    commands.put_nowait(command)
                if len(pending) > 16384:
                    break
        except (ValueError, OSError, queue.Full):
            pass
        finally:
            stop.set()

    args.runtime.mkdir(mode=0o700, parents=True, exist_ok=True)
    session_dir = Path(tempfile.mkdtemp(prefix='session-', dir=args.runtime))
    command_reader = threading.Thread(target=read_commands)
    command_reader.start()
    browser = None
    try:
        send(b'S', 'Avvio browser...')
        browser = Chromium(args.executable, session_dir)
        target = browser.call('Target.createTarget', {'url': 'about:blank'})['targetId']
        session = browser.call('Target.attachToTarget', {'targetId': target, 'flatten': True})['sessionId']

        def call(method, params=None):
            return browser.call(method, params, session=session, timeout=5)

        browser.call('Browser.setDownloadBehavior', {'behavior': 'deny'})
        for permission in ('geolocation', 'notifications', 'microphone', 'camera',
                           'clipboard-read', 'clipboard-write', 'midi'):
            browser.call('Browser.setPermission', {'permission': {'name': permission}, 'setting': 'denied'})
        browser.call('Target.setDiscoverTargets', {'discover': True})
        call('Page.enable')
        call('Inspector.enable')
        main_frame = call('Page.getFrameTree')['frameTree']['frame']['id']
        call('Page.setInterceptFileChooserDialog', {'enabled': True})
        call('Emulation.setDeviceMetricsOverride', {'width': 1024, 'height': 480,
                                                   'deviceScaleFactor': 1, 'mobile': False})
        call('Emulation.setTouchEmulationEnabled', {'enabled': True, 'maxTouchPoints': 1})
        call('Page.setDocumentContent', {'frameId': main_frame, 'html': WELCOME})
        send(b'S', 'Inserisci un indirizzo o una ricerca')
        next_frame = 0
        viewport_height = 480
        desired_height = 480
        loading_since = None
        page_failed = False
        while not stop.is_set():
            if browser.failure:
                raise ProtocolError('Browser terminato')
            try:
                command = commands.get(timeout=.03)
            except queue.Empty:
                command = {}
            action = command.get('command')
            if action == 'navigate':
                try:
                    url = navigation(command.get('text', ''))
                    page_failed = False
                    loading_since = time.monotonic()
                    send(b'S', 'Caricamento...')
                    result = call('Page.navigate', {'url': url})
                    if result.get('errorText'):
                        page_failed = True
                        send(b'S', 'Pagina non raggiungibile: ' + result['errorText'][:100])
                    else:
                        loading_since = time.monotonic()
                except ValueError as exc:
                    send(b'S', str(exc))
            elif action == 'reload':
                page_failed = False
                call('Page.reload')
                loading_since = time.monotonic()
                send(b'S', 'Caricamento...')
            elif action == 'previous':
                history = call('Page.getNavigationHistory')
                index = history.get('currentIndex', 0)
                if index > 0:
                    page_failed = False
                    loading_since = time.monotonic()
                    send(b'S', 'Caricamento...')
                    call('Page.navigateToHistoryEntry', {'entryId': history['entries'][index - 1]['id']})
            elif action == 'text':
                text = command.get('text', '')
                if isinstance(text, str) and len(text.encode()) <= 2048:
                    call('Input.insertText', {'text': text})
            elif action == 'key':
                key = command.get('key')
                if key in ('Backspace', 'Enter', 'Tab', 'ArrowLeft', 'ArrowRight'):
                    code = {'Backspace': 8, 'Enter': 13, 'Tab': 9, 'ArrowLeft': 37, 'ArrowRight': 39}[key]
                    for event in ('keyDown', 'keyUp'):
                        call('Input.dispatchKeyEvent', {'type': event, 'key': key,
                             'windowsVirtualKeyCode': code, 'text': '\r' if key == 'Enter' and event == 'keyDown' else ''})
            elif action == 'keyboard' and isinstance(command.get('visible'), bool):
                desired_height = 216 if command['visible'] else 480
            elif action == 'touch':
                x, y = command.get('x'), command.get('y')
                if isinstance(x, int) and isinstance(y, int) and 0 <= x < 1024 and 0 <= y < viewport_height:
                    call('Input.dispatchTouchEvent', {'type': 'touchStart', 'touchPoints': [{'x': x, 'y': y}]})
                    call('Input.dispatchTouchEvent', {'type': 'touchEnd', 'touchPoints': []})
            elif action == 'scroll':
                delta = command.get('delta')
                if isinstance(delta, int) and abs(delta) <= 480:
                    call('Input.dispatchMouseEvent', {'type': 'mouseWheel', 'x': 512, 'y': viewport_height // 2,
                                                     'deltaX': 0, 'deltaY': delta})
            # Drain events even while idle; never expose page messages in logs.
            while not browser.events.empty():
                event = browser.events.get_nowait()
                method = event.get('method')
                if method == 'Page.loadEventFired':
                    loading_since = None
                    if not page_failed:
                        send(b'S', 'Pronto')
                elif method == 'Page.frameStartedLoading':
                    if event.get('params', {}).get('frameId') == main_frame and loading_since is None:
                        loading_since = time.monotonic()
                        page_failed = False
                        send(b'S', 'Caricamento...')
                elif method == 'Page.frameNavigated':
                    frame = event.get('params', {}).get('frame', {})
                    if not frame.get('parentId'):
                        main_frame = frame['id']
                        page_failed = bool(frame.get('unreachableUrl'))
                        if page_failed:
                            send(b'S', 'Pagina non raggiungibile. Controlla indirizzo, rete e data della radio.')
                        current_url = frame.get('unreachableUrl') or frame.get('url', '')
                        send(b'U', current_url.encode('utf-8')[:2048].decode('utf-8', errors='ignore'))
                elif method == 'Page.javascriptDialogOpening':
                    call('Page.handleJavaScriptDialog', {'accept': False})
                    send(b'S', 'Finestra della pagina chiusa')
                elif method == 'Inspector.targetCrashed':
                    raise ProtocolError('Pagina terminata. Chiudi e riapri Browser.')
                elif method == 'Target.targetCreated':
                    info = event.get('params', {}).get('targetInfo', {})
                    if info.get('type') == 'page' and info.get('targetId') != target:
                        browser.call('Target.closeTarget', {'targetId': info['targetId']})
                elif method == 'Page.fileChooserOpened':
                    send(b'S', 'Selezione file non disponibile')
            if loading_since and time.monotonic() - loading_since > 30:
                call('Page.stopLoading')
                loading_since = None
                send(b'S', 'Caricamento interrotto. Controlla la rete e riprova.')
            # A cross-document navigation can temporarily have no active page.
            # Resize only after its load event, retaining the latest keyboard intent.
            if desired_height != viewport_height and loading_since is None:
                call('Emulation.setDeviceMetricsOverride', {'width': 1024, 'height': desired_height,
                     'deviceScaleFactor': 1, 'mobile': False})
                viewport_height = desired_height
                if viewport_height == 216:
                    call('Runtime.evaluate', {'expression':
                        'document.activeElement?.scrollIntoView({block:"center",behavior:"instant"})'})
                next_frame = 0
            if time.monotonic() >= next_frame:
                try:
                    encoded = call('Page.captureScreenshot', {'format': 'png', 'captureBeyondViewport': False})['data']
                except ProtocolError as exc:
                    if loading_since and 'Not attached to an active page' in str(exc):
                        next_frame = time.monotonic() + .1
                        continue
                    raise
                if len(encoded) > MAX_FRAME * 4 // 3 + 4:
                    raise ProtocolError('Frame exceeds limit')
                frame = base64.b64decode(encoded, validate=True)
                if frame[:8] != b'\x89PNG\r\n\x1a\n' or struct.unpack('>II', frame[16:24]) != (1024, viewport_height):
                    raise ProtocolError('Invalid frame dimensions')
                send(b'F', frame)
                next_frame = time.monotonic() + .5
    except (OSError, ValueError, KeyError, ProtocolError) as exc:
        if os.environ.get('RADIO_BROWSER_TEST_DIAGNOSTICS') == '1':
            print(type(exc).__name__, str(exc), file=sys.stderr)
        if not stop.is_set():
            try:
                send(b'S', 'Browser non disponibile. Chiudi e riapri per riprovare.')
            except (OSError, ProtocolError):
                pass
        return 0 if graceful_stop.is_set() else 1
    finally:
        stop.set()
        command_reader.join(timeout=1)
        if browser:
            browser.close()
        shutil.rmtree(session_dir)
    return 0 if graceful_stop.is_set() else 1


if __name__ == '__main__':
    sys.exit(main())
