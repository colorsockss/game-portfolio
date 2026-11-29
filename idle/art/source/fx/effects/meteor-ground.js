import { Rng, ease, fit, hex } from "../../core/index.js";

export const meta = {
  name: "Meteor landing",
  desc: "A ground-level burst of flame, embers and small rising clumps of smoke.",
  tags: ["impact", "meteor", "one-shot"],
  size: [58, 49],
  origin: [29, 41],
  duration: 0.91,
  fps: 24,
  loop: false,
  bg: "ground",
  options: { palette: ["#411c28", "#d64427", "#f77538", "#ffb255", "#fff4d4"], seed: 9 },
};

export function create(o) {
  const colors = fit(o.palette, 5);
  const random = new Rng(o.seed);
  const smokeShade = hex("#342731");
  const smokeLight = hex("#6b4c49");
  const chunks = Array.from({ length: 7 }, (_, i) => ({
    x: (i - 3) * random.range(4.7, 6.7),
    height: random.range(8, 19),
    life: random.range(0.43, 0.69),
  }));
  return {
    draw(p, time) {
      // 날아가는 운석은 별도 클립이 그리므로 지면에서 바로 섬광이 터진다.
      if (time < 0.17) {
        const radius = 8 + Math.round(14 * ease.outQuad(time / 0.17));
        p.ellipse(0, 1, radius, 4, colors[2], distance => distance > 0.62 ? 1 : 0);
        const height = 13 - Math.round(7 * time / 0.17);
        p.poly([[-9, 0], [-5, -4], [-1, -height], [2, -7], [6, -9], [5, -2], [10, 0]],
          colors[1]);
        p.poly([[-6, 0], [-3, -3], [-1, 3 - height], [1, -4], [5, -5], [3, -1], [6, 0]],
          colors[time < 0.085 ? 4 : 3]);
      }
      for (const chunk of chunks) {
        const age = (time - 0.08) / chunk.life;
        if (age < 0 || age >= 1) continue;
        const x = Math.round(chunk.x * (0.45 + 0.55 * ease.outQuad(age)));
        const y = -Math.round(chunk.height * ease.outQuad(age));
        if (age < 0.42) {
          p.line(x, y, x - Math.sign(x) * 2, y + 2, colors[2]);
          p.px(x, y, colors[age < 0.2 ? 4 : 3]);
        } else {
          // 연기는 두 단으로 그리고 마지막에는 덩어리 크기를 줄여 보낸다.
          const radius = age < 0.68 ? 3 : age < 0.86 ? 2 : 1;
          p.ellipse(x, y, radius, radius * 0.8, smokeShade);
          p.line(x - radius + 1, y - 1, x, y - 1, smokeLight);
        }
      }
    },
  };
}
