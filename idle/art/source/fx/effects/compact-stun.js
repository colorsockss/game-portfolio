import { TAU, fit, sparkle } from "../../core/index.js";

export const meta = {
  name: "Compact stun",
  desc: "Three readable gold stars orbit the head.",
  tags: ["aura", "stun", "loop"],
  size: [40, 32],
  origin: [20, 16],
  duration: 2,
  loop: true,
  fps: 15,
  bg: "dark",
  options: { palette: ["#422923", "#c99039", "#ffdc82", "#fff2a9", "#ffffff"], seed: 2,
    radius: 10, count: 3 },
};

export function draw(p, time, o) {
  const colors = fit(o.palette, 5);
  const angle = TAU * time / meta.duration;
  const stars = Array.from({ length: o.count }, (_, i) => angle + i * TAU / o.count + o.seed);
  stars.sort((a, b) => Math.sin(a) - Math.sin(b));
  for (const star of stars) {
    const depth = Math.sin(star);
    const x = Math.cos(star) * o.radius;
    const y = depth * 4;
    if (depth < 0) {
      p.line(x - 1, y, x + 1, y, colors[1]);
      p.line(x, y - 1, x, y + 1, colors[2]);
      p.px(x, y, colors[3]);
    } else {
      sparkle(p, x, y, 2, colors[3], colors[2], 0.2);
    }
  }
}
