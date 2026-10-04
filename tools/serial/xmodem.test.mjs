import { test } from 'node:test';
import assert from 'node:assert/strict';
import { spawn } from 'node:child_process';
import { mkdtempSync, readFileSync, rmSync, copyFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { crc16, sendXmodem } from './xmodem.mjs';

test('CRC-16/XMODEM check vector', () => assert.equal(crc16(Buffer.from('123456789')), 0x31c3));
test('retry then receiver cancellation aborts', async () => {
  const replies = [0x43, 0x15, 0x18];
  const frames = [];
  await assert.rejects(sendXmodem(Buffer.from('test'), {
    send: frame => frames.push(frame), waitByte: async () => replies.shift(),
  }), /cancelled/);
  assert.deepEqual(frames[0], frames[1]);
  assert.deepEqual([...frames[2]], [0x18, 0x18, 0x18]);
});
test('real ARM receiver: wraparound, CRC retry, binary padding and exact content', {skip: !process.env.RADIO_RX}, async () => {
  const directory = mkdtempSync(join(tmpdir(), 'radio-xmodem-'));
  const output = join(directory, 'received');
  const linuxOutput = process.platform === 'win32'
    ? '/mnt/' + output[0].toLowerCase() + output.slice(2).replaceAll('\\', '/') : output;
  const receiver = join(directory, 'rx');
  if (process.platform === 'win32') copyFileSync(process.env.RADIO_RX_WINDOWS, receiver);
  else copyFileSync(process.env.RADIO_RX, receiver);
  const linuxReceiver = linuxOutput.replace(/received$/, 'rx');
  const rx = process.platform === 'win32'
    ? spawn('wsl.exe', ['-d', 'Ubuntu-24.04', '--', process.env.QEMU_ARM, linuxReceiver, linuxOutput])
    : spawn(process.env.QEMU_ARM, [receiver, output]);
  let queue = Buffer.alloc(0), pending;
  function feed() {
    if (!pending) return;
    const at = queue.findIndex(byte => pending.bytes.includes(byte));
    if (at < 0) return;
    const byte = queue[at]; queue = queue.subarray(at + 1);
    const waiter = pending; pending = null; clearTimeout(waiter.timer); waiter.resolve(byte);
  }
  rx.stdout.on('data', data => {queue = Buffer.concat([queue, data]); feed();});
  let errors = '';
  rx.stderr.on('data', data => errors += data);
  const exited = new Promise(resolve => rx.on('exit', resolve));
  const data = Buffer.alloc(270123);
  for (let i = 0; i < data.length; i++) data[i] = i & 255;
  data.fill(0x1a, data.length - 8);
  let corrupted = false;
  try {
    await sendXmodem(data, {
      send(frame) {
        if (!corrupted && frame.length > 100) {
          corrupted = true; frame = Buffer.from(frame); frame[100] ^= 1;
        }
        rx.stdin.write(frame);
      },
      waitByte(bytes, ms, label) {
        return new Promise((resolve, reject) => {
          pending = {bytes, resolve, timer: setTimeout(() => reject(new Error(label)), ms)};
          feed();
        });
      },
    });
    // BusyBox 1.37 rx calls exit(n >= 0): successful receive returns 1.
    // The transport therefore requires EOT ACK plus independent SHA256.
    assert.equal(await exited, 1, errors);
    assert.deepEqual(readFileSync(output).subarray(0, data.length), data);
    assert.match(errors, /crc error/);
  } finally {
    rx.kill(); rmSync(directory, {recursive:true, force:true});
  }
});
