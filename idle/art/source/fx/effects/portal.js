import { at, chunk, flat, paint, pillar, pixels, plus, ring, still } from "./_flat.js";

// 빛줄기의 x(반지름의 비율)와 높이(height의 비율).
const BEAMS = [[-0.75, 0.6], [-0.3, 1], [0.25, 0.8], [0.75, 0.55]];

export const { meta, draw } = flat({
  name: "Flat portal", desc: "A ring opens on the ground and throws up four shafts inside a soft pillar of light.", tags: ["portal", "summon", "one-shot"],
  fps: 10, options: { ramp: "gold", radius: 8, height: 18 },
}, ({ ramp, radius, height }) => {
  const floor = (scale, pieces = 0) => ring(radius * scale, pieces ? 1.6 : 2.4, { pieces, squash: 0.32 });
  const light = (low, high) => {
    const list = [];
    for (const [x, k] of BEAMS) {
      const left = Math.round(x * radius);
      for (let y = Math.round(height * k * low); y <= Math.round(height * k * high); y++) {
        list.push([left, -y, 3]);
        if (y <= height * k * high - 2) list.push([left + 1, -y, 2]);
      }
    }
    return pixels(list);
  };
  const tips = scale => BEAMS.map(([x, k]) => [x * radius, -height * k * scale]);
  const half = Math.round(radius * 0.85);
  const signs = scale => at(plus(1), [[-radius * 1.1, -height * 0.45 * scale], [radius * 1.1, -height * 0.7 * scale]]);
  return [
    still(floor(0.5), ramp),
    pillar(paint(still(floor(1), ramp), light(0.05, 0.3), ramp), ramp, half, height * 0.6, 0.5),
    pillar(paint(paint(still(floor(1.1), ramp), light(0.05, 0.75), ramp), signs(0.8), ramp), ramp, half, height * 1.1, 0.6),
    pillar(paint(paint(still(floor(1.1), ramp), light(0.3, 1), ramp), signs(1.2), ramp), ramp, half, height * 1.25, 0.45),
    pillar(paint(still(floor(1.1, 6), ramp), light(0.65, 1.1), ramp), ramp, half, height * 1.25, 0.22),
    still(at(plus(1), tips(1.05)), ramp),
    still(at(chunk(1), tips(1.2)), ramp),
  ];
});
