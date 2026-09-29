import { test } from 'node:test';
import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';
import { decodePhoto } from './camera-photo.mjs';
import { spawnSync } from 'node:child_process';
const token = '0123456789abcdef';
const data = Buffer.alloc(614400, 128);
const hash = createHash('sha256').update(data).digest('hex');
const payload = data.toString('base64').match(/.{1,76}/g).join('\r\n');
const patternData = Buffer.alloc(614400, 64);
const patternHash = createHash('sha256').update(patternData).digest('hex');
const patternPayload = patternData.toString('base64').match(/.{1,76}/g).join('\r\n');
const text = `noise\r\nCAMERA_EXPORT_BEGIN ${token} kind=scene bytes=614400 sha256=${hash}\r\n${payload}\r\nCAMERA_EXPORT_END ${token} kind=scene\r\nCAMERA_EXPORT_BEGIN ${token} kind=pattern bytes=614400 sha256=${patternHash}\r\n${patternPayload}\r\nCAMERA_EXPORT_END ${token} kind=pattern\r\nCAMERA_EXPORT_STATUS ${token} status=0\r\nCAMERA_EXPORT_DONE ${token}`;
test('verified full photo with CRLF', () => assert.deepEqual(decodePhoto(text, token, 'scene').data, data));
test('verified second framed pattern', () => assert.deepEqual(decodePhoto(text, token, 'pattern').data, patternData));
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
