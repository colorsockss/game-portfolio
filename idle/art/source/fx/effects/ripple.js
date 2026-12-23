import { TAU } from "../../core/index.js";
import { around, chunk, flat, merge, move, plus, ring, splinter, still } from "./_flat.js";

const SQUASH = 0.24;

/** 고리 바깥으로 뻗는 빛살. 바닥에 눕도록 자리만 눌러 놓는다. */
const rays = (count, r, from, to) => merge(...Array.from({ length: count }, (_, i) => {
  const angle = i * TAU / count;
  const flatAngle = Math.atan2(Math.sin(angle) * 0.6, Math.cos(angle));
  return move(splinter(flatAngle, from, to, 1.6), r * Math.cos(angle), r * Math.sin(angle) * SQUASH);
}));

export const { meta, draw } = flat({
  name: "Flat ripple", desc: "A ring lying on the ground spreads behind the banner text, breaks and leaves sparks. rays adds beams around it, close runs it inward.", tags: ["ground", "banner", "one-shot"],
  fps: 15, size: [96, 72], origin: [48, 52], options: { ramp: "gold", radius: 24, rays: 0, close: false },
}, ({ ramp, radius: r, rays: count = 0, close = false }) => (close ? [
  ring(r, 3.5, { squash: SQUASH, pieces: 8, gap: 0.3 }),
  ring(r * 0.95, 5, { squash: SQUASH }),
  ring(r * 0.7, 6, { squash: SQUASH }),
  ring(r * 0.42, 6, { squash: SQUASH }),
  around(chunk(2), 6, r * 0.45, 0.4, SQUASH),
  around(chunk(1), 6, r * 0.7, 0.4, SQUASH),
] : [
  ring(r * 0.4, 5, { squash: SQUASH }),
  merge(ring(r * 0.7, 5, { squash: SQUASH }), rays(count, r * 0.7, 2, 7)),
  merge(ring(r * 0.9, 4.5, { squash: SQUASH }), rays(count, r * 0.9, 2, 11)),
  merge(ring(r, 3.5, { squash: SQUASH, pieces: 8, gap: 0.3 }), rays(count, r, 5, 12)),
  around(plus(1), 8, r * 1.05, 0.2, SQUASH),
  around(chunk(1), 8, r * 1.15, 0.2, SQUASH),
]).map(shape => still(shape, ramp)));
