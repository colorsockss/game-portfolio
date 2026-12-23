import { chunk, flat, move, paint, puffs, ring, spike, star, still } from "./_flat.js";

const ROCKS = [[-8, 6, -0.5], [-3, 10, -0.2], [4, 13, 0.1], [10, 9, 0.35], [16, 6, 0.6]];
const BITS = [[-10, -4], [0, -10], [9, -12], [18, -5]];

function crack(ramp, grown, flown, pieces = 0) {
  const frame = still(move(ring(12 + flown, 3, { squash: 0.28, pieces }), 4, 1), "gold");
  for (const [x, height, lean] of ROCKS) paint(frame, spike(x, Math.max(1, Math.round(height * grown)), 5, lean), ramp);
  if (grown > 0.5) for (const [x, y] of BITS) paint(frame, move(chunk(2), x, y - flown), ramp);
  return frame;
}

export const { meta, draw } = flat({
  name: "Flat slam", desc: "The ground flashes, rocks jut out around the blow and settle into dust.", tags: ["melee", "ground", "one-shot"],
  fps: 12, options: { ramp: "earth" },
}, ({ ramp }) => [
  still(move(star(8, 9, 4), 4, -2), "gold"),
  ...[[0.7, 0], [1, 1], [0.95, 3], [0.6, 5, 8]].map(step => crack(ramp, ...step)),
  still(puffs([[-10, -2, 3.2], [-5, -3, 2.6], [13, -3, 2.6], [19, -2, 3.2]]), "earth"),
  still(puffs([[-12, -4, 2], [21, -4, 2]]), "earth"),
]);
