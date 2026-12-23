import { disk, flat, move, paint, pixels, still } from "./_flat.js";

const CRACKS = ["0,-1", "1,1", "-1,1", "-1,-1"];

// 앞이 둥글고 뒤로 가늘게 나부끼는 불덩이.
function tail(r, length, i) {
  const list = [];
  for (let x = -length; x <= r; x++) {
    if (x < 4 - length && (((x + i) % 3) + 3) % 3 === 0) continue;
    const u = Math.min(1, (x + length) / length);
    const half = x < 0 ? r * u ** 0.8 : Math.sqrt(r * r - x * x);
    const wave = Math.round(1.1 * Math.sin(x * 0.8 + i * Math.PI / 2) * (1 - u));
    const rows = Math.round(half);
    for (let y = -rows; y <= rows; y++) {
      const d = Math.hypot(x > 0 ? x : x * 0.45, y);
      list.push([x, y + wave, d <= r * 0.5 ? 3 : d <= r * 0.95 ? 2 : 1]);
    }
  }
  return pixels(list);
}

function rock(i) {
  const stone = pixels([...disk(3.4).keys()].map(key => {
    const [x, y] = key.split(",").map(Number);
    return [x, y, x + y < -3 ? 3 : x + y > 2 ? 1 : 2];
  }));
  return stone.set(CRACKS[i], 1);
}

export const { meta, draw } = flat({
  name: "Flat comet", desc: "A round bolt with a flickering tail. height is the tail length; boulder adds a rock at its head.", tags: ["projectile", "loop"],
  fps: 12, loop: true, options: { ramp: "fire", radius: 3, height: 9, boulder: false },
}, ({ ramp, radius, height, boulder }) => [0, 1, 2, 3].map(i => {
  const frame = still(move(tail(radius, height, i), -1, 0), ramp);
  return boulder ? paint(frame, move(rock(i), -1, 0), "stone") : frame;
}));
