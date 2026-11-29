import { TAU, fit } from "../../core/index.js";

export const meta = {
  name: "Compact rune circle",
  desc: "Six gem marks chase around a low elliptical seal.",
  tags: ["aura", "rune", "loop"],
  size: [48, 22],
  origin: [24, 11],
  duration: 4,
  loop: true,
  fps: 9,
  bg: "ground",
  options: { palette: ["#422923", "#c99039", "#ffdc82", "#fff2a9", "#ffffff"], seed: 8,
    radius: 15, count: 6 },
};

export function draw(p, time, o) {
  const colors = fit(o.palette, 5);
  const angle = TAU * time / meta.duration;
  const radius = o.radius;
  const height = radius * 0.29;
  p.ellipse(0, 0, radius, height, (_, side) => colors[Math.sin(side) < 0 ? 1 : 2]);
  p.ellipse(0, 0, radius - 1.3, height - 1.2, colors[0], 0.8);
  for (let i = 0; i < o.count; i++) {
    const mark = i * TAU / o.count + angle + (o.seed % 7) / 7;
    const x = Math.cos(mark) * (radius - 3);
    const y = Math.sin(mark) * (height - 1) - 0.5;
    p.line(x, y - 1, x, y + 1, colors[3]);
    p.line(x - 1, y, x + 1, y, colors[2]);
    p.px(x, y, colors[Math.sin(mark) > 0 ? 4 : 3]);
  }
}
