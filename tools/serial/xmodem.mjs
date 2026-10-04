// CRC XMODEM-1K; zero padding preserves binary tails. Receiver truncates by length.
export function crc16(data) {
  let crc = 0;
  for (const value of data) {
    crc ^= value << 8;
    for (let bit = 0; bit < 8; bit++) crc = ((crc << 1) ^ ((crc & 0x8000) ? 0x1021 : 0)) & 0xffff;
  }
  return crc;
}

export async function sendXmodem(data, { send, waitByte, progress = () => {} }) {
  await waitByte([0x43], 30000, 'XMODEM initial CRC request');
  try {
    for (let offset = 0, number = 1; offset < data.length; offset += 1024, number++) {
      const payload = Buffer.alloc(1024);
      data.copy(payload, 0, offset, Math.min(offset + 1024, data.length));
      const crc = crc16(payload);
      const frame = Buffer.concat([Buffer.from([2, number & 255, 255 - (number & 255)]), payload, Buffer.from([crc >> 8, crc & 255])]);
      let accepted = false;
      for (let retry = 0; retry < 10; retry++) {
        send(frame);
        const reply = await waitByte([6, 0x15, 0x18], 10000, `XMODEM block ${number}`);
        if (reply === 0x18) throw new Error('XMODEM receiver cancelled');
        if (reply === 6) { accepted = true; break; }
      }
      if (!accepted) throw new Error('XMODEM retry limit');
      if (number % 256 === 0 || offset + 1024 >= data.length) progress(Math.min(offset + 1024, data.length));
    }
    send(Buffer.from([4]));
    let reply = await waitByte([6, 0x15, 0x18], 10000, 'XMODEM EOT');
    if (reply === 0x15) { send(Buffer.from([4])); reply = await waitByte([6, 0x18], 10000, 'XMODEM EOT retry'); }
    if (reply !== 6) throw new Error('XMODEM EOT cancelled');
  } catch (error) {
    send(Buffer.from([0x18, 0x18, 0x18]));
    throw error;
  }
}
