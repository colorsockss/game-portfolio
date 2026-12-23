import { TAU } from "../../core/index.js";
import { around, chunk, disk, flat, merge, paint, shift, splinter, star, still } from "./_flat.js";

const DIAGONAL = Math.PI / 4;
// 길이가 번갈아 다른 파편
const shards = (from, to, width) => merge(...Array.from({ length: 8 }, (_, i) => splinter(DIAGONAL / 2 + i * TAU / 8, from, to * (i % 2 ? 1 : 0.8), width)));

export const { meta, draw } = flat({
  name: "Flat critical", desc: "An eight-point flash that turns into a long cross and a ring of chips. drop lowers it.", tags: ["hit", "critical", "one-shot"],
  fps: 15, options: { ramp: "gold", drop: 0 },
}, ({ ramp, drop }) => [
  still(disk(5, 0.75), ramp),
  still(merge(star(8, 12, 6, 0.7), shards(3, 12, 1.6)), ramp),
  paint(still(star(4, 15, 4.5, 0.6), ramp), shards(6, 14, 1.7), ramp),
  paint(still(star(4, 14, 2, 0.5), ramp), shards(10, 16, 1.3), ramp),
  paint(still(star(4, 9, 1, 0.5), ramp), around(chunk(2), 8, 14, Math.PI / 8), ramp),
  still(around(chunk(1), 8, 16, Math.PI / 8), ramp),
].map(frame => shift(frame, 0, drop)));
