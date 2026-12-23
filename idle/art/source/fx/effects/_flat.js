// 배우와 같은 그림체의 도형: 굵은 면을 여섯 색으로 칠하고, 바깥 한 칸을 진한 색으로 두르고, 그 둘레에 반투명한 빛을 번지게 한다.
// 도형은 "x,y" → 단계(1 그늘, 2 바탕, 3 흰 심)의 Map이고 (0, 0)이 기준점, 아래가 양수다.
// 프레임은 "x,y" → 색(빛은 [색, 불투명도])의 Map이며 뒤에 칠한 것이 위에 온다.

import { TAU, fit, mix } from "../../core/index.js";

// 테두리, 그늘, 바탕, 흰 심.
const RAMPS = {
  steel: ["#3a3f63", "#b98a4e", "#f6d77c", "#fff8e6"],
  gold: ["#8a4a22", "#f0a53a", "#f9d95c", "#fff8e0"],
  fire: ["#8c2338", "#e2514a", "#f79a3c", "#fff0b8"],
  ice: ["#27508f", "#58a6e2", "#a4e0f7", "#f7fdff"],
  mint: ["#1f6f69", "#4fc3a5", "#a5efd2", "#f7fff9"],
  poison: ["#2f6035", "#6db63f", "#b8e65a", "#f6ffd2"],
  heal: ["#2c6b3f", "#5fc65a", "#b4f07c", "#fbffe6"],
  pink: ["#6c2a72", "#c65bc0", "#f3a6e4", "#fff2fd"],
  rage: ["#7c1f33", "#e2514a", "#f8b04a", "#fff3c8"],
  blade: ["#7a4a5c", "#f2a35e", "#ffe6a8", "#ffffff"],
  smoke: ["#8b8098", "#c3b8c6", "#e6dfe4", "#ffffff"],
  earth: ["#4a2f33", "#a06a45", "#dba765", "#fff3d2"],
  stone: ["#2c2a45", "#6e6a86", "#a9a6bd", "#e9e7f0"],
};

// 빛나지 않는 것. 둘레에 빛을 두르지 않는다.
const DULL = new Set(["smoke", "earth", "stone"]);
// 빛이 번지는 거리(칸)와 그 칸의 불투명도.
const GLOW = [[2.3, 0.36], [3.3, 0.2], [4.4, 0.09]];

const round = value => Math.floor(value + 0.5);
const cells = shape => [...shape].map(([at, level]) => [...at.split(",").map(Number), level]);

/**
 * 프레임 목록으로 pixelfx 효과를 만든다.
 * info는 name, desc, tags, fps, loop, options(기본값)이고 frames(options)는 프레임의 배열이다.
 */
export function flat(info, frames) {
  const drawn = new Map();
  const of = options => {
    const key = JSON.stringify(options);
    if (!drawn.has(key)) drawn.set(key, frames(options));
    return drawn.get(key);
  };
  const { fps } = info;
  const meta = { size: [80, 72], origin: [40, 52], bg: "ground", loop: false, ...info, duration: of(info.options).length / fps };
  return {
    meta,
    draw(p, time, options) {
      const list = of(options);
      const index = Math.floor(time * fps + 0.001);
      const frame = list[meta.loop ? index % list.length : index];
      if (frame) for (const [x, y, color] of cells(frame)) Array.isArray(color) ? p.blend(x, y, ...color) : p.px(x, y, color);
    },
  };
}

/** 프레임의 빈 칸에 반투명한 색을 넣는다. 이미 더 진한 빛이 있으면 그대로 둔다. */
function veil(frame, at, color, alpha) {
  const now = frame.get(at);
  if (now === undefined || Array.isArray(now) && now[1] < alpha) frame.set(at, [color, alpha]);
}

/** 사방이 막힌 두꺼운 심에서만 빛이 번진다. 가는 조각과 부스러기까지 번지면 뒤의 배우가 뿌옇게 덮인다. */
function glow(frame, shape, color) {
  const lit = cells(shape).filter(([x, y, level]) => level > 1 && SIDES.every(([dx, dy]) => shape.has(`${x + dx},${y + dy}`)));
  const reach = Math.ceil(GLOW.at(-1)[0]);
  for (const [x, y] of lit) {
    for (let dy = -reach; dy <= reach; dy++) for (let dx = -reach; dx <= reach; dx++) {
      const step = GLOW.find(([far]) => Math.hypot(dx, dy) <= far);
      if (step) veil(frame, `${x + dx},${y + dy}`, color, step[1]);
    }
  }
}

/** 바닥에서 솟는 반투명한 빛기둥. 가운데와 아래가 진하고 위로 갈수록 옅다. 도형을 칠한 뒤에 넣어야 도형 뒤로 비친다. */
export function pillar(frame, ramp, half, height, alpha) {
  const colors = fit(RAMPS[ramp], 4);
  for (let y = 0; y < height; y++) for (let x = -half; x <= half; x++) {
    const inner = Math.abs(x) <= half * 0.5;
    veil(frame, `${x},${-y}`, colors[inner ? 2 : 1], alpha * (inner ? 0.8 : 0.45) * (1 - Math.floor(y / height * 5) / 5));
  }
  return frame;
}

const SIDES = [[1, 0], [-1, 0], [0, 1], [0, -1]];

/** 프레임에 도형을 칠한다. rim이면 바깥 한 칸을 테두리 색으로 두른다. 흰 심 옆의 바탕은 밝은 중간색, 테두리 옆의 그늘은 어두운 중간색이다. */
export function paint(frame, shape, ramp, rim = true) {
  const colors = fit(RAMPS[ramp], 4);
  const light = mix(colors[2], colors[3], 0.55);
  const deep = mix(colors[1], colors[0], 0.4);
  if (!DULL.has(ramp)) glow(frame, shape, colors[2]);
  if (rim) {
    for (const [x, y] of cells(shape)) {
      for (const at of [`${x + 1},${y}`, `${x - 1},${y}`, `${x},${y + 1}`, `${x},${y - 1}`]) {
        if (!shape.has(at)) frame.set(at, colors[0]);
      }
    }
  }
  for (const [x, y, level] of cells(shape)) {
    const near = SIDES.map(([dx, dy]) => shape.get(`${x + dx},${y + dy}`));
    const color = level === 2 && near.includes(3) ? light : level === 1 && near.includes(undefined) && shape.size > 30 ? deep : colors[level];
    frame.set(`${x},${y}`, color);
  }
  return frame;
}

/** 도형 하나짜리 프레임. */
export const still = (shape, ramp, rim) => paint(new Map(), shape, ramp, rim);

/** [x, y, 단계] 목록으로 도형을 만든다. */
export const pixels = list => new Map(list.map(([x, y, level]) => [`${x},${y}`, level]));

/** 겹치면 밝은 쪽을 남긴다. */
export function merge(...shapes) {
  const out = new Map();
  for (const shape of shapes) for (const [at, level] of shape) out.set(at, Math.max(level, out.get(at) ?? 0));
  return out;
}

export const move = (shape, dx, dy) => pixels(cells(shape).map(([x, y, level]) => [x + round(dx), y + round(dy), level]));

/** 색까지 칠한 프레임을 옮긴다. */
export const shift = (frame, dx, dy) => (dx || dy ? new Map(cells(frame).map(([x, y, color]) => [`${x + dx},${y + dy}`, color])) : frame);

/** level(x, y)가 0보다 큰 칸을 모은다. */
export function area(box, level) {
  const out = new Map();
  for (let y = -box; y <= box; y++) {
    for (let x = -box; x <= box; x++) {
      const value = level(x, y);
      if (value > 0) out.set(`${x},${y}`, value);
    }
  }
  return out;
}

export const disk = (r, core = 0.45, light = 0.8) => area(Math.ceil(r), (x, y) => {
  const d = Math.hypot(x, y);
  return d > r ? 0 : d <= r * core ? 3 : d <= r * light ? 2 : 1;
});

/** 뾰족한 별. outer는 뾰족한 끝, inner는 오목한 곳까지의 거리다. */
export const star = (points, outer, inner, core = 0.45) => area(Math.ceil(outer), (x, y) => {
  const d = Math.hypot(x, y);
  const edge = inner + (outer - inner) * Math.abs(Math.cos(Math.atan2(y, x) * points / 2)) ** 5;
  return d > edge + 0.2 ? 0 : d <= Math.max(1, edge * core) ? 3 : d <= edge * 0.75 ? 2 : 1;
});

/** 가운데에서 angle 쪽으로 from부터 to까지 뻗는 뾰족한 조각. 한쪽 면이 밝다. */
export const splinter = (angle, from, to, width) => area(Math.ceil(to) + 1, (x, y) => {
  const along = (x * Math.cos(angle) + y * Math.sin(angle) - from) / (to - from);
  const side = y * Math.cos(angle) - x * Math.sin(angle);
  const half = width * Math.min(1, along * 3, (1 - along) * 1.6);
  return along < 0 || along > 1 || Math.abs(side) > half + 0.3 ? 0 : side < -half * 0.3 ? 3 : side < half * 0.5 ? 2 : 1;
});

/** 고리. pieces가 있으면 그 수로 끊고, squash로 바닥에 눕힌다. */
export const ring = (r, width, { pieces = 0, turn = 0, gap = 0.35, squash = 1 } = {}) => area(Math.ceil(r) + 1, (x, flatY) => {
  const y = flatY / squash;
  const d = Math.hypot(x, y);
  if (d > r + 0.3 || d <= r - width) return 0;
  if (pieces) {
    const part = (Math.atan2(y, x) - turn) / TAU * pieces;
    if (part - Math.floor(part) < gap) return 0;
  }
  return d > r - width * 0.4 ? 3 : d > r - width * 0.75 ? 2 : 1;
});

/** 더하기 표시. size는 팔 길이다. */
export function plus(size) {
  const list = [];
  for (let i = -size; i <= size; i++) {
    const level = Math.abs(i) === size && size > 1 ? 2 : 3;
    list.push([i, 0, level], [0, i, level]);
  }
  return pixels(list);
}

/** 굵은 십자. arm은 팔 길이, half는 팔 굵기의 절반이다. */
export const cross = (arm, half) => merge(...[0, 1, 2, 3].map(i => bar(arm, half, i % 2)));
function bar(arm, half, upright) {
  const list = [];
  for (let i = -arm; i <= arm; i++) for (let j = -half; j <= half; j++) list.push(upright ? [j, i] : [i, j]);
  return new Map(list.map(([x, y]) => [`${x},${y}`, Math.abs(x) + Math.abs(y) < arm * 0.6 ? 3 : 2]));
}

/** 떨어져 나온 네모 조각. */
export const chunk = size => area(size, (x, y) => (x < 0 || y < 0 || x >= size || y >= size ? 0 : x || y ? 2 : 3));

/** 같은 도형을 둘레에 늘어놓는다. */
export const around = (shape, count, radius, turn = 0, squash = 1) => merge(...Array.from({ length: count }, (_, i) => {
  const angle = turn + i * TAU / count;
  return move(shape, radius * Math.cos(angle), radius * Math.sin(angle) * squash);
}));

/** 같은 도형을 [x, y] 자리마다 놓는다. */
export const at = (shape, spots) => merge(...spots.map(([x, y]) => move(shape, x, y)));

/** [x, y, 반지름] 덩어리를 이은 구름. 덩어리마다가 아니라 구름 전체의 윗면을 밝히고 밑면을 어둡게 한다. */
export function puffs(circles) {
  const cloud = merge(...circles.map(([x, y, r]) => move(disk(r), x, y)));
  return pixels(cells(cloud).map(([x, y]) => [x, y, !cloud.has(`${x},${y + 2}`) ? 1 : !cloud.has(`${x},${y - 3}`) ? 3 : 2]));
}

/** 바닥(y = 0)에서 솟은 뾰족한 조각. 왼쪽 면이 밝다. */
export function spike(x, height, width, lean) {
  const list = [];
  for (let i = 0; i <= height; i++) {
    const half = width / 2 * (1 - i / (height + 0.5));
    const middle = x + lean * i;
    for (let px = Math.ceil(middle - half); px <= Math.floor(middle + half); px++) {
      list.push([px, -i, px < middle - half * 0.3 ? 3 : px <= middle + half * 0.35 ? 2 : 1]);
    }
  }
  return pixels(list);
}

/** spots([x, 시작 위상])에서 shape(나이 0~1)가 height만큼 떠오르기를 되풀이한다. */
export const rising = (ramp, shape, spots, height, base) => Array.from({ length: 8 }, (_, i) => {
  const frame = new Map();
  for (const [x, phase] of spots) {
    const age = (i / 8 + phase) % 1;
    paint(frame, move(shape(age), x, base - height * age), ramp);
  }
  return frame;
});
