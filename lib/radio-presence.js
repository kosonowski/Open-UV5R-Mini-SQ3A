// The serial adapter identifies a port. A reply from the far end identifies the radio.
export async function probeCable(link, { timeout = 1200, retry = false } = {}) {
  const lines = await link.cmd('ping', timeout, retry);
  const pong = lines.find(line => /^pong \S/.test(line));
  if (!pong) throw new Error('no reply');
  const id = lines.find(line => /^rid [0-9a-f]{16}$/i.test(line))?.slice(4).toUpperCase();
  // Blank factory records have the same checksums on every radio.
  return { pong, id: !id || id === 'ECBB4B55ECBB4B55' || id === '3FB3C61A3FB3C61A' ? null : id };
}

export function cableIdentity(previous, current) {
  if (!previous || !current) return 'unverified';
  return previous === current ? 'same' : 'different';
}
