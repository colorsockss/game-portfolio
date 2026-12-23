import { chunk, flat, plus, rising } from "./_flat.js";

export const { meta, draw } = flat({
  name: "Flat regen", desc: "Small plus signs keep rising from the feet.", tags: ["heal", "aura", "loop"],
  fps: 6, loop: true, options: { ramp: "heal" },
}, ({ ramp }) => rising(ramp, age => (age < 0.75 ? plus(1) : chunk(1)), [[-11, 0], [11, 0.4], [-7, 0.7]], 16, -2));
