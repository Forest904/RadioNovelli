"""Fullscreen player for a publicly selected YouTube video in the browser namespace."""
import os
import re
import signal
import select
import socket
import subprocess
import sys
from urllib.parse import parse_qs, urlsplit


# Packaged next to the broker. The source checkout uses the same canonical data.
from pathlib import Path
import json

profile = Path(__file__).with_name("mpv-output.json")
if not profile.is_file():
    profile = Path(__file__).resolve().parents[2] / "config/mpv-output.json"
VIDEO_OUTPUT_ARGS = tuple(json.loads(profile.read_text()))


def watch_url(address):
    """Only pass a canonical HTTPS watch URL to mpv's YouTube resolver."""
    if not isinstance(address, str) or len(address) > 2048:
        return None
    try:
        parts = urlsplit(address)
    except ValueError:
        return None
    if parts.scheme != 'https':
        return None
    if parts.netloc == 'youtu.be':
        video = parts.path[1:]
    elif parts.netloc in ('www.youtube.com', 'youtube.com', 'm.youtube.com'):
        if parts.path == '/watch':
            values = parse_qs(parts.query).get('v', [])
            video = values[0] if len(values) == 1 else ''
        elif parts.path.startswith('/shorts/'):
            video = parts.path[len('/shorts/'):]
        else:
            return None
    else:
        return None
    if re.fullmatch('[A-Za-z0-9_-]{11}', video):
        return 'https://www.youtube.com/watch?v=' + video
    return None


class VideoPlayer:
    def __init__(self):
        self.process = None

    def poll(self):
        return self.process.poll() if self.process else None

    def start(self, address):
        url = watch_url(address)
        if not url or self.process is not None:
            raise ValueError('Invalid player request')
        self.process = subprocess.Popen([
            '/usr/bin/mpv', '--no-config', *VIDEO_OUTPUT_ARGS,
            '--vd=h264,h264_v4l2m2m,vp9,av1', '--no-terminal',
            '--ytdl-format=bestvideo[vcodec^=avc1][height<=240]+bestaudio/'
            'best[vcodec^=avc1][height<=240]/best[height<=240]',
            '--', url], stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL,
            stderr=subprocess.DEVNULL, start_new_session=True)

    def close(self):
        if self.process is None:
            return
        process = self.process
        try:
            os.killpg(process.pid, signal.SIGTERM)
        except ProcessLookupError:
            pass
        try:
            process.wait(timeout=1)
        except subprocess.TimeoutExpired:
            pass
        # mpv can exit before its network resolver.
        try:
            os.killpg(process.pid, signal.SIGKILL)
        except ProcessLookupError:
            pass
        process.wait()
        self.process = None


class PlayerConnection:
    """Bridge end of the private sequenced-packet socket to the device namespace."""
    def __init__(self, fd):
        self.channel = socket.socket(fileno=fd)
        self.channel.set_inheritable(False)
        self.active = False

    def start(self, address):
        url = watch_url(address)
        if self.active or not url:
            raise ValueError('Invalid player request')
        self.channel.sendall(url.encode('ascii'))
        self.active = True

    def poll(self):
        if self.active and select.select([self.channel], [], [], 0)[0]:
            return 0 if self.channel.recv(8) == b'done' else 1
        return None

    def close(self):
        if self.active:
            self.channel.sendall(b'back')


def serve(fd):
    channel = socket.socket(fileno=fd)
    channel.set_inheritable(False)
    player = VideoPlayer()
    try:
        while True:
            if select.select([channel], [], [], .1)[0]:
                data = channel.recv(256)
                if not data:
                    return
                if data == b'back':
                    if player.process:
                        player.close()
                        channel.sendall(b'done')
                elif player.process is None:
                    try:
                        player.start(data.decode('ascii'))
                    except (OSError, ValueError):
                        channel.sendall(b'failed')
            result = player.poll()
            if result is not None:
                player.close()
                channel.sendall(b'done' if result == 0 else b'failed')
    finally:
        player.close()
        channel.close()


if __name__ == '__main__':
    serve(int(sys.argv[1]))
