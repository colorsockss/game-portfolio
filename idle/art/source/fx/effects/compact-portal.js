import { Rng, ease, fit, sparkle } from "../../core/index.js";

export const meta = {
  name: "Compact portal",
  desc: "A ground ring opens, throws up a few vertical rays, then collapses into motes.",
  tags: ["portal", "summon", "one-shot"],
  size: [62, 57],
  origin: [31, 50],
  duration: 0.95,
  fps: 24,
  loop: false,
  bg: "ground",
  options: {
    palette: ["#192637", "#387879", "#85cdb6", "#b4ecce", "#fbfff0"],
    radius: 13, height: 27, count: 5, crest: false, seed: 6,
  },
};

export function create(o) {
  const colors = fit(o.palette, 5);
  const random = new Rng(o.seed);
  const motes = Array.from({ length: o.count }, (_, i) => ({
    x: ((2 * i + 1) / o.count - 1) * o.radius,
    delay: random.range(0.08, 0.23),
    height: o.height * random.range(0.47, 0.96),
  }));
  return {
    draw(p, time) {
      // 안쪽이 빈 고리를 접지선에 놓아 등장하는 배우의 실루엣을 남긴다.
      if (time < 0.66) {
        const opening = ease.outQuad(Math.min(1, 0.28 + time / 0.18));
        const closing = ease.inQuad(Math.min(1, (0.66 - time) / 0.25));
        const radius = Math.max(1, Math.round(o.radius * opening * closing));
        const height = Math.max(1, radius * 0.26);
        const frontColor = colors[time < 0.38 ? 3 : 2];
        // 고리 뒤의 바닥이 보이도록 가운데를 비운다.
        p.ellipse(0, 0, radius, height,
          (_, angle) => angle < 0 ? colors[1] : frontColor,
          (distance) => distance >= 1 - 1.25 / height ? 1 : 0,
        );
      }
      if (o.crest && time > 0.14 && time < 0.53) {
        const progress = (time - 0.14) / 0.39;
        const y = -Math.round(o.height * ease.outQuad(progress));
        sparkle(p, 0, y, progress < 0.6 ? 5 : 3, colors[4], colors[2], 0);
      }
      for (const mote of motes) {
        const age = (time - mote.delay) / 0.66;
        if (age < 0 || age >= 1) continue;
        const x = Math.round(mote.x);
        const y = -Math.round(mote.height * ease.outQuad(age));
        const tail = Math.round(9 * (1 - age));
        if (age < 0.68) p.line(x, y, x, Math.min(0, y + tail), colors[2]);
        p.px(x, y, colors[age < 0.68 ? 4 : 2]);
      }
    },
  };
}
