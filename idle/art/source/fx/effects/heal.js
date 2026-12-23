import { cross, flat, move, paint, plus, ring } from "./_flat.js";

// 더하기의 x, 나오는 프레임, 크기.
const SIGNS = [[-5, 0, 1], [4, 1, 2], [-1, 3, 2], [6, 4, 1], [-6, 5, 1]];
const FLOOR = [[4, 3], [8, 4], [10, 4], [11, 4], [11, 3.4, 6]];

export const { meta, draw } = flat({
  name: "Flat heal", desc: "Plus signs float up from a ring at the feet.", tags: ["heal", "one-shot"],
  fps: 10, options: { ramp: "heal" },
}, ({ ramp }) => Array.from({ length: 8 }, (_, i) => {
  const frame = new Map();
  if (FLOOR[i]) paint(frame, ring(FLOOR[i][0], FLOOR[i][1], { pieces: FLOOR[i][2] ?? 0, squash: 0.3 }), ramp);
  for (const [x, start, size] of SIGNS) {
    const age = i - start + 1;
    if (age > 0 && age < 5) paint(frame, move(size > 1 && age > 1 && age < 4 ? cross(3, 1) : plus(1), x, -2 - age * 4), ramp);
  }
  return frame;
}));
