import { createHash } from 'node:crypto';

// Statistics are a rejection gate, not proof of a recognizable scene/bars.
export function analyzePhoto(data) {
  if (data.length !== 614400) throw new Error('Expected packed VGA UYVY');
  let identicalQuartets = 0;
  for (let i = 0; i < data.length; i += 4)
    if (data[i] === data[i + 1] && data[i] === data[i + 2] && data[i] === data[i + 3])
      identicalQuartets++;
  const channels = {};
  for (const [name, offsets] of [['Y', [1, 3]], ['U', [0]], ['V', [2]]]) {
    const histogram = new Uint32Array(256);
    const bands = Array.from({ length: 8 }, () => ({ sum: 0, count: 0 }));
    let sum = 0, count = 0;
    for (let i = 0; i < data.length; i += 4) {
      const band = Math.floor(((i / 2) % 640) / 80);
      for (const offset of offsets) {
        const value = data[i + offset];
        histogram[value]++; sum += value; count++;
        bands[band].sum += value; bands[band].count++;
      }
    }
    const values = Array.from(histogram.keys()).filter(v => histogram[v]);
    channels[name] = { min: values[0], max: values.at(-1),
      unique: values.length, mean: sum / count,
      columnBands: bands.map(b => b.sum / b.count) };
  }
  const nearUniform = Object.values(channels).every(c => c.max - c.min <= 8);
  const identicalLanes = identicalQuartets === data.length / 4;
  return { channels, identicalQuartets, pixelGate:
    nearUniform ? 'FAIL_NEAR_UNIFORM' :
      identicalLanes ? 'FAIL_IDENTICAL_UYVY_LANES' : 'VISUAL_REVIEW_REQUIRED' };
}

export function decodePhoto(text, token, kind) {
  if (!/^[0-9a-f]{16}$/.test(token)) throw new Error('Invalid token');
  if (!/^(scene|pattern|href_scene|href_pattern|restored_scene|restored_pattern|baseline|pclk_flip|order_02|order_04|bit_reverse|restored)$/.test(kind)) throw new Error('Invalid photo kind');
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
