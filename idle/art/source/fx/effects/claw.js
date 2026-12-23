import { flat, merge, pixels, still } from "./_flat.js";

const STEPS = 80;

// 기준점은 배우의 앞 가장자리와 접지선이 만나는 곳이다. 위에서 아래 뒤로 긋는 발톱 자국 하나. tail~head만 남고 양 끝이 가늘다.
function mark(index, head, tail, thick) {
  const strokes = [];
  for (let i = 0; i <= STEPS; i++) {
    const u = i / STEPS;
    const s = tail + (head - tail) * u;
    const half = thick * Math.sin(Math.PI * (0.08 + u * 0.8)) / 2;
    const cx = -6 + 5 * index - 7 * s + 3 * Math.sin(Math.PI * s);
    const cy = -13 + Math.abs(index - 1) + 14 * s;
    const list = [];
    for (let y = Math.floor(cy) - 3; y <= cy + 4; y++) {
      for (let x = Math.floor(cx) - 3; x <= cx + 4; x++) {
        const d = Math.hypot(x - cx, y - cy);
        if (d <= Math.max(0.55, half)) list.push([x, y, u > 0.45 && d <= half * 0.6 ? 3 : u > 0.25 ? 2 : 1]);
      }
    }
    strokes.push(pixels(list));
  }
  return merge(...strokes);
}

export const { meta, draw } = flat({
  name: "Flat claw", desc: "Three thick claw marks raked down and back.", tags: ["melee", "claw", "one-shot"],
  fps: 12, options: { ramp: "rage" },
}, ({ ramp }) => [[0.5, 0, 3], [1, 0.1, 4], [1, 0.35, 3], [1, 0.7, 1.6]]
  .map(span => still(merge(...[0, 1, 2].map(index => mark(index, ...span))), ramp)));
