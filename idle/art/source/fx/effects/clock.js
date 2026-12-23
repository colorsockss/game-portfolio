import { disk, flat, move, ring, still } from "./_flat.js";

export const { meta, draw } = flat({
  name: "Flat clock", desc: "A white clock whose long hand ticks around beside the head.", tags: ["status", "aura", "loop"],
  fps: 4, loop: true, options: { ramp: "ice" },
}, ({ ramp }) => Array.from({ length: 8 }, (_, i) => {
  const face = new Map([...disk(4.4).keys()].map(key => [key, 3]));
  for (const key of ring(4.6, 1.1).keys()) face.set(key, 2);
  const angle = i * Math.PI / 4 - Math.PI / 2;
  for (let s = 0; s < 4; s++) face.set(`${Math.round(s * Math.cos(angle)) + 0},${Math.round(s * Math.sin(angle)) + 0}`, 1);
  for (let x = 0; x < 3; x++) face.set(`${x},0`, 1);
  return still(move(face, -13, 4), ramp);
}));
