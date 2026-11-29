// 섬광과 퍼지는 고리는 Sprite Fusion의 pickup을 참고했다 (https://www.spritefusion.com/pixel-art-vfx/pickup).
// MIT License, Copyright (c) 2026 Hugo Duprez.
import { Rng, TAU, clamp, ease, fit, sparkle } from "../../core/index.js";

export const meta = {
  name: "Compact burst",
  desc: "One flash and a handful of drifting sparks for small world sprites.",
  tags: ["burst", "cast", "one-shot"],
  size: [64, 66],
  origin: [32, 58],
  duration: 1.35,
  loop: false,
  fps: 24,
  bg: "ground",
  options: { palette: ["#422923", "#c99039", "#ffdc82", "#fff2a9", "#ffffff"], seed: 3,
    radius: 13, height: 10, count: 5, ring: false },
};

export function create(o) {
  const colors = fit(o.palette, 5);
  const random = new Rng(o.seed);
  const stars = Array.from({ length: o.count }, (_, i) => ({
    angle: i * TAU / o.count + random.range(-0.24, 0.24),
    radius: o.radius * random.range(0.76, 1.1),
    life: random.range(0.48, 0.89),
    arm: i % 3 === 0 ? 2 : 1,
  }));
  let time = 0;
  return {
    update(delta) { time += delta; },
    draw(p) {
      const y = -o.height;
      const flash = clamp(1 - time / 0.17);
      if (flash > 0) {
        const radius = Math.max(2, o.radius * 0.29 * flash);
        p.circle(0, y, radius, colors[2]);
        sparkle(p, 0, y, radius + 1, colors[4], colors[3], flash * 0.45);
      }
      const ring = 1 - time / 0.35;
      if (o.ring && ring > 0) {
        const radius = o.radius * (0.22 + 0.6 * ease.outQuad(1 - ring));
        p.ring(0, y, radius, 1.5, colors[ring > 0.5 ? 3 : 2], ring);
      }
      for (const star of stars) {
        const age = (time - 0.025) / star.life;
        if (age <= 0 || age >= 1) continue;
        const distance = star.radius * ease.outCubic(age);
        const x = Math.cos(star.angle) * distance;
        const sy = Math.min(3, y + Math.sin(star.angle) * distance * 0.84 + age * age * 3);
        if (age < 0.65) sparkle(p, x, sy, star.arm, colors[3], colors[2], 0.2);
        else p.dot(x, sy, colors[2], (1 - age) / 0.35);
      }
    },
  };
}
