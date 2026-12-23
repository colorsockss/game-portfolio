import { at, chunk, disk, flat, merge, paint, pixels, plus, puffs, ring, splinter, star, still } from "./_flat.js";

// 땅에 닿은 폭발이라 접지선 아래 두 칸까지만 남긴다.
const above = shape => pixels([...shape].map(([key, level]) => [...key.split(",").map(Number), level]).filter(([, y]) => y <= 2));
const lobes = distance => at(disk(4.5, 0.4), [-170, -130, -90, -50, -10].map(degrees => {
  const angle = degrees * Math.PI / 180;
  return [distance * Math.cos(angle), distance * Math.sin(angle) * 0.8];
}));

const shock = r => above(ring(r, 2.4, { squash: 0.24 }));
const jets = (from, to) => above(merge(...[-160, -125, -90, -55, -20].map((degrees, i) => splinter(degrees * Math.PI / 180, from, to * (i % 2 ? 1 : 0.85), 2.2))));
const embers = spots => at(chunk(2), spots);

export const { meta, draw } = flat({
  name: "Flat explosion", desc: "A fireball swells into round lobes on the ground and turns to smoke.", tags: ["fire", "explosion", "one-shot"],
  fps: 12, options: { ramp: "fire" },
}, ({ ramp }) => [
  still(above(star(8, 13, 6, 0.75)), ramp),
  paint(still(shock(12), "gold"), above(merge(disk(9.5, 0.6, 0.8), jets(5, 16))), ramp),
  paint(paint(still(shock(17), "gold"), jets(9, 20), ramp), above(merge(lobes(7.5), disk(8.5, 0.55, 0.78))), ramp),
  paint(paint(still(shock(20), "gold"), embers([[-15, -10], [-8, -18], [3, -21], [11, -16], [17, -8]]), ramp), above(lobes(9)), ramp),
  paint(still(puffs([[-10, -2, 4.6], [-6, -9, 4.6], [1, -11, 4.8], [8, -8, 4.6], [11, -2, 4]]), "smoke"), at(plus(1), [[-15, -14], [-6, -21], [6, -22], [15, -13]]), ramp),
  paint(still(puffs([[-12, -5, 3], [-5, -13, 3], [5, -14, 3], [13, -7, 3]]), "smoke"), at(chunk(1), [[-13, -18], [0, -23], [12, -17]]), ramp),
  still(puffs([[-11, -8, 1], [0, -14, 1], [11, -9, 1]]), "smoke"),
]);
