import { createHash } from 'node:crypto';

export function decodePhoto(text, token, kind) {
  if (!/^[0-9a-f]{16}$/.test(token)) throw new Error('Invalid token');
  if (!/^(scene|pattern)$/.test(kind)) throw new Error('Invalid photo kind');
  const header = new RegExp(`(?:^|\\n)CAMERA_EXPORT_BEGIN ${token} kind=${kind} bytes=614400 sha256=([0-9a-f]{64})\\r?\\n`);
  const match = header.exec(text);
  if (!match) throw new Error('Photo header missing');
  const start = match.index + match[0].length;
  const end = text.indexOf(`CAMERA_EXPORT_END ${token} kind=${kind}`, start);
  if (end < 0) throw new Error('Photo end missing');
  if (!new RegExp(`(?:^|\\n)CAMERA_EXPORT_STATUS ${token} status=0\\r?\\n`).test(text))
    throw new Error('Capture/cleanup did not complete successfully');
  const encoded = text.slice(start, end).replace(/[\r\n]/g, '');
  if (!/^[A-Za-z0-9+/]+={0,2}$/.test(encoded)) throw new Error('Contaminated base64');
  const data = Buffer.from(encoded, 'base64');
  if (data.toString('base64') !== encoded || data.length !== 614400)
    throw new Error('Truncated or noncanonical photo');
  const sha256 = createHash('sha256').update(data).digest('hex');
  if (sha256 !== match[1]) throw new Error('Photo hash mismatch');
  return { data, sha256 };
}
