import { area, at, chunk, flat, paint, plus, still } from "./_flat.js";

// 기준점은 배우의 앞 가장자리와 접지선이 만나는 곳이다. 초승달의 각도 위치 s는 위 뒤가 0, 앞 아래가 1이다. 바깥 날이 희고 안쪽으로 갈수록 어둡다.
const moon = (head, tail, thick) => area(18, (x, y) => {
  const dx = x + 8;
  const dy = (y + 7) * 1.1;
  const d = Math.hypot(dx, dy);
  const s = (Math.atan2(dy, dx) * 180 / Math.PI + 130) / 200;
  if (s < tail || s > head || d > 9.3) return 0;
  const width = thick * Math.sin(Math.PI * (s - tail) / (head - tail)) ** 0.8;
  const depth = 9 - d;
  return depth > width ? 0 : depth <= width * 0.45 ? 3 : depth <= width * 0.75 ? 2 : 1;
});

// 날이 지나간 앞쪽으로 튀는 불꽃
const SPARKS = [null, at(chunk(2), [[4, -10], [5, -3]]), at(plus(1), [[6, -12], [8, -5], [5, 2]]), at(chunk(1), [[8, -13], [11, -6], [7, 3]]), at(chunk(1), [[10, -13], [13, -7]])];

export const { meta, draw } = flat({
  name: "Flat slash", desc: "A crescent blade that sweeps from behind overhead to the front of the feet.", tags: ["melee", "slash", "one-shot"],
  fps: 15, options: { ramp: "blade" },
}, ({ ramp }) => [[0.45, 0, 2.4], [0.9, 0, 3.6], [1, 0.12, 4], [1, 0.4, 2.8], [1, 0.65, 1.6]].map((span, i) => (SPARKS[i] ? paint(still(moon(...span), ramp), SPARKS[i], ramp) : still(moon(...span), ramp))));
