import { TAU, cycle, fit, sparkle } from "../../core/index.js";

export const meta = {
  name: "Status motes",
  desc: "Small motes drift from a fighter without painting over its outline. Embers lift, poison beads drip and frost crosses skim the feet.",
  tags: ["status", "aura", "loop"],
  size: [38, 47],
  origin: [19, 39],
  duration: 1.2,
  loop: true,
  fps: 20,
  bg: "ground",
  options: {
    palette: ["#352818", "#934025", "#ed6934", "#ffb450", "#ffe5a0"],
    kind: "ember",
    count: 7,
    spread: 11,
    height: 20,
    seed: 23,
  },
};

export function draw(p, t, o) {
  const colors = fit(o.palette, 5);
  cycle(t, meta.duration, o.count, o.seed, rng => rng.range(0.42, 0.9), (age, life, rng, i) => {
    const progress = age / life;
    const side = i % 2 === 0 ? -1 : 1;
    const alpha = Math.min(1, progress * 9, (1 - progress) * 4);
    const x = side * (rng.range(5, o.spread) + progress * 3) + Math.sin(progress * TAU);
    if (o.kind === "frost") {
      const y = rng.range(-o.height, 0) + progress * 3;
      sparkle(p, x, y, 1.5 * alpha, colors[4], colors[2], alpha * 0.5);
    } else if (o.kind === "poison") {
      const y = rng.range(-o.height, -7) + progress * progress * 7;
      p.circle(x, y, 1.5, colors[0], alpha);
      p.dot(x, y, colors[2], alpha);
      p.dot(x - 1, y - 1, colors[4], alpha);
      if (progress > 0.32)
        p.dot(x, y - 2, colors[3], 0.65 * alpha);
      p.glow(x, y, 3, colors[3], 0.25 * alpha);
    } else {
      const y = rng.range(-o.height, -5) - progress * 10;
      p.dot(x + 1, y + 1, colors[1], alpha);
      p.dot(x, y, colors[progress < 0.4 ? 4 : 2], alpha);
      p.dot(x, y - 1, colors[3], alpha * alpha);
      p.glow(x, y, 3, colors[2], 0.32 * alpha);
    }
  });
}
