import { spawn } from "node:child_process";
import { appendFileSync, createWriteStream, mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { createHash, randomBytes } from "node:crypto";
import { basename, dirname, resolve } from "node:path";
import { createInterface } from "node:readline";
import { decodePhoto, analyzePhoto } from "./camera-photo.mjs";
import { sendXmodem } from "./xmodem.mjs";

const [sessionDirArg, port = "COM8", ...options] = process.argv.slice(2);
const usage = "usage: node plink-session.mjs SESSION_DIR [COM_PORT] [--baud=115200|460800|921600] [--arm-autoboot] [--persistent-development|--p4-inventory]";
if (sessionDirArg === "--help" || sessionDirArg === "-h") {
  console.log(usage);
  process.exit(0);
}
if (!sessionDirArg || sessionDirArg.startsWith("-")) {
  console.error(usage);
  process.exit(1);
}
const armAutobootAtStart = options.includes("--arm-autoboot");
const baudOption = options.find((option) => option.startsWith("--baud="));
const baud = baudOption ? Number(baudOption.slice(7)) : 115200;
if (![115200, 460800, 921600].includes(baud)) throw new Error("unsupported serial baud rate");
const plinkPath = process.env.PLINK_PATH || "C:\\Program Files\\PuTTY\\plink.exe";

const sessionDir = resolve(sessionDirArg);
mkdirSync(sessionDir, { recursive: true });
const started = new Date().toISOString();
const commandsPath = resolve(sessionDir, "commands.jsonl");
const raw = createWriteStream(resolve(sessionDir, "rx.bin"), { flags: "a" });
const readable = createWriteStream(resolve(sessionDir, "readable.log"), { flags: "a" });
const stderr = createWriteStream(resolve(sessionDir, "stderr.log"), { flags: "a" });

function event(value) {
  appendFileSync(commandsPath, `${JSON.stringify({ utc: new Date().toISOString(), ...value })}\n`);
}

writeFileSync(resolve(sessionDir, "session.json"), JSON.stringify({
  started,
  port,
  settings: `${baud},8,n,1,N`,
  client: plinkPath,
  phase: options.includes("--p4-inventory")
    ? "p4/p10 read-only inventory; no journal replay, fsck repair, or eMMC writes"
    : options.includes("--persistent-development")
    ? "U26/U28a: authorized app partition only after live identification; preserve bootloader; record old environment"
    : "live RAM roadmap; no flash, saveenv, or internal filesystem mounts",
}, null, 2));

const plink = spawn(plinkPath, [
  "-serial", port, "-sercfg", `${baud},8,n,1,N`,
], { stdio: ["pipe", "pipe", "pipe"] });
event({ event: "plink-start", pid: plink.pid });
process.stderr.write(`[local] Plink pid=${plink.pid}, ${port} ${baud} 8N1 no-flow\n`);

let rxQueue = Buffer.alloc(0);
let waiter = null;
let autobootArmed = armAutobootAtStart;
let textTail = "";
let serialCapture = null;

if (autobootArmed) {
  event({ event: "autoboot-stop-armed", source: "command-line" });
  process.stderr.write("[local] U-Boot autoboot stop armed\n");
}

function feedWaiter() {
  if (!waiter) return;
  const index = rxQueue.findIndex((byte) => waiter.bytes.has(byte));
  if (index < 0) return;
  const byte = rxQueue[index];
  rxQueue = rxQueue.subarray(index + 1);
  const active = waiter;
  waiter = null;
  clearTimeout(active.timer);
  active.resolve(byte);
}

plink.stdout.on("data", (chunk) => {
  raw.write(chunk);
  readable.write(chunk.toString("utf8"));
  if (!serialCapture?.mute) process.stdout.write(chunk);
  textTail = (textTail + chunk.toString("latin1")).slice(-512);
  if (autobootArmed && textTail.includes("Hit any key to stop autoboot")) {
    autobootArmed = false;
    plink.stdin.write(Buffer.from("\r", "ascii"));
    event({ event: "autoboot-stop-sent" });
    process.stderr.write("[local] U-Boot autoboot stop sent\n");
  }
  rxQueue = Buffer.concat([rxQueue, chunk]);
  if (rxQueue.length > 65536) rxQueue = rxQueue.subarray(rxQueue.length - 65536);
  feedWaiter();
  if (serialCapture) {
    if (serialCapture.stream) {
      serialCapture.bytes += chunk.length;
      serialCapture.text = (serialCapture.text + chunk.toString("ascii")).slice(-512);
    } else serialCapture.text += chunk.toString("ascii");
    const endAt = serialCapture.text.indexOf(serialCapture.endMarker);
    if (endAt >= 0) {
      const active = serialCapture;
      serialCapture = null;
      clearTimeout(active.timer);
      active.resolve(active.text.slice(0, endAt + active.endMarker.length));
    } else if ((serialCapture.stream ? serialCapture.bytes : serialCapture.text.length) > serialCapture.maxBytes) {
      const active = serialCapture;
      serialCapture = null;
      clearTimeout(active.timer);
      active.reject(new Error("serial capture exceeded size limit"));
    }
  }
});
plink.stderr.on("data", (chunk) => {
  stderr.write(chunk);
  process.stderr.write(chunk);
});

function waitByte(bytes, timeoutMs, label) {
  if (waiter) throw new Error("internal error: overlapping serial wait");
  return new Promise((resolvePromise, reject) => {
    waiter = {
      bytes: new Set(bytes),
      resolve: resolvePromise,
      timer: setTimeout(() => {
        waiter = null;
        reject(new Error(`timeout waiting for ${label}`));
      }, timeoutMs),
    };
    feedWaiter();
  });
}

function delay(timeoutMs) {
  return new Promise((resolvePromise) => setTimeout(resolvePromise, timeoutMs));
}

function captureUntil(endMarker, timeoutMs, maxBytes) {
  if (serialCapture) throw new Error("internal error: overlapping serial capture");
  return new Promise((resolvePromise, reject) => {
    serialCapture = {
      text: "", endMarker, maxBytes, mute: true,
      resolve: resolvePromise, reject,
      timer: setTimeout(() => {
        serialCapture = null;
        reject(new Error(`timeout waiting for ${endMarker}`));
      }, timeoutMs),
    };
  });
}

async function captureBackup(command) {
  const remote = String(command.remote || "");
  if (!/^\/tmp\/[A-Za-z0-9._-]+$/.test(remote)) throw new Error("backup source must be a simple /tmp file");
  if (serialCapture) throw new Error("serial capture already active");
  const token = randomBytes(8).toString("hex");
  const endMarker = `\r\nP4_BACKUP_END_${token}\r\n`;
  plink.stdin.write(Buffer.from('stty -echo\r', 'ascii'));
  await delay(400);
  const pending = new Promise((resolvePromise, reject) => {
    serialCapture = {
      text: "", bytes: 0, stream: true, endMarker, maxBytes: 250000000, mute: true,
      resolve: resolvePromise, reject,
      timer: setTimeout(() => {
        serialCapture = null;
        reject(new Error(`timeout waiting for ${endMarker}`));
      }, 7200000),
    };
  });
  event({ event: "backup-stream-start", remote, token });
  plink.stdin.write(Buffer.from(
    `echo P4_BACKUP_BEGIN_${token}; sha256sum ${remote}; wc -c < ${remote}; base64 ${remote}; echo P4_BACKUP_END_${token}; stty echo\r`, "ascii"));
  await pending;
  event({ event: "backup-stream-complete", remote, token });
  process.stderr.write(`[local] Backup stream ${remote} complete; decode and verify rx.bin using token ${token}\n`);
}

async function captureCdda(command) {
  const device = command.device || "/dev/sr0";
  const track = Number(command.track ?? 2);
  const seconds = Number(command.seconds ?? 2);
  if (!/^\/dev\/sr[0-9]+$/.test(device) || !Number.isInteger(track) || track < 1 ||
      !Number.isInteger(seconds) || seconds < 1 || seconds > 5 || !command.output) {
    throw new Error("capture-cdda requires device /dev/srN, positive track, seconds 1..5, and output");
  }
  const token = randomBytes(8).toString("hex");
  const endMarker = `CDDA_EXPORT_END ${token}`;
  const pending = captureUntil(endMarker, 180000, 2000000);
  const shell = `cd-audio-export.sh ${device} ${track} ${seconds} ${token}\r`;
  event({ event: "cdda-capture-start", device, track, seconds, token });
  plink.stdin.write(Buffer.from(shell, "ascii"));
  const captured = await pending;
  const begin = new RegExp(`CDDA_EXPORT_BEGIN ${token} bytes=(\\d+) sha256=([0-9a-f]{64})\\r?\\n`);
  const match = captured.match(begin);
  if (!match) throw new Error("CDDA export begin marker missing");
  const payloadStart = match.index + match[0].length;
  const payloadEnd = captured.indexOf(endMarker, payloadStart);
  const encoded = captured.slice(payloadStart, payloadEnd).replace(/\s/g, "");
  if (!/^[A-Za-z0-9+/]*={0,2}$/.test(encoded))
    throw new Error("CDDA export contains non-base64 serial data");
  const wav = Buffer.from(encoded, "base64");
  const expectedBytes = Number(match[1]);
  const expectedHash = match[2];
  const actualHash = createHash("sha256").update(wav).digest("hex");
  if (wav.length !== expectedBytes || actualHash !== expectedHash)
    throw new Error(`CDDA host verification failed bytes=${wav.length}/${expectedBytes} sha256=${actualHash}/${expectedHash}`);
  const output = resolve(command.output);
  mkdirSync(dirname(output), { recursive: true });
  writeFileSync(output, wav);
  plink.stdin.write(Buffer.from("touch /run/cdda-host-copy.ok\r", "ascii"));
  event({ event: "cdda-capture-complete", output, bytes: wav.length, sha256: actualHash });
  process.stderr.write(`[local] CDDA WAV saved: ${output} (${wav.length} bytes, sha256=${actualHash})\n`);
}

function crc16(data) {
  let crc = 0;
  for (const value of data) {
    crc ^= value << 8;
    for (let bit = 0; bit < 8; bit += 1) {
      crc = ((crc << 1) ^ ((crc & 0x8000) ? 0x1021 : 0)) & 0xffff;
    }
  }
  return crc;
}

async function capturePhoto(diagnostic = false, href = false) {
  const token = randomBytes(8).toString('hex');
  const kinds = href ? ['scene', 'pattern', 'href_scene', 'href_pattern', 'restored_scene', 'restored_pattern'] : diagnostic ? ['baseline', 'pclk_flip', 'order_02', 'order_04', 'bit_reverse', 'restored'] : ['scene', 'pattern'];
  // DONE follows cleanup status on success and failure; fail promptly on either.
  const pending = captureUntil(`CAMERA_EXPORT_DONE ${token}`, diagnostic ? 1200000 : 300000, diagnostic ? 6500000 : 2200000);
  plink.stdin.write(Buffer.from(`${href ? 'href-export.sh' : diagnostic ? 'camera-photo-diagnostic-export.sh' : 'camera-photo-export.sh'} ${token}\r`, 'ascii'));
  const captured = await pending;
  const rejected = [];
  for (const kind of kinds) {
    const { data, sha256 } = decodePhoto(captured, token, kind);
    const output = resolve(sessionDir, `camera-${token}-${kind}.png`);
    const source = resolve(sessionDir, `camera-${token}-${kind}.uyvy`);
    writeFileSync(source, data, { flag: 'wx' });
    const analysis = analyzePhoto(data);
    writeFileSync(resolve(sessionDir, `camera-${token}-${kind}.json`),
      JSON.stringify({ kind, sha256, ...analysis }, null, 2) + '\n');
    event({ event: 'camera-pixel-analysis', kind, ...analysis });
    if (analysis.pixelGate.startsWith('FAIL_')) rejected.push(kind);
    await new Promise((ok, fail) => {
      const child = spawn(process.env.FFMPEG_PATH || 'ffmpeg', [
        '-v', 'error', '-n', '-f', 'rawvideo', '-pixel_format', 'uyvy422',
        '-video_size', '640x480', '-i', source, '-frames:v', '1', output,
      ], { stdio: ['ignore', 'ignore', 'pipe'], timeout: 30000 });
      let errors = '';
      child.stderr.on('data', c => { errors += c; });
      child.on('error', fail);
      child.on('exit', code => code === 0 ? ok() : fail(new Error(`Photo conversion: ${errors}`)));
    });
    const histogram = new Uint32Array(256);
    for (const value of data) histogram[value] += 1;
    let low = -1;
    let high = -1;
    let used = 0;
    for (let value = 0; value < histogram.length; value += 1) {
      if (histogram[value] === 0) continue;
      if (low < 0) low = value;
      high = value;
      used += 1;
    }
    event({ event: 'camera-photo-received', kind, output, source, sha256,
      bytes: data.length, uniqueByteValues: used, byteRange: [low, high] });
    process.stderr.write(`[local] Verified ${kind}: ${output}; byte range=${low}..${high}, unique=${used}; visual inspection required\n`);
    if (process.platform === 'win32' && !diagnostic) {
      await new Promise((ok, fail) => {
        const child = spawn('powershell.exe', ['-NoProfile', '-NonInteractive', '-Command',
          'Start-Process -FilePath $env:RADIONOVELLI_PHOTO -ErrorAction Stop'], {
          env: { ...process.env, RADIONOVELLI_PHOTO: output }, windowsHide: true, timeout: 15000,
        });
        child.on('error', fail);
        child.on('exit', code => code === 0 ? ok() : fail(new Error('Cannot open photo viewer')));
      });
      event({ event: 'camera-viewer-requested', kind, output });
    }
  }
  if (rejected.length) throw new Error(`Pixel gate failed: ${rejected.join(', ')}; all exports and diagnostics retained; do not rebind in this boot`);
}

async function pushGzipBase64(command) {
  const remote = String(command.remote || '');
  if (!/^\/tmp\/[A-Za-z0-9._-]+$/.test(remote))
    throw new Error('push-gzip-base64 remote path must be a simple /tmp name');
  const compressed = readFileSync(resolve(command.file));
  const { gunzipSync } = await import('node:zlib');
  const plain = gunzipSync(compressed);
  const sha256 = createHash('sha256').update(plain).digest('hex');
  const token = randomBytes(8).toString('hex');
  const delimiter = `RN_PUSH_${token}`;
  const done = `PUSH_DONE ${token}`;
  const pending = captureUntil(done, 240000, 1000000);

  plink.stdin.write(Buffer.from('stty -echo\r', 'ascii'));
  await delay(300);
  plink.stdin.write(Buffer.from(
    `base64 -d <<'${delimiter}' | gzip -dc > ${remote}\r`, 'ascii'));
  const encoded = compressed.toString('base64');
  for (let offset = 0; offset < encoded.length; offset += 760) {
    const lines = encoded.slice(offset, offset + 760).match(/.{1,76}/g).join('\n');
    plink.stdin.write(Buffer.from(`${lines}\n`, 'ascii'));
    // Stay below 115200-bit/s payload rate; otherwise the target TTY can
    // silently drop a tail even though the local Plink pipe accepted it.
    await delay(300);
  }
  plink.stdin.write(Buffer.from(
    `${delimiter}\ractual=$(sha256sum ${remote}); actual=\${actual%% *}; ` +
    `status=1; [ "$actual" = ${sha256} ] && status=0; ` +
    `echo PUSH_STATUS ${token} status=$status sha256=$actual; ` +
    `echo ${done}; stty echo\r`, 'ascii'));
  const captured = await pending;
  const ok = new RegExp(`PUSH_STATUS ${token} status=0 sha256=${sha256}`).test(captured);
  if (!ok) throw new Error(`target file verification failed for ${remote}`);
  event({ event: 'serial-file-pushed', remote, bytes: plain.length, sha256 });
  process.stderr.write(`[local] Verified serial file: ${remote} (${plain.length} bytes, sha256=${sha256})\n`);
}

function packet(marker, number, payload) {
  const crc = crc16(payload);
  return Buffer.concat([
    Buffer.from([marker, number & 0xff, 0xff - (number & 0xff)]),
    payload,
    Buffer.from([crc >> 8, crc & 0xff]),
  ]);
}

async function pushXmodem(command) {
  const remote = String(command.remote || '');
  if (!/^\/(?:tmp|persist)\/[A-Za-z0-9._-]+$/.test(remote))
    throw new Error('XMODEM destination must be a simple /tmp or /persist file');
  const data = readFileSync(resolve(command.file));
  if (!data.length) throw new Error('Empty XMODEM input');
  const sha = createHash('sha256').update(data).digest('hex');
  const token = randomBytes(8).toString('hex');
  const end = `XMODEM_DONE ${token}`;
  plink.stdin.write('stty -echo\r');
  await delay(300);
  rxQueue = Buffer.alloc(0);
  const pending = captureUntil(end, Math.ceil(data.length / 1000) * 1000 + 120000, 2000000);
  // Consume rejection even if the protocol fails before we await the transcript.
  pending.catch(() => {});
  // BusyBox 1.37 rx has inverted exit status; only protocol completion AND hash qualify.
  plink.stdin.write(`saved_log=$(cat /proc/sys/kernel/printk); echo 1 > /proc/sys/kernel/printk; ln -sf /usr/bin/radio4g-rx /tmp/rx; /tmp/rx ${remote}.rx; head -c ${data.length} ${remote}.rx > ${remote}; echo '${sha}  ${remote}' | sha256sum -c -; status=$?; rm -f ${remote}.rx; echo "$saved_log" > /proc/sys/kernel/printk; echo XMODEM_STATUS_${token}=$status; echo '${end}'; stty echo\r`);
  event({event:'xmodem-start', file:resolve(command.file), remote, bytes:data.length, sha256:sha});
  await sendXmodem(data, {send: bytes => plink.stdin.write(bytes), waitByte,
    progress: bytes => process.stderr.write(`[local] XMODEM ${remote}: ${bytes}/${data.length}\n`)});
  const transcript = await pending;
  if (!transcript.includes(`XMODEM_STATUS_${token}=0`)) throw new Error('XMODEM target SHA256 verification failed');
  event({event:'xmodem-complete', remote, bytes:data.length, sha256:sha});
  process.stderr.write(`[local] XMODEM verified: ${remote} sha256=${sha}\n`);
}

async function sendPacket(data, number, blockSize, retries = 10) {
  const payload = Buffer.alloc(blockSize, 0x1a);
  data.copy(payload);
  const frame = packet(blockSize === 1024 ? 0x02 : 0x01, number, payload);
  for (let attempt = 0; attempt < retries; attempt += 1) {
    plink.stdin.write(frame);
    const reply = await waitByte([0x06, 0x15, 0x18], 10000, `ACK block ${number}`);
    if (reply === 0x06) return;
    if (reply === 0x18) throw new Error(`receiver cancelled block ${number}`);
  }
  throw new Error(`too many retries for block ${number}`);
}

async function sendYmodem(filePath, address) {
  const { readFileSync } = await import("node:fs");
  const data = readFileSync(filePath);
  const name = basename(filePath);
  rxQueue = Buffer.alloc(0);
  const loadCommand = `loady ${address}\r`;
  event({ event: "ymodem-start", name, address, bytes: data.length, command: loadCommand });
  plink.stdin.write(Buffer.from(loadCommand, "ascii"));
  await waitByte([0x43], 30000, "initial YMODEM C");

  const header = Buffer.from(`${name}\0${data.length}\0`, "ascii");
  await sendPacket(header, 0, 128);
  await waitByte([0x43], 10000, "post-header C");

  let block = 1;
  for (let offset = 0; offset < data.length; offset += 1024) {
    await sendPacket(data.subarray(offset, offset + 1024), block, 1024);
    if (block % 256 === 0 || offset + 1024 >= data.length) {
      process.stderr.write(`[local] YMODEM ${name}: ${Math.min(offset + 1024, data.length)}/${data.length}\n`);
    }
    block = (block + 1) & 0xff;
  }

  plink.stdin.write(Buffer.from([0x04]));
  let endReply = await waitByte([0x06, 0x15, 0x18], 10000, "EOT reply");
  if (endReply === 0x15) {
    plink.stdin.write(Buffer.from([0x04]));
    endReply = await waitByte([0x06, 0x18], 10000, "second EOT ACK");
  }
  if (endReply !== 0x06) throw new Error("receiver cancelled at EOT");
  await waitByte([0x43], 10000, "final YMODEM C");
  await sendPacket(Buffer.alloc(0), 0, 128);
  event({ event: "ymodem-complete", name, bytes: data.length });
  process.stderr.write(`[local] YMODEM complete: ${name} (${data.length} bytes)\n`);
}

const rl = createInterface({ input: process.stdin, crlfDelay: Infinity });
let action = Promise.resolve();
rl.on("line", (line) => {
  action = action.then(async () => {
    const command = JSON.parse(line);
    if (command.op === "send") {
      event({ event: "tx", data: command.data });
      plink.stdin.write(Buffer.from(command.data, "utf8"));
    } else if (command.op === "send-sensitive") {
      if (typeof command.data !== "string") throw new Error("send-sensitive requires string data");
      event({ event: "tx-sensitive", label: command.label || "redacted", bytes: Buffer.byteLength(command.data) });
      plink.stdin.write(Buffer.from("stty -echo\r", "ascii"));
      await delay(200);
      plink.stdin.write(Buffer.from(command.data, "utf8"));
      await delay(200);
      plink.stdin.write(Buffer.from("stty echo\r", "ascii"));
    } else if (command.op === "arm-autoboot") {
      autobootArmed = true;
      textTail = "";
      event({ event: "autoboot-stop-armed" });
      process.stderr.write("[local] U-Boot autoboot stop armed\n");
    } else if (command.op === "ymodem") {
      if (!command.address) throw new Error("ymodem requires an address");
      await sendYmodem(resolve(command.file), command.address);
    } else if (command.op === "capture-cdda") {
      await captureCdda(command);
    } else if (command.op === "capture-backup") {
      await captureBackup(command);
    } else if (command.op === "capture-camera") {
      await capturePhoto();
    } else if (command.op === "capture-camera-href") {
      await capturePhoto(true, true);
    } else if (command.op === "capture-camera-diagnostic") {
      await capturePhoto(true);
    } else if (command.op === "push-gzip-base64") {
      await pushGzipBase64(command);
    } else if (command.op === "push-xmodem") {
      await pushXmodem(command);
    } else if (command.op === "close") {
      plink.stdin.end();
    } else {
      throw new Error(`unknown op: ${command.op}`);
    }
  }).catch((error) => {
    event({ event: "controller-error", error: String(error.stack || error) });
    process.stderr.write(`[local] ${error.stack || error}\n`);
  });
});

plink.on("exit", (code) => {
  if (serialCapture) {
    const active = serialCapture;
    serialCapture = null;
    clearTimeout(active.timer);
    active.reject(new Error(`Plink exited during serial capture with code ${code}`));
  }
  event({ event: "plink-exit", code });
  process.stderr.write(`[local] Plink exited with code ${code}\n`);
  raw.end(); readable.end(); stderr.end();
  process.exitCode = code ?? 1;
});
