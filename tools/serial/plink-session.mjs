import { spawn } from "node:child_process";
import { appendFileSync, createWriteStream, mkdirSync, writeFileSync } from "node:fs";
import { createHash, randomBytes } from "node:crypto";
import { basename, dirname, resolve } from "node:path";
import { createInterface } from "node:readline";

const [sessionDirArg, port = "COM8", ...options] = process.argv.slice(2);
if (!sessionDirArg) throw new Error("usage: node plink-session.mjs SESSION_DIR [COM_PORT]");
const armAutobootAtStart = options.includes("--arm-autoboot");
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
  settings: "115200,8,n,1,N",
  client: plinkPath,
  phase: "live RAM roadmap; no flash, saveenv, or internal filesystem mounts",
}, null, 2));

const plink = spawn(plinkPath, [
  "-serial", port, "-sercfg", "115200,8,n,1,N",
], { stdio: ["pipe", "pipe", "pipe"] });
event({ event: "plink-start", pid: plink.pid });
process.stderr.write(`[local] Plink pid=${plink.pid}, ${port} 115200 8N1 no-flow\n`);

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
    serialCapture.text += chunk.toString("ascii");
    const endAt = serialCapture.text.indexOf(serialCapture.endMarker);
    if (endAt >= 0) {
      const active = serialCapture;
      serialCapture = null;
      clearTimeout(active.timer);
      active.resolve(active.text.slice(0, endAt + active.endMarker.length));
    } else if (serialCapture.text.length > serialCapture.maxBytes) {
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

function packet(marker, number, payload) {
  const crc = crc16(payload);
  return Buffer.concat([
    Buffer.from([marker, number & 0xff, 0xff - (number & 0xff)]),
    payload,
    Buffer.from([crc >> 8, crc & 0xff]),
  ]);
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
