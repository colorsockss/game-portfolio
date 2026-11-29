import { cycle, fit } from "../../core/index.js";

export const meta = {
  name: "Compact regeneration",
  desc: "A low halo gives off four green plus signs that rise along the actor.",
  tags: ["aura", "heal", "loop"],
  size: [40, 52],
  origin: [20, 44],
  duration: 3,
  loop: true,
  fps: 12,
  bg: "ground",
  options: { palette: ["#172a23", "#52823f", "#afda6c", "#dcf098", "#ffffff"], seed: 7,
    radius: 10, height: 26, count: 4 },
};

export function draw(p, time, o) {
  const colors = fit(o.palette, 5);
  p.ellipse(0, 0, o.radius, 2, colors[2]);
  p.ellipse(0, 0, o.radius - 2, 1, colors[1]);
  cycle(time, meta.duration, o.count, o.seed, rng => rng.range(1.2, 1.7), (age, life, rng, i) => {
    const progress = age / life;
    const x = (i % 2 ? 1 : -1) * rng.range(4, o.radius);
    const y = -2 - progress * o.height;
    const alpha = Math.min(1, progress * 8, (1 - progress) * 5);
    p.beam(x, y - 2, x, y + 2, 1.5, colors[1], alpha);
    p.line(x - 2, y, x + 2, y, colors[2], alpha);
    p.line(x, y - 1, x, y + 1, colors[3], alpha);
    p.dot(x, y, colors[4], alpha);
  });
}
