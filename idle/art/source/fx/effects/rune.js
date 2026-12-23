import { around, flat, paint, pixels, ring, still } from "./_flat.js";

const GEM = pixels([[0, 0, 3], [1, 0, 3], [-1, 0, 2]]);

export const { meta, draw } = flat({
  name: "Flat rune", desc: "A ring on the ground with three lights circling it.", tags: ["buff", "aura", "loop"],
  fps: 6, loop: true, options: { ramp: "rage", radius: 8 },
}, ({ ramp, radius }) => {
  const floor = new Map([...ring(radius, 3.2, { squash: 0.3 }).keys()].map(key => [key, 1]));
  return Array.from({ length: 6 }, (_, i) => paint(still(floor, ramp), around(GEM, 3, radius - 0.5, i * Math.PI / 9, 0.3), ramp, false));
});
