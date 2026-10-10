import { test } from 'node:test';
import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';
import { decodePhoto, analyzePhoto } from './camera-photo.mjs';
import { spawnSync } from 'node:child_process';
const token = '0123456789abcdef';
const data = Buffer.alloc(614400, 128);
test('reject ram19-like uniform pixels independently of transport hash', () => {
  assert.equal(analyzePhoto(data).pixelGate, 'FAIL_NEAR_UNIFORM');
});
test('reject ram20 scene whose four UYVY lanes are identical', () => {
  const frame = Buffer.alloc(614400);
  for (let i = 0; i < frame.length; i += 4) frame.fill(103 + ((i / 1280) % 36), i, i + 4);
  assert.equal(analyzePhoto(frame).pixelGate, 'FAIL_IDENTICAL_UYVY_LANES');
});
test('UYVY channel order and spatial variation require visual review', () => {
  const frame = Buffer.alloc(614400);
  for (let i = 0; i < frame.length; i += 4) {
    frame[i] = 90; frame[i + 2] = 170;
    frame[i + 1] = frame[i + 3] = Math.floor(((i / 2) % 640) / 80) * 30;
  }
  const result = analyzePhoto(frame);
  assert.equal(result.channels.U.mean, 90);
  assert.equal(result.channels.V.mean, 170);
  assert.deepEqual(result.channels.Y.columnBands, [0, 30, 60, 90, 120, 150, 180, 210]);
  assert.equal(result.pixelGate, 'VISUAL_REVIEW_REQUIRED');
});
const hash = createHash('sha256').update(data).digest('hex');
const payload = data.toString('base64').match(/.{1,76}/g).join('\r\n');
const patternData = Buffer.alloc(614400, 64);
const patternHash = createHash('sha256').update(patternData).digest('hex');
const patternPayload = patternData.toString('base64').match(/.{1,76}/g).join('\r\n');
const text = `noise\r\nCAMERA_EXPORT_BEGIN ${token} kind=scene bytes=614400 sha256=${hash}\r\n${payload}\r\nCAMERA_EXPORT_END ${token} kind=scene\r\nCAMERA_EXPORT_BEGIN ${token} kind=pattern bytes=614400 sha256=${patternHash}\r\n${patternPayload}\r\nCAMERA_EXPORT_END ${token} kind=pattern\r\nCAMERA_EXPORT_STATUS ${token} status=0\r\nCAMERA_EXPORT_DONE ${token}`;
test('verified full photo with CRLF', () => assert.deepEqual(decodePhoto(text, token, 'scene').data, data));
test('verified second framed pattern', () => assert.deepEqual(decodePhoto(text, token, 'pattern').data, patternData));
test('verified DVP diagnostic frame label', () => {
  const diagnostic = text.replaceAll('kind=scene', 'kind=pclk_flip');
  assert.deepEqual(decodePhoto(diagnostic, token, 'pclk_flip').data, data);
});

test('HREF A/B/A labels remain independently hash- and cleanup-checked', () => {
  for (const kind of ['href_scene', 'href_pattern', 'restored_scene', 'restored_pattern']) {
    const frame = text.replaceAll('kind=scene', `kind=${kind}`);
    assert.deepEqual(decodePhoto(frame, token, kind).data, data);
    assert.throws(() => decodePhoto(frame.replace('status=0', 'status=1'), token, kind));
    assert.throws(() => decodePhoto(frame.replace(hash, '0'.repeat(64)), token, kind));
  }
});
test('reject corruption', () => assert.throws(() => decodePhoto(text.replace(payload.slice(0, 76), 'A'.repeat(76)), token, 'scene')));
test('reject kernel log inside payload', () => assert.throws(() => decodePhoto(text.replace(payload, payload + '\n[12] kernel message'), token, 'scene')));
test('reject failed cleanup', () => assert.throws(() => decodePhoto(text.replace('status=0', 'status=1'), token, 'scene')));
test('reject stale token', () => assert.throws(() => decodePhoto(text, '1111111111111111', 'scene')));
test('reject wrong kind', () => assert.throws(() => decodePhoto(text, token, 'invalid')));
test('reject partial transfer', () => assert.throws(() => decodePhoto(text.slice(0, 10000), token, 'scene')));
test('FFmpeg decodes one VGA UYVY frame to a PNG', () => {
  const result = spawnSync(process.env.FFMPEG_PATH || 'ffmpeg', [
    '-v', 'error', '-f', 'rawvideo', '-pixel_format', 'uyvy422',
    '-video_size', '640x480', '-i', 'pipe:0', '-frames:v', '1',
    '-f', 'image2pipe', '-vcodec', 'png', 'pipe:1',
  ], { input: data, maxBuffer: 2000000 });
  assert.equal(result.status, 0, result.stderr?.toString());
  assert.equal(result.stdout.subarray(1, 4).toString(), 'PNG');
  assert.equal(result.stdout.readUInt32BE(16), 640);
  assert.equal(result.stdout.readUInt32BE(20), 480);
});
