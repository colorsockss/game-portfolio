import { TAU, cycle, fit, hex } from "../../core/index.js";
import { flameBlade, hotFirst, LAYERS, noiseFor } from "../fire/_lib.js";

export const meta = {
  name: "Meteor flight",
  desc: "A cracked, iron-dark meteor flies nose first, trailing three tongues of white-hot flame and cooling sparks.",
  tags: ["projectile", "meteor", "fire", "loop"],
  size: [76, 40],
  origin: [55, 20],
  duration: 0.8,
  loop: true,
  fps: 25,
  bg: "dark",
  options: {
    palette: ["#381421", "#7e231e", "#c53a23", "#f7672b", "#ff9a41", "#ffce63", "#fff29c", "#fff7dc", "#ffffff"],
    rock: ["#211c28", "#393141", "#574552", "#79606a", "#a38279"],
    seed: 17,
  },
};

const DURATION = meta.duration;
const noise = noiseFor(DURATION);

export function draw(p, t, o) {
  const hot = hotFirst(fit(o.palette, 9));
  const rock = fit(o.rock, 5);
  const beat = t * TAU / DURATION;
  const y = Math.sin(beat) * 1.2;
  const turbulence = (speed, seed = 0, offset = 0) => noise(t, speed, seed + o.seed, offset);

  // 불꽃 세 갈래가 길이를 바꾸며 뒤쪽에 뜨거운 빛을 남긴다.
  for (const [length, width, offset] of [[39, 4, 0], [28, 6, -3], [24, 4, 4]]) {
    const curl = turbulence(6, length);
    flameBlade(p, -4, y + offset, -1, 0, length + 4 * curl, width,
      offset * 0.6 + 3 * curl, turbulence, length, hot, LAYERS, 0.6, 0.9);
  }

  cycle(t, DURATION, 12, o.seed, rng => rng.range(0.2, 0.5), (age, life, rng) => {
    const x = -8 - age * rng.range(45, 84);
    const drift = age * rng.range(-21, 21);
    const heat = 1 - age / life;
    p.line(x, y + drift, x + 2 * heat, y + drift, hot[heat > 0.65 ? 3 : 5], heat);
  });

  // 윤곽은 한 덩어리로 읽히고, 왼쪽 위 면과 두 갈래 금이 번갈아 빛난다.
  const surface = [[-9, y + 1], [-6, y - 7], [1, y - 9], [8, y - 5], [11, y + 1],
    [6, y + 7], [-2, y + 9], [-8, y + 6]];
  p.poly(surface, rock[0]);
  p.poly([[-7, y + 1], [-4, y - 6], [1, y - 8], [7, y - 4], [2, y], [-4, y + 4]], rock[3]);
  p.poly([[-4, y - 6], [1, y - 8], [4, y - 5], [1, y - 3], [-4, y - 3]], rock[4]);
  p.poly([[2, y], [7, y - 4], [10, y + 1], [5, y + 6], [-1, y + 8], [-4, y + 4]], rock[2]);
  p.poly([[2, y], [5, y + 1], [5, y + 6], [-1, y + 8], [-2, y + 5]], rock[1]);
  const crack = turbulence(5, 11) > -0.08 ? hot[3] : hot[5];
  p.line(-8, y + 1, -2, y - 1, crack);
  p.line(-2, y - 1, 1, y + 2, crack);
  p.line(1, y + 2, 7, y + 1, crack);
  p.line(-2, y - 1, 0, y - 5, hex("#bf5432"));
  p.glow(-5, y, 13, hot[4], 0.38);
}
