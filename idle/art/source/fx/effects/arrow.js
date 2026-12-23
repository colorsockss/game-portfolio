import { flat, paint, pixels } from "./_flat.js";

const row = (from, count, y, level) => Array.from({ length: count }, (_, i) => [from - i, y, typeof level === "number" ? level : level(from - i)]);
const SHAFT = pixels(row(-4, 8, 0, x => (x > -8 ? 2 : 1)));
const FEATHER = pixels([[-12, -1, 3], [-11, -1, 2], [-12, 1, 3], [-11, 1, 2], [-13, 0, 3]]);
const HEAD = pixels([[1, 0, 3], [0, 0, 3], [-1, 0, 3], [-2, 0, 2], [-3, 0, 2], [-1, -1, 3], [-2, -1, 3], [-3, -1, 2], [-1, 1, 2], [-2, 1, 2], [-3, 1, 1]]);

export const { meta, draw } = flat({
  name: "Flat arrow", desc: "An arrow with a steel head and two flickering speed lines. Its tip is the origin.", tags: ["projectile", "arrow", "loop"],
  fps: 15, loop: true, options: { ramp: "steel" },
}, ({ ramp }) => [0, 1, 2].map(i => {
  const frame = new Map();
  paint(frame, pixels(row(-15 - i * 2, 4, 0, 2)), ramp, false);
  paint(frame, pixels(row(-21 + i * 2, 2, i % 2 ? 1 : -1, 1)), ramp, false);
  paint(frame, SHAFT, "earth");
  paint(frame, FEATHER, "fire");
  return paint(frame, HEAD, "stone");
}));
