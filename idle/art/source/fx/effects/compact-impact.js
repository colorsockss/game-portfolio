import { Rng, TAU, ease, fit } from "../../core/index.js";

export const meta = {
  name: "Compact impact",
  desc: "A solid diamond and short, coloured chips radiating from the contact point.",
  tags: ["hit", "spark", "one-shot"],
  size: [44, 38],
  origin: [22, 19],
  duration: 0.34,
  fps: 24,
  loop: false,
  bg: "dark",
  options: {
    palette: ["#382d39", "#ab795b", "#eec491", "#fff1d5", "#ffffff"],
    radius: 8, count: 4, core: 2, seed: 4,
  },
};

export function create(o) {
  const colors = fit(o.palette, 5);
  const random = new Rng(o.seed);
  const rays = Array.from({ length: o.count }, (_, i) => {
    const angle = i * TAU / o.count - 0.27 + random.range(-0.14, 0.14);
    return {
      x: Math.cos(angle),
      y: Math.sin(angle),
      reach: o.radius * random.range(0.68, 1),
      life: random.range(0.19, 0.30),
    };
  });

  return {
    draw(p, time) {
      // 첫 프레임의 밝은 마름모가 접점을 잡고, 두 프레임 뒤부터는 파편만 남는다.
      if (time < 0.075) {
        const core = time < 0.035 ? o.core : o.core - 1;
        for (let y = -core - 1; y <= core + 1; y++) {
          const width = core + 1 - Math.abs(y);
          p.line(-width, y, width, y, colors[2]);
          if (width > 0) p.line(1 - width, y, width - 1, y, colors[4]);
        }
      }
      for (const ray of rays) {
        const age = time / ray.life;
        if (age >= 1) continue;
        const distance = ray.reach * (0.56 + 0.44 * ease.outQuad(age));
        const x = Math.round(ray.x * distance);
        const y = Math.round(ray.y * distance);
        if (age < 0.55) {
          const tail = Math.max(o.core + 1, distance - 3 + 2 * age);
          p.line(Math.round(ray.x * tail), Math.round(ray.y * tail), x, y, colors[2]);
        }
        p.px(x, y, colors[age < 0.55 ? 3 : 2]);
      }
    },
  };
}
