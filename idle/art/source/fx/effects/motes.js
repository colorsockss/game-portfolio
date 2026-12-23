import { flat, pixels, rising } from "./_flat.js";

const DOT = pixels([[0, 0, 2]]);
const EMBER = pixels([[-1, 0, 2], [0, 0, 3], [1, 0, 1], [0, -1, 2], [0, -2, 1]]);
const FLAME = pixels([[-1, 0, 2], [0, 0, 3], [1, 0, 1], [0, -1, 3], [0, -2, 1], [-1, -1, 2], [1, -1, 1], [0, 1, 2]]);
const DOWN = pixels([[-2, 0, 2], [-1, 1, 3], [0, 2, 3], [1, 1, 2], [2, 0, 1], [-2, -1, 3], [-1, 0, 3], [0, 1, 2], [1, 0, 2], [2, -1, 1]]);
const DROP = pixels([[0, 0, 3], [1, 0, 2], [0, 1, 2], [1, 1, 1]]);

// 상태마다 떠오르는 모양, [x, 위상], 높이(음수면 내려간다), 시작 y.
const KINDS = {
  fire: [age => (age > 0.8 ? DOT : age < 0.5 ? FLAME : EMBER), [[-10, 0.1], [11, 0.45], [-6, 0.8]], 13, -1],
  poison: [age => (age < 0.75 ? DROP : DOT), [[-10, 0.2], [11, 0.55], [-5, 0.9]], 10, -1],
  ice: [() => DOWN, [[-11, 0], [11, 0.5]], -8, -10],
};

export const { meta, draw } = flat({
  name: "Flat motes", desc: "Flames and bubbles keep drifting up around the body, or chevrons sink beside it (by ramp).", tags: ["status", "aura", "loop"],
  fps: 9, loop: true, options: { ramp: "fire" },
}, ({ ramp }) => rising(ramp, ...KINDS[ramp]));
