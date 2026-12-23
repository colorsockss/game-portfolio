import { flat, move, puffs, star, still } from "./_flat.js";

export const { meta, draw } = flat({
  name: "Flat poof", desc: "A flash and a round cloud that parts and rises.", tags: ["smoke", "death", "one-shot"],
  fps: 12, options: { ramp: "smoke" },
}, ({ ramp }) => [
  still(move(star(8, 7, 3.5), 0, -5), "gold"),
  ...[
    [[-4, -3, 3.5], [4, -3, 3.5], [0, -6, 4.5]],
    [[-7, -2, 3], [7, -2, 3], [-3, -6, 4.5], [4, -5, 4.5], [0, -2, 3]],
    [[-8, -4, 3], [-3, -9, 3.5], [4, -8, 3], [9, -4, 2.5]],
    [[-9, -6, 2], [-2, -12, 2.5], [8, -8, 2]],
    [[-10, -8, 1], [-2, -14, 1.2], [9, -10, 1]],
  ].map(cloud => still(puffs(cloud), ramp)),
]);
