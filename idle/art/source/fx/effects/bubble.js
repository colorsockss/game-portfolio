import { flat, paint, pixels, ring, still } from "./_flat.js";

const RIM = [...ring(18, 1.1).keys()].map(key => key.split(",").map(Number));

export const { meta, draw } = flat({
  name: "Flat bubble", desc: "A clear shield with a highlight that runs around its rim.", tags: ["shield", "aura", "loop"],
  fps: 6, loop: true, size: [48, 48], origin: [24, 24], options: { ramp: "ice" },
}, ({ ramp }) => Array.from({ length: 6 }, (_, i) => {
  const shape = pixels(RIM.map(([x, y]) => {
    const turn = (Math.atan2(y, x) * 180 / Math.PI - i * 60 + 720) % 360;
    return [x, y, turn < 70 || (turn >= 180 && turn < 210) ? 3 : turn < 180 ? 2 : 1];
  }));
  return paint(still(shape, ramp), pixels([[-13, -7, 3], [-12, -9, 3], [-11, -10, 3], [-9, -12, 3]]), ramp, false);
}));
