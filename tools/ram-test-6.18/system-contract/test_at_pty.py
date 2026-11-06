#!/usr/bin/env python3
"""Actual AT helper against an independent PTY peer; no device/network access."""
import os
import pty
import select
import subprocess
import sys
import time


def scenario(name, chunks, expected, prefix):
    master, slave = pty.openpty()
    process = subprocess.Popen([*prefix, os.ttyname(slave), 'AT+CEREG?', '1'],
                               stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    try:
        command = b''; deadline = time.monotonic() + 3
        while not command.endswith(b'\r'):
            if time.monotonic() >= deadline:
                raise AssertionError('helper did not send command')
            if select.select([master], [], [], .05)[0]:
                command += os.read(master, 1024)
        assert command == b'AT+CEREG?\r', command
        for data, delay in chunks:
            if data: os.write(master, data)
            if delay: time.sleep(delay)
        stdout, stderr = process.communicate(timeout=3)
        assert process.returncode == expected, (name, process.returncode, stdout, stderr)
        print('PASS', name)
    finally:
        if process.poll() is None: process.kill(); process.wait()
        os.close(master); os.close(slave)


prefix = sys.argv[1:]
for name, chunks, code in [
    ('fragmented-ok', [(b'\r\n+CEREG: 0,1\r\nO', .02), (b'K\r', .02), (b'\n', 0)], 0),
    ('urc-before-ok', [(b'\r\n+CEREG: 2\r\n+CEREG: 1\r\nOK\r\n', 0)], 0),
    ('error', [(b'\r\n+CME ERROR: 10\r\n', 0)], 4),
    ('truncated-connect', [(b'\r\nCONNECT', 0)], 3),
    ('connectivity-is-not-connect', [(b'\r\nCONNECTIVITY: 1\r\n', 0)], 3),
    ('connect-speed', [(b'\r\nCONNECT 115200\r\n', 0)], 0),
    ('embedded-ok', [(b'\r\n+TEXT: OK\r\n', 0)], 3),
    ('truncated-error', [(b'\r\n+CME ERROR:', 0)], 3),
    ('no-response', [], 3),
]:
    scenario(name, chunks, code, prefix)
