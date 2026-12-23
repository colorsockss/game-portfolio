import { flat, move, paint, pixels } from "./_flat.js";

const SMALL = pixels([[0, -1, 3], [-1, 0, 2], [0, 0, 3], [1, 0, 2]]);
const BIG = pixels([[0, -2, 3], [0, -1, 3], [-2, -1, 2], [-1, -1, 3], [1, -1, 2], [2, -1, 1], [-1, 0, 2], [0, 0, 3], [1, 0, 1], [-1, 1, 2], [1, 1, 1]]);

export const { meta, draw } = flat({
  name: "Flat stun", desc: "Three stars circle over the head, smaller at the back.", tags: ["status", "aura", "loop"],
  fps: 9, loop: true, options: { ramp: "gold" },
}, ({ ramp }) => Array.from({ length: 6 }, (_, i) => {
  const angles = [0, 1, 2].map(k => i * Math.PI / 9 + k * 2 * Math.PI / 3).sort((a, b) => Math.sin(a) - Math.sin(b));
  const frame = new Map();
  for (const a of angles) paint(frame, move(Math.sin(a) > -0.3 ? BIG : SMALL, Math.cos(a) * 7, Math.sin(a) * 2), ramp);
  return frame;
}));
