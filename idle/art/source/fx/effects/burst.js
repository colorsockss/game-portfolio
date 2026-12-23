import { around, chunk, disk, flat, move, plus, ring, still } from "./_flat.js";

export const { meta, draw } = flat({
  name: "Flat burst", desc: "A ball of light opens into a ring, breaks and leaves six sparks. lift raises it.", tags: ["cast", "burst", "one-shot"],
  fps: 15, options: { ramp: "gold", radius: 7, lift: 0 },
}, ({ ramp, radius: r, lift = 0 }) => [
  disk(r * 0.35, 0.8),
  disk(r * 0.65, 0.6),
  ring(r * 0.85, Math.max(2.6, r * 0.32)),
  ring(r, 2.2, { pieces: 6, gap: 0.3 }),
  around(plus(1), 6, r * 1.1, Math.PI / 6),
  around(chunk(1), 6, r * 1.25, Math.PI / 6),
].map(shape => still(move(shape, 0, -lift), ramp)));
