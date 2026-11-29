import { TAU, fit } from "../../core/index.js";

export const meta = {
  name: "Compact bolt",
  desc: "A single outlined projectile with close, solid bands and a short pulse of trailing colour.",
  tags: ["projectile", "loop"],
  size: [34, 18],
  origin: [24, 9],
  duration: 0.6,
  fps: 25,
  loop: true,
  bg: "dark",
  options: {
    palette: ["#411c28", "#d64427", "#ff9149", "#ffca6b", "#fff4d4"],
    radius: 4, length: 16, seed: 5,
  },
};

export function draw(p, time, o) {
  const colors = fit(o.palette, 5);
  const phase = time * TAU / meta.duration;
  const tail = Math.round(o.length + 2 * Math.sin(phase + o.seed));
  const width = o.radius;
  // 짙은 외곽 안에 발사체 몸과 두 가지 밝기의 꼬리를 겹쳐 그린다.
  p.poly([[-tail, 0], [-8, -2], [-3, -width], [2, -width], [width, -1],
    [width, 1], [1, width], [-4, width], [-8, 2]], colors[0]);
  p.poly([[-tail + 3, 0], [-7, -1], [-3, 1 - width], [2, 1 - width],
    [width - 1, 0], [1, width - 1], [-4, width - 1], [-7, 1]], colors[1]);
  p.poly([[-tail + 7, 0], [-4, -1], [-1, 2 - width], [2, 2 - width],
    [width - 1, 0], [1, width - 2], [-4, 1]], colors[2]);
  p.line(-2, -1, 1, -1, colors[4]);
  p.line(-1, 0, 2, 0, colors[3]);
}
