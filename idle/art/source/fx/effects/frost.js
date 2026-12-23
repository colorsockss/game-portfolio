import { at, chunk, disk, flat, move, paint, plus, spike, still } from "./_flat.js";

const CRYSTALS = [[-8, 9, 4, -0.45], [8, 9, 4, 0.45], [-4, 15, 5, -0.2], [5, 14, 5, 0.25], [0, 19, 6, 0]];

function grow(ramp, grown) {
  const frame = new Map();
  for (const [x, height, width, lean] of CRYSTALS) paint(frame, spike(x, Math.max(1, Math.round(height * grown)), width, lean), ramp);
  return frame;
}

export const { meta, draw } = flat({
  name: "Flat frost", desc: "Ice crystals shoot out of the ground, glint and shatter.", tags: ["ice", "ground", "one-shot"],
  fps: 10, options: { ramp: "ice" },
}, ({ ramp }) => [
  still(move(disk(3), 0, -2), ramp),
  grow(ramp, 0.45), grow(ramp, 0.85), grow(ramp, 1),
  paint(grow(ramp, 1), at(plus(1), [[-10, -13], [-5, -18], [7, -17], [11, -11]]), ramp),
  still(at(chunk(2), [[-10, -9], [-5, -15], [0, -19], [5, -13], [10, -8], [-2, -7], [3, -3]]), ramp),
  still(at(chunk(1), [[-11, -6], [-6, -11], [1, -15], [7, -9], [11, -4]]), ramp),
]);
