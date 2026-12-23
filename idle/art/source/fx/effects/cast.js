import { around, at, chunk, cross, disk, flat, merge, move, plus, ring, splinter, star, still } from "./_flat.js";

const UP = -Math.PI / 2;

const flame = (r, height) => merge(disk(r * 0.6, 0.6), ...[-0.7, 0, 0.7].map(lean => splinter(UP + lean, 0, height * (lean ? 0.75 : 1), r * 0.42)));
const paw = r => merge(
  move(disk(r * 0.55, 0.5), 0, r * 0.35),
  at(disk(r * 0.26, 0.6), [[-r * 0.8, -r * 0.1], [-r * 0.3, -r * 0.7], [r * 0.3, -r * 0.7], [r * 0.8, -r * 0.1]]),
);

// 스킬마다 손끝에 뜨는 모양. 앞의 두 프레임은 모이고 뒤의 두 프레임은 흩어진다.
const KINDS = {
  // 화염구: 손끝에서 불꽃이 솟고 불씨가 떠오른다
  flame: r => [
    disk(r * 0.4, 0.8),
    flame(r * 0.9, r * 1.1),
    flame(r, r * 1.7),
    merge(...[[-0.7, -0.5], [0, -1.5], [0.7, -0.8]].map(([x, y]) => move(splinter(UP, -r * 0.3, r * 0.6, r * 0.3), x * r, y * r))),
    at(plus(1), [[-r * 0.8, -r * 1.1], [r * 0.1, -r * 2], [r * 0.8, -r * 1.4]]),
    at(chunk(1), [[-r, -r * 1.6], [r * 0.1, -r * 2.5], [r, -r * 1.9]]),
  ],
  // 독: 크기가 다른 방울이 부풀다 터진다
  bubbles: r => [
    disk(r * 0.4, 0.6),
    merge(disk(r * 0.7, 0.4), at(disk(r * 0.35), [[-r * 0.8, -r * 0.6]])),
    merge(disk(r * 0.85, 0.35), at(disk(r * 0.4), [[-r, -r * 0.8], [r * 0.8, -r * 1.1]])),
    merge(ring(r, 2.2, { pieces: 5, gap: 0.35 }), at(disk(r * 0.35), [[-r, -r * 1.3], [r * 0.7, -r * 1.7]])),
    at(chunk(2), [[-r * 1.1, -r * 1.6], [r * 0.6, -r * 2], [r, 0], [-r, r * 0.3]]),
    at(chunk(1), [[-r * 1.1, -r * 2], [r * 0.6, -r * 2.4], [r * 1.2, r * 0.5], [-r * 1.2, r * 0.8]]),
  ],
  // 운석: 둘레의 빛이 손끝으로 빨려들어 별로 터진다
  gather: r => [
    around(chunk(2), 6, r * 1.5, 0.3),
    merge(disk(r * 0.3, 0.8), around(plus(1), 6, r * 1.05, 0.7)),
    disk(r * 0.65, 0.65),
    star(4, r * 1.5, r * 0.38),
    merge(star(4, r * 1.3, r * 0.2, 0.4), around(chunk(1), 4, r * 1.1, Math.PI / 4)),
    around(chunk(1), 4, r * 1.6, Math.PI / 4),
  ],
  // 치유: 십자가 커지고 작은 십자들이 떠오른다
  cross: r => [
    disk(r * 0.4, 0.8),
    cross(Math.round(r * 0.6), 1),
    cross(Math.round(r * 0.95), Math.round(r * 0.25)),
    merge(cross(Math.round(r * 0.6), 1), around(chunk(1), 6, r * 1.15, 0.5)),
    at(plus(1), [[-r * 0.9, -r * 0.6], [0, -r * 1.2], [r * 0.9, -r * 0.8]]),
    at(chunk(1), [[-r * 0.9, -r * 1.2], [0, -r * 1.8], [r * 0.9, -r * 1.4]]),
  ],
  // 늑대 소환: 발자국이 찍힌다
  paw: r => [
    disk(r * 0.4, 0.8),
    paw(r * 0.8),
    paw(r * 1.15),
    paw(r * 1.15),
    around(plus(1), 5, r, UP),
    around(chunk(1), 5, r * 1.3, UP),
  ],
};

export const { meta, draw } = flat({
  name: "Flat cast", desc: "A sign at the caster's hand, one per kind: flame, bubbles, gather, cross or paw.", tags: ["cast", "one-shot"],
  fps: 15, options: { ramp: "fire", kind: "flame", radius: 6 },
}, ({ ramp, kind, radius }) => KINDS[kind](radius).map(shape => still(shape, ramp)));
