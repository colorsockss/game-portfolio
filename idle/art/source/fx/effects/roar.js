import { around, chunk, disk, flat, move, paint, ring, still } from "./_flat.js";

const wave = (r, width, options) => move(ring(r, width, options), 0, -14);

export const { meta, draw } = flat({
  name: "Flat roar", desc: "Two shock rings push out from the chest and break up.", tags: ["shout", "ring", "one-shot"],
  fps: 12, options: { ramp: "rage" },
}, ({ ramp }) => [
  still(move(disk(5, 0.7), 0, -14), ramp),
  still(wave(10, 2.4), ramp),
  paint(still(wave(15, 2.4), ramp), wave(8, 1.8), ramp),
  ...[[18, 12], [20, 16]].map(([outer, inner]) => paint(
    still(wave(outer, 1.6, { pieces: 8, gap: 0.4 }), ramp), wave(inner, 1.8, { pieces: 8, turn: Math.PI / 8, gap: 0.4 }), ramp)),
  still(move(around(chunk(1), 8, 21), 0, -14), ramp),
]);
