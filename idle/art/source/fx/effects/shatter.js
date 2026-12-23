import { TAU } from "../../core/index.js";
import { around, chunk, flat, merge, move, plus, ring, splinter, still } from "./_flat.js";

const PIECES = 8;
/** 둘레에 비스듬히 선 조각을 바깥으로 날린다. */
const shards = (r, size) => merge(...Array.from({ length: PIECES }, (_, i) => {
  const angle = (i + 0.5) * TAU / PIECES;
  return move(splinter(angle + (i % 2 ? 0.7 : -0.7), -size, size, 1.6), r * Math.cos(angle), r * Math.sin(angle));
}));

export const { meta, draw } = flat({
  name: "Flat shatter", desc: "The shield bubble flashes, cracks along its own rim and its shards fly apart.", tags: ["shield", "break", "one-shot"],
  fps: 12, size: [64, 64], origin: [32, 32], options: { ramp: "ice", radius: 18 },
}, ({ ramp, radius: r }) => [
  ring(r, 3),
  ring(r + 1, 3, { pieces: PIECES, gap: 0.25 }),
  shards(r + 3, 4),
  shards(r + 6, 2.5),
  merge(around(plus(1), 4, r + 7, Math.PI / 4), around(chunk(1), 4, r + 7)),
].map(shape => still(shape, ramp)));
