import { around, chunk, flat, merge, move, pixels, star, still } from "./_flat.js";

const DIAGONAL = Math.PI / 4;

function lance(from, to, thick) {
  const list = [];
  for (let x = from; x <= to; x++) {
    const u = (x - from) / (to - from);
    const half = thick * Math.min(1, u * 2.2) * Math.min(1, (1 - u) * 3);
    const rows = Math.floor(half + 0.3);
    for (let y = -rows; y <= rows; y++) list.push([x, y, Math.abs(y) <= half * 0.5 ? 3 : Math.abs(y) <= half * 0.85 ? 2 : 1]);
  }
  return pixels(list);
}

export const { meta, draw } = flat({
  name: "Flat thrust", desc: "A lance of light flashes around the point of contact.", tags: ["melee", "thrust", "one-shot"],
  fps: 15, options: { ramp: "gold" },
}, ({ ramp }) => [
  still(lance(-6, 5, 2), ramp),
  still(merge(lance(-7, 12, 3), move(star(4, 6, 2), 5, 0)), ramp),
  still(merge(lance(-3, 12, 2), move(star(4, 5, 1.2), 6, 0)), ramp),
  still(merge(lance(3, 12, 1), move(around(chunk(1), 4, 5, DIAGONAL), 6, 0)), ramp),
  still(move(around(chunk(1), 4, 6, DIAGONAL), 6, 0), ramp),
]);
