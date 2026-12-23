import { TAU } from "../../core/index.js";
import { around, chunk, disk, flat, merge, move, paint, plus, ring, shift, splinter, star, still } from "./_flat.js";

const DIAGONAL = Math.PI / 4;
const UP = -Math.PI / 2;

const splinters = (count, turn, ...size) => merge(...Array.from({ length: count }, (_, i) => splinter(turn + i * TAU / count, ...size)));
const tongues = (r, height) => merge(disk(r * 0.75, 0.6), ...[-0.75, 0, 0.75].map(lean => splinter(UP + lean, 0, height * (lean ? 0.85 : 1), r * 0.45)));

// 속성(ramp)마다 터지는 모양. 없으면 네 갈래 별이다.
const KINDS = {
  // 얼음: 뾰족한 조각이 사방으로 튄다
  ice: r => [
    splinters(6, 0.3, 0, r * 1.2, r * 0.3),
    splinters(6, 0.3, r * 0.6, r * 1.6, r * 0.3),
    around(chunk(r > 4 ? 2 : 1), 6, r * 1.45, 0.3),
    move(around(chunk(1), 6, r * 1.6, 0.3), 0, 2),
  ],
  // 독: 방울이 퍼졌다가 흘러내린다
  poison: r => [
    merge(disk(r * 0.75, 0.4), around(disk(r * 0.32), 5, r * 0.95, 0.4)),
    merge(ring(r * 0.85, r * 0.45, { pieces: 5, turn: 0.4, gap: 0.3 }), around(disk(r * 0.32), 5, r * 1.3, 0.4)),
    move(around(chunk(r > 4 ? 2 : 1), 5, r * 1.3, 0.4), 0, 2),
    move(around(chunk(1), 5, r * 1.3, 0.4), 0, 5),
  ],
  // 불: 혀가 위로 치솟고 불씨가 떠오른다
  fire: r => [
    tongues(r, r * 1.2),
    tongues(r * 0.8, r * 1.9),
    merge(...[[-0.8, -0.6], [0.1, -1.7], [0.8, -0.9]].map(([x, y]) => move(splinter(UP, -r * 0.3, r * 0.6, r * 0.3), x * r, y * r))),
    merge(...[[-0.9, -1.5], [0.2, -2.4], [0.9, -1.8]].map(([x, y]) => move(chunk(1), x * r, y * r))),
  ],
  // 신성: 별과 함께 고리가 번진다
  gold: r => [
    star(4, r * 1.25, r * 0.42),
    merge(star(4, r * 1.4, r * 0.2, 0.4), ring(r * 0.95, 1.4)),
    ring(r * 1.25, 1.6, { pieces: 8, gap: 0.4 }),
    around(plus(1), 4, r * 1.3, DIAGONAL),
  ],
};

// 속성마다의 모양 뒤로 더 멀리 튀는 부스러기. 앞의 두 단계는 뾰족하고 뒤로 갈수록 작아진다
const debris = r => [
  splinters(4, DIAGONAL / 2, r * 0.7, r * 1.7, r * 0.2),
  splinters(4, DIAGONAL / 2, r * 1.3, r * 2, r * 0.16),
  around(chunk(1), 4, r * 1.95, DIAGONAL / 2),
  around(chunk(1), 4, r * 2.2, DIAGONAL / 2),
];

export const { meta, draw } = flat({
  name: "Flat impact", desc: "A flash that breaks by element: star, ice splinters, poison splash, fire tongues or a holy ring. drop lowers it.", tags: ["hit", "one-shot"],
  fps: 15, options: { ramp: "steel", radius: 5, drop: 0 },
}, ({ ramp, radius: r, drop }) => [
  still(star(8, r * 1.1, r * 0.6, 0.7), ramp),
  ...(KINDS[ramp]?.(r) ?? [
    star(4, r * 1.45, r * 0.6, 0.6),
    star(4, r * 1.6, r * 0.32, 0.45),
    around(chunk(r > 4 ? 2 : 1), 4, r, DIAGONAL),
    around(chunk(1), 4, r * 1.3, DIAGONAL),
  ]).map((shape, i) => paint(still(debris(r)[i], ramp), shape, ramp)),
].map(frame => shift(frame, 0, drop)));
