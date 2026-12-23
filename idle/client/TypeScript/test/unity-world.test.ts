import { HERO_ID } from "@idle/game-core";
import { afterEach, beforeEach, expect, test, vi } from "vitest";
import { createScope, type Scope } from "../src/application/scope.js";
import type { AssetHandle, ViewRoot } from "../src/presentation/ui/ports.js";
import { createResources } from "../src/presentation/ui/resources.js";
import type { BattleDirector, Direction } from "../src/presentation/world/battle-director.js";
import type { WorldBridge } from "../src/presentation/world/ports.js";
import { createWorld } from "../src/presentation/world/world.js";
import type { RefsSource } from "../src/unity/binding/refs.js";
import type { UnityAsset } from "../src/unity/resources.js";
import { battleView } from "../src/unity/views/battle.js";
import { createWorldBridge } from "../src/unity/world.js";

beforeEach(() => vi.useFakeTimers());
afterEach(() => vi.useRealTimers());

test("a world instance is made from the loaded asset's id and shown, hidden and destroyed through the facade", () => {
  const made: number[] = [];
  const calls: string[] = [];
  const refs = {} as unknown as ReturnType<Parameters<typeof createWorldBridge>[0]["Create"]>;
  const bridge = createWorldBridge({
    Create: assetId => (made.push(assetId), refs),
    SetActive: (view, active) => void calls.push(`active ${view === refs} ${active}`),
    Destroy: view => void calls.push(`destroy ${view === refs}`),
    Shake: (strength, seconds) => void calls.push(`shake ${strength} ${seconds}`),
    HitStop: seconds => void calls.push(`hitStop ${seconds}`),
  });
  const instance = bridge.create({ id: 9, release: () => {} } as UnityAsset);
  expect(made).toEqual([9]);
  expect(instance.root).toBe(refs as unknown as ViewRoot);
  instance.setActive(false);
  instance.setActive(true);
  instance.destroy();
  bridge.shake(0.1, 0.2);
  bridge.hitStop(0.05);
  expect(calls).toEqual(["active true false", "active true true", "destroy true", "shake 0.1 0.2", "hitStop 0.05"]);
});

const HERO = { clips: "hero", color: [1, 1, 1], size: 1 } as const;
const SLIME = { clips: "green_slime", color: [1, 1, 1], size: 0.45 } as const;
const BOSS = { clips: "boss", color: [0.9, 0.2, 0.2], size: 1.6 } as const;
// 화면은 영웅을 기준으로 그린다: 영웅은 늘 화면 x -2에 서고, 다른 배우는 영웅과의 거리만큼 떨어져 선다. 여기서는 영웅의
// 시뮬레이션 x도 -2라서 화면 x가 시뮬레이션 x와 같다. 적 1(x 1.2, HP 절반)과 적 2(x 2). 영웅은 actor1, 적은 actor2(0번 줄),
// actor3(1번 줄)이 된다. 대형에서 뒤에 선 적은 앞의 적보다 0.75씩 뒤로 물러 보인다.
const withEnemies: Direction = {
  type: "reset",
  stageId: 3001,
  background: "meadow",
  hero: { look: HERO, hpRatio: 1, down: false, x: -2 },
  enemies: [{ id: 1, look: SLIME, boss: false, hpRatio: 0.5, x: 1.2 }, { id: 2, look: SLIME, boss: false, hpRatio: 1, x: 2 }],
  summons: [],
  projectiles: [],
};
const WOLF = { clips: "summon", color: [0.8, 0.75, 0.6], size: 0.7 } as const;
const ARROW = { clip: "arrow", fromAbove: false } as const;

/**
 * 진짜 World 위의 전투 뷰. 엔진은 Battle/Actor에서 "actor1"…, Battle/DamageText에서 "text1"…, Battle/Projectile에서
 * "shot1"…, Battle/Stage에서 "stage1"을 만들고, 그 ActorView·FloatingText·ProjectileView·StageView와 인스턴스에 온 호출을
 * `log`에 "actor1.Hit(0.5)"처럼 남긴다. 배우의 EffectIcons는 "actor1fx"이고, 카메라의 흔들림과 히트스톱은 "world"다.
 * 시계와 연출자(BattleDirector)가 내는 지시는 테스트가 정하고, `frame()`이 한 프레임을 돌린다.
 */
function setUp(onActivate?: (name: string, scope: Scope) => void, enemyOffset = 0) {
  const log: string[] = [];
  const formations: string[] = [];
  const counts = new Map<string, number>();
  const objects = new Map<string, { activeSelf: boolean }>();
  const recorder = (name: string) =>
    // then이 없어야 await가 이것을 프로미스로 보지 않는다.
    new Proxy({}, {
      get: (_, method) => {
        if (method === "then") return undefined;
        if (method === Symbol.toPrimitive) return () => name;
        if (method === "gameObject") return objects.get(name);
        if (method === "SetFormation") return (hero: object, behind: boolean, laneY: number) => {
          formations.push(`${name}.SetFormation(${hero}, ${behind}, ${laneY})`);
          return behind ? -1.25 : enemyOffset;
        };
        return (...args: unknown[]) => void log.push(`${name}.${String(method)}(${args.join(", ")})`);
      },
    });
  const bridge: WorldBridge = {
    create(prefab) {
      const key = (prefab as unknown as { key: string }).key;
      const kinds: Record<string, [string, string[]]> = { "Battle/Actor": ["actor", ["actor", "effects"]], "Battle/Projectile": ["shot", ["projectile"]], "Battle/Stage": ["stage", ["stage"]] };
      const [kind, entries] = kinds[key] ?? ["text", ["text"]];
      const name = `${kind}${counts.set(kind, (counts.get(kind) ?? 0) + 1).get(kind)}`;
      const gameObject = { activeSelf: true };
      objects.set(name, gameObject);
      const views = new Map(entries.map((entry, i) => [entry, recorder(i === 0 ? name : `${name}fx`)]));
      const refs: Pick<RefsSource, "GetKind" | "GetObject"> = { GetKind: entry => (views.has(entry) ? 0 : -1), GetObject: entry => views.get(entry)! };
      const instance = recorder(name) as { setActive(active: boolean): void; destroy(): void };
      return {
        root: refs as unknown as ViewRoot,
        setActive(active) {
          gameObject.activeSelf = active;
          instance.setActive(active);
          if (active) onActivate?.(name, scope);
        },
        destroy: () => instance.destroy(),
      };
    },
    shake: (strength, seconds) => void log.push(`world.shake(${strength}, ${seconds})`),
    hitStop: seconds => void log.push(`world.hitStop(${seconds})`),
  };
  const resources = createResources({ load: async key => ({ key, release: () => {} }) as AssetHandle });
  const world = createWorld({ bridge, resources });

  const pending: Direction[][] = [];
  let frames = 0;
  const director: BattleDirector = { frame: () => (frames++, pending.shift() ?? []) };
  const clock = { now: 0 };
  const scope = createScope();
  battleView.bind(scope, world, director, () => clock.now);
  return {
    log, scope, clock, formations,
    finishText(name: string) { objects.get(name)!.activeSelf = false; },
    frames: () => frames,
    async frame(...directions: Direction[]) {
      pending.push(directions);
      await vi.advanceTimersByTimeAsync(1);
    },
  };
}

test("a reset stands the hero and the enemies at their x, the enemies in lanes in order, and a later reset clears the enemies", async () => {
  const t = setUp();
  await t.frame(withEnemies);
  const [r, g, b] = HERO.color;
  // 영웅 편은 오른쪽(1), 적은 왼쪽(-1)을 본다.
  expect(t.log).toEqual([
    "actor1.setActive(true)", "stage1.Show(meadow)", `actor1.Setup(hero, ${r}, ${g}, ${b}, 1, 1, 1)`, "actor1.Place(-2, 0)", "actor1.Revive(1)",
    "actor2.setActive(true)", "actor2.Setup(green_slime, 1, 1, 1, 0.45, 1, -1)", "actor2.Place(1.2, 0)", "actor2.Revive(0.5)",
    "actor3.setActive(true)", "actor3.Setup(green_slime, 1, 1, 1, 0.45, 1, -1)", "actor3.Place(2.75, -0.1)", "actor3.Revive(1)",
  ]);

  t.log.length = 0;
  await t.frame({ type: "reset", stageId: 3006, background: "lava", hero: { look: HERO, hpRatio: 0, down: true, x: -2 }, enemies: [], summons: [], projectiles: [] });
  // 세운 영웅은 다시 세우지 않는다. 쓰러졌으면 쓰러뜨리고, 사라진 적은 흐려지며 물러나 0.3초 뒤에 풀로 돌아간다.
  expect(t.log).toEqual(["stage1.Show(lava)", "actor1.Die()", "actor2.Leave()", "actor3.Leave()"]);
  t.log.length = 0;
  t.clock.now += 300;
  await t.frame();
  expect(t.log).toEqual(["actor2.setActive(false)", "actor3.setActive(false)"]);
});

test("enemies further back stand lower to be drawn in front, and every ally lane is behind the hero", async () => {
  const t = setUp();
  await t.frame({
    ...withEnemies,
    enemies: Array.from({ length: 6 }, (_, i) => ({ id: i + 1, look: SLIME, boss: false, hpRatio: 1, x: 1 })),
    summons: Array.from({ length: 3 }, (_, i) => ({ id: i + 7, look: WOLF, ally: true, hpRatio: 1, x: -2 })),
  });
  expect(t.log.filter(call => call.includes(".Place("))).toEqual([
    "actor1.Place(-2, 0)", "actor2.Place(1, 0)", "actor3.Place(1.75, -0.1)", "actor4.Place(2.5, -0.2)",
    "actor5.Place(2.5, -0.2)", "actor6.Place(2.5, -0.2)", "actor7.Place(2.5, -0.2)",
    "actor8.Place(-3.25, 0.28)", "actor9.Place(-3.25, 0.33)", "actor10.Place(-3.25, 0.22)",
  ]);
});

test("enemies stopped at the same range stand one behind another, and a melee enemy takes the front", async () => {
  const t = setUp();
  const at = (id: number, x: number) => ({ id, look: SLIME, boss: false, hpRatio: 1, x });
  await t.frame({ ...withEnemies, enemies: [at(1, 1), at(2, 1), at(3, 1.2)] });
  t.log.length = 0;
  // 틱 차이만큼 앞선 것은 자리를 바꾸지 않는다.
  await t.frame({ type: "move", places: [{ id: 2, x: 0.8, moving: false }] });
  expect(t.log).toEqual(["actor3.MoveTo(1.55, -0.1, 0.1, false)"]);
  t.log.length = 0;
  await t.frame({ type: "move", places: [{ id: 3, x: -1, moving: false }] });
  expect(t.log.map(call => call.replace(/, [^,]+, [^,]+, true\)$/, ""))).toEqual(["actor2.MoveTo(1.75", "actor3.MoveTo(2.3", "actor4.MoveTo(-1"]);
});

test("large enemies keep their visual clearance through movement and reset", async () => {
  const t = setUp(undefined, 2.75);
  const dragon = { id: 1, look: BOSS, boss: true, hpRatio: 1, x: 2 };
  await t.frame({ ...withEnemies, enemies: [dragon] });
  expect(t.log).toContain("actor2.Place(2, 0)");
  await t.frame({ type: "move", places: [{ id: 1, x: -1, moving: true }] });
  expect(t.log).toContain("actor2.MoveTo(0.75, 0, 0.20833333333333334, true)");

  t.log.length = 0;
  await t.frame({ ...withEnemies, enemies: [{ ...dragon, x: -2 }] });
  expect(t.log.filter(call => call.includes("MoveTo"))).toEqual([]);
  expect(t.formations).toEqual(["actor2.SetFormation(actor1, false, 0)"]);
});

test("a later reset keeps the actors and shots still there, moving them to their x and setting their HP, and stands only new ones", async () => {
  const t = setUp();
  await t.frame({ ...withEnemies, projectiles: [{ id: 5, by: HERO_ID, targets: [1], look: ARROW, flightSeconds: 0.2 }] });
  t.log.length = 0;
  // 강화 뒤처럼 같은 장면이 이어진다: 적 1은 HP가 줄어 그 자리에 있고, 적 2는 사라졌고, 적 9가 새로 나왔다. 발사체 5는 날고 있다.
  await t.frame({
    type: "reset", stageId: 3001, background: "meadow", hero: { look: HERO, hpRatio: 0.8, down: false, x: -2 },
    enemies: [{ id: 1, look: SLIME, boss: false, hpRatio: 0.25, x: 1.2 }, { id: 9, look: SLIME, boss: false, hpRatio: 1, x: 3.5 }],
    summons: [], projectiles: [{ id: 5, by: HERO_ID, targets: [1], look: ARROW, flightSeconds: 0.1 }],
  });
  // 적 9는 물러나는 적 2(actor3)가 아직 풀에 돌아오지 않아 새 배우(actor4)에 선다.
  expect(t.log).toEqual([
    "stage1.Show(meadow)", "actor1.SetHp(0.8)", "actor3.Leave()", "actor2.SetHp(0.25)",
    "actor4.setActive(true)", "actor4.Setup(green_slime, 1, 1, 1, 0.45, 1, -1)", "actor4.Place(4.25, -0.1)", "actor4.Revive(1)",
  ]);
});

test.each([
  { stageId: 3002 },
  { stageId: 3001, fresh: true as const },
])("a reset for a new battle replaces actors and flights whose ids were reused (%j)", async next => {
  const t = setUp();
  const flight = { id: 5, by: HERO_ID, targets: [1], look: ARROW, flightSeconds: 0.2 };
  await t.frame({ ...withEnemies, projectiles: [flight] });
  t.log.length = 0;
  await t.frame({
    ...withEnemies,
    ...next,
    enemies: [{ id: 1, look: BOSS, boss: true, hpRatio: 1, x: 3.5 }],
    projectiles: [{ ...flight, look: { clip: "orb", fromAbove: false } }],
  });
  expect(t.log).toEqual([
    "stage1.Show(meadow)", "actor1.SetHp(1)", "actor2.Leave()", "actor3.Leave()", "shot1.setActive(false)",
    "actor4.setActive(true)", "actor4.Setup(boss, 0.9, 0.2, 0.2, 1.6, 1, -1)", "actor4.Place(3.5, 0)",
    "actor4.Revive(1)", "shot1.setActive(true)", "shot1.Fly(orb, actor1, actor4, false, 0.2)",
  ]);
});

test("a reset with the hero walked ahead still stands it at -2 and the others by their distance from it", async () => {
  const t = setUp();
  await t.frame({ ...withEnemies, hero: { look: HERO, hpRatio: 1, down: false, x: 1 }, enemies: [{ id: 1, look: SLIME, boss: false, hpRatio: 1, x: 3 }] });
  expect(t.log.filter(call => call.includes(".Place("))).toEqual(["actor1.Place(-2, 0)", "actor2.Place(0, 0)"]);
});

test("an enemy that dies goes back to the pool 0.3 s later, the one behind steps forward, and the next one appears behind it", async () => {
  const t = setUp();
  await t.frame(withEnemies);
  t.log.length = 0;
  await t.frame({ type: "death", id: 1 });
  // 쓰러지기 직전 배우의 접지선에서 연기가 터지고, 뒤에 서 있던 적이 빈 앞자리로 걸어 나온다.
  expect(t.log).toEqual(["stage1.PlayActorEffect(death, actor2, true, true, false, true)", "actor2.Die()", "actor3.MoveTo(2, 0, 0.125, true)"]);
  t.clock.now += 299;
  await t.frame();
  expect(t.log).toHaveLength(3);
  t.clock.now += 1;
  await t.frame();
  expect(t.log.slice(3)).toEqual(["actor2.setActive(false)"]);

  t.log.length = 0;
  await t.frame({ type: "monsterAppear", id: 3, look: BOSS, boss: true, x: 3.5 });
  expect(t.log).toEqual(["actor2.setActive(true)", "actor2.Setup(boss, 0.9, 0.2, 0.2, 1.6, 1, -1)", "actor2.Place(4.25, -0.1)"]);
});

test("a retreat takes every enemy away", async () => {
  const t = setUp();
  await t.frame(withEnemies);
  t.log.length = 0;
  await t.frame({ type: "death", id: HERO_ID }, { type: "retreat" });
  expect(t.log).toEqual([
    "stage1.PlayActorEffect(death, actor1, true, false, false, false)", "actor1.Die()",
    "stage1.PlayActorEffect(summon-leave, actor2, true, true, false, true)", "actor2.Leave()",
    "stage1.PlayActorEffect(summon-leave, actor3, true, true, false, true)", "actor3.Leave()",
  ]);
  t.clock.now += 300;
  await t.frame({ type: "monsterAppear", id: 3, look: SLIME, boss: false, x: 3.5 });
  expect(t.log.slice(6)).toEqual([
    "actor2.setActive(false)", "actor3.setActive(false)",
    "actor2.setActive(true)", "actor2.Setup(green_slime, 1, 1, 1, 0.45, 1, -1)", "actor2.Place(3.5, 0)",
  ]);
});

test("attacks play their clip timed to the impact, the hero falls and gets back up", async () => {
  const t = setUp();
  await t.frame(withEnemies);
  t.log.length = 0;
  await t.frame(
    { type: "attack", by: HERO_ID, clip: "cast", impactSeconds: 0.4 },
    { type: "attack", by: 2, clip: "attack", impactSeconds: 0 },
    { type: "death", id: HERO_ID },
    { type: "revive" },
  );
  expect(t.log).toEqual([
    "actor1.Attack(cast, 0.4)", "actor3.Attack(attack, 0)",
    "stage1.PlayActorEffect(death, actor1, true, false, false, false)", "actor1.Die()", "actor1.Revive(1)",
    "stage1.PlayActorEffect(revive, actor1, true, false, true, false)",
  ]);
});

test("a hit flashes the target with the selected clip and floats damage in white or crit gold", async () => {
  const t = setUp();
  await t.frame(withEnemies);
  t.log.length = 0;
  await t.frame({ type: "hit", by: HERO_ID, target: 1, hpRatio: 0.25, text: "12", crit: false, fx: "hit" }, { type: "hit", by: HERO_ID, target: 2, hpRatio: 0.5, text: "12", crit: false, fx: "fire-impact" });
  expect(t.log).toEqual([
    "actor2.Hit(0.25)", "stage1.PlayActorEffect(hit, actor2, false, false, false, true)", "text1.setActive(true)", "text1.ShowOnActor(12, 1, 1, 1, actor2, 0, true)",
    "actor3.Hit(0.5)", "stage1.PlayActorEffect(fire-impact, actor3, false, false, false, true)", "text2.setActive(true)", "text2.ShowOnActor(12, 1, 1, 1, actor3, 0, true)",
  ]);

  // 적이 때리면 오른쪽을 향한 원본을 뒤집는다.
  t.log.length = 0;
  t.clock.now += 400;
  await t.frame({ type: "hit", by: 1, target: HERO_ID, hpRatio: 0.9, text: "30!", crit: true, fx: "crit" });
  expect(t.log).toEqual(["actor1.Hit(0.9)", "stage1.PlayActorEffect(crit, actor1, false, true, false, false)", "text3.setActive(true)", "text3.ShowOnActor(30!, 1, 0.78, 0.25, actor1, 0, false)"]);

  t.log.length = 0;
  // 히트스톱이 있어 표시 시간이 800ms보다 길어지는 경우를 모사한다.
  t.clock.now += 1_000;
  await t.frame();
  expect(t.log).toEqual([]);
  t.finishText("text1");
  t.finishText("text2");
  await t.frame();
  expect(t.log).toEqual(["text1.setActive(false)", "text2.setActive(false)"]);
  t.finishText("text3");
  await t.frame();
  expect(t.log).toEqual(["text1.setActive(false)", "text2.setActive(false)", "text3.setActive(false)"]);
  t.log.length = 0;
  await t.frame({ type: "hit", by: HERO_ID, target: 1, hpRatio: 0.1, text: "5", crit: false, fx: "hit" });
  expect(t.log).toContain("text1.ShowOnActor(5, 1, 1, 1, actor2, 0, true)");
  // 없는 적을 맞힌 지시는 아무것도 하지 않는다.
  t.log.length = 0;
  await t.frame({ type: "hit", by: HERO_ID, target: 9, hpRatio: 0, text: "1", crit: false, fx: "hit" });
  expect(t.log).toEqual([]);
});

test("a lethal hit anchors the number to the back-lane target before that actor dies", async () => {
  const t = setUp();
  await t.frame(withEnemies);
  t.log.length = 0;
  await t.frame(
    { type: "hit", by: HERO_ID, target: 2, hpRatio: 0, text: "1.8K", crit: false, fx: "hit" },
    { type: "death", id: 2 },
  );
  expect(t.log).toEqual([
    "actor3.Hit(0)", "stage1.PlayActorEffect(hit, actor3, false, false, false, true)",
    "text1.setActive(true)", "text1.ShowOnActor(1.8K, 1, 1, 1, actor3, 0, true)",
    "stage1.PlayActorEffect(death, actor3, true, true, false, true)", "actor3.Die()",
  ]);
});

test("a meteor lands at the boss's feet while damage starts above its taller body", async () => {
  const t = setUp();
  await t.frame({ ...withEnemies, enemies: [{ id: 1, look: BOSS, boss: true, hpRatio: 1, x: 1.2 }] });
  t.log.length = 0;
  await t.frame({ type: "hit", by: HERO_ID, target: 1, hpRatio: 0.5, text: "30", crit: false, fx: "meteor-impact" });
  expect(t.log).toEqual([
    "actor2.Hit(0.5)", "stage1.PlayActorEffect(meteor-impact, actor2, true, false, false, true)",
    "text1.setActive(true)", "text1.ShowOnActor(30, 1, 1, 1, actor2, 0, true)",
  ]);
});

test("a banner floats in the middle above the fight", async () => {
  const t = setUp();
  await t.frame({ type: "banner", text: "보스 등장!", fx: "boss-start" });
  expect(t.log).toContain("text1.Show(보스 등장!, 1, 1, 1, 0, -0.55, false)");
});

test("banners in one frame float one after another instead of on top of each other", async () => {
  const t = setUp();
  await t.frame(
    { type: "banner", text: "보스 처치!", fx: "boss-win" }, { type: "banner", text: "화염 드래곤의 둥지 클리어", fx: "clear" }, { type: "banner", text: "웨이브 1/3", fx: "wave" },
  );
  const shown = () => t.log.filter(call => call.includes(".Show("));
  expect(shown()).toEqual(["text1.Show(보스 처치!, 1, 1, 1, 0, -0.55, false)"]);
  // 앞 글자가 사라지는 0.8초까지 다음 글자를 기다린다.
  t.clock.now += 799;
  await t.frame();
  expect(shown()).toHaveLength(1);
  t.clock.now += 1;
  await t.frame();
  expect(t.log.indexOf("text1.setActive(false)")).toBeLessThan(t.log.indexOf("text1.Show(화염 드래곤의 둥지 클리어, 1, 1, 1, 0, -0.55, false)"));
  expect(shown()).toEqual(["text1.Show(보스 처치!, 1, 1, 1, 0, -0.55, false)", "text1.Show(화염 드래곤의 둥지 클리어, 1, 1, 1, 0, -0.55, false)"]);
  t.clock.now += 800;
  await t.frame();
  // 첫 글자는 0.8초에 풀로 돌아와 다시 쓰인다.
  expect(shown()[2]).toBe("text1.Show(웨이브 1/3, 1, 1, 1, 0, -0.55, false)");
});

test("a late frame advances only one banner and gives it a full display interval", async () => {
  const t = setUp();
  await t.frame(
    { type: "banner", text: "1", fx: "boss-win" }, { type: "banner", text: "2", fx: "clear" }, { type: "banner", text: "3", fx: "wave" },
  );
  t.clock.now += 2400;
  await t.frame();
  expect(t.log.filter(call => call.startsWith("text1.Show("))).toHaveLength(2);
  t.clock.now += 799;
  await t.frame();
  expect(t.log.filter(call => call.startsWith("text1.Show("))).toHaveLength(2);
  t.clock.now += 1;
  await t.frame();
  expect(t.log).toContain("text1.Show(3, 1, 1, 1, 0, -0.55, false)");
});

test("a background direction changes the stage's picture", async () => {
  const t = setUp();
  await t.frame({ type: "background", stageId: 3002, background: "forest" });
  expect(t.log).toContain("stage1.Show(forest)");
});

test("a cover direction covers the stage in its color for a moment", async () => {
  const t = setUp();
  await t.frame({ type: "cover", color: [0.22, 0.02, 0.02] });
  expect(t.log).toContain("stage1.Cover(0.22, 0.02, 0.02)");
});

test("level-ups reuse their green hero label while the centered banner is still showing", async () => {
  const t = setUp();
  await t.frame(withEnemies, { type: "banner", text: "숲의 입구 클리어", fx: "clear" }, { type: "levelUp", text: "레벨 업! Lv.2" });
  await t.frame({ type: "levelUp", text: "레벨 업! Lv.3" });
  expect(t.log.filter(call => call.includes(".Show"))).toEqual([
    "stage1.Show(meadow)",
    "text1.ShowLevelUp(레벨 업! Lv.2, 0.4, 1, 0.5, actor1)",
    "text2.Show(숲의 입구 클리어, 1, 1, 1, 0, -0.55, false)",
    "text1.ShowLevelUp(레벨 업! Lv.3, 0.4, 1, 0.5, actor1)",
  ]);
});

test("closing the scope stops the frames and destroys every actor and text once", async () => {
  const t = setUp();
  await t.frame(withEnemies, { type: "hit", by: HERO_ID, target: 1, hpRatio: 0.5, text: "1", crit: false, fx: "hit" });
  const frames = t.frames();
  t.log.length = 0;
  t.scope.dispose();
  await t.frame();
  expect(t.frames()).toBe(frames);
  expect(t.log.sort()).toEqual(["actor1.destroy()", "actor2.destroy()", "actor3.destroy()", "stage1.destroy()", "text1.destroy()"]);
});

test("a hit skips showing text if its scope closes during activation", async () => {
  const t = setUp((name, scope) => {
    if (name === "text1") scope.dispose();
  });
  await t.frame(withEnemies, { type: "hit", by: HERO_ID, target: 1, hpRatio: 0.5, text: "1", crit: false, fx: "hit" });
  expect(t.log.filter(call => call.startsWith("text1."))).toEqual(["text1.setActive(true)", "text1.destroy()"]);
});

test("an allied summon stays behind the hero as it moves, takes hits there and fades out when it expires", async () => {
  const t = setUp();
  await t.frame(withEnemies);
  t.log.length = 0;
  await t.frame({ type: "summonAppear", id: 7, by: HERO_ID, look: WOLF, ally: true });
  expect(t.log).toEqual(["actor4.setActive(true)", "actor4.Setup(summon, 0.8, 0.75, 0.6, 0.7, 1, 1)", "actor4.Place(-3.25, 0.28)", "stage1.PlayActorEffect(summon, actor4, true, false, true, true)"]);
  expect(t.formations).toContain("actor4.SetFormation(actor1, true, 0.28)");
  await t.frame({ type: "move", places: [{ id: 7, x: 3, moving: true }] });
  expect(t.log).toContain("actor4.MoveTo(-3.25, 0.28, 0.1, true)");

  t.log.length = 0;
  await t.frame({ type: "hit", by: HERO_ID, target: 7, hpRatio: 0.5, text: "3", crit: false, fx: "hit" }, { type: "attack", by: 7, clip: "attack", impactSeconds: 0.2 });
  expect(t.log).toEqual([
    "actor4.Hit(0.5)", "stage1.PlayActorEffect(hit, actor4, false, false, false, true)", "text1.setActive(true)", "text1.ShowOnActor(3, 1, 1, 1, actor4, 0, true)",
    "actor4.Attack(attack, 0.2)",
  ]);

  // 만료는 흐려지며 물러나고, 적의 대형은 그대로다.
  t.log.length = 0;
  await t.frame({ type: "fx", target: 7, clip: "slash" });
  expect(t.log).toEqual(["stage1.PlayFrontEffect(slash, actor1, false, false)"]);

  t.log.length = 0;
  await t.frame({ type: "summonLeave", id: 7 });
  expect(t.log).toEqual(["stage1.PlayActorEffect(summon-leave, actor4, true, false, false, true)", "actor4.Leave()"]);
  t.clock.now += 300;
  await t.frame();
  expect(t.log.slice(-2)).toEqual(["actor4.Leave()", "actor4.setActive(false)"]);
});

test("a reset stands the summons and flies the projectiles still in flight", async () => {
  const t = setUp();
  await t.frame({
    ...withEnemies,
    summons: [{ id: 7, look: WOLF, ally: true, hpRatio: 0.5, x: -2 }, { id: 8, look: SLIME, ally: false, hpRatio: 1, x: 2.3 }],
    projectiles: [{ id: 5, by: HERO_ID, targets: [1], look: ARROW, flightSeconds: 0.2 }],
  });
  expect(t.log.slice(13)).toEqual([
    "actor4.setActive(true)", "actor4.Setup(summon, 0.8, 0.75, 0.6, 0.7, 1, 1)", "actor4.Place(-3.25, 0.28)", "actor4.Revive(0.5)",
    // 적이 부른 소환수는 적의 다음 줄에 선다.
    "actor5.setActive(true)", "actor5.Setup(green_slime, 1, 1, 1, 0.45, 1, -1)", "actor5.Place(3.8, -0.2)", "actor5.Revive(1)",
    "shot1.setActive(true)", "shot1.Fly(arrow, actor1, actor2, false, 0.2)",
  ]);
});

test("a projectile flies from its shooter to each target, lands at once or fizzles out before it goes back to the pool", async () => {
  const t = setUp();
  await t.frame(withEnemies);
  t.log.length = 0;
  await t.frame({ type: "launch", id: 9, by: HERO_ID, targets: [1, 2], look: { clip: "orb", fromAbove: false }, flightSeconds: 0.4 });
  expect(t.log).toEqual([
    "shot1.setActive(true)", "shot1.Fly(orb, actor1, actor2, false, 0.4)",
    "shot2.setActive(true)", "shot2.Fly(orb, actor1, actor3, false, 0.4)",
  ]);
  t.log.length = 0;
  await t.frame({ type: "projectileEnd", id: 9, landed: true });
  expect(t.log).toEqual(["shot1.setActive(false)", "shot2.setActive(false)"]);

  // 운석은 대상 위에서 떨어진다. 떨어지기 전에 사라지면 흐려진 뒤 0.15초에 풀로 돌아간다.
  t.log.length = 0;
  await t.frame({ type: "launch", id: 10, by: 1, targets: [HERO_ID], look: { clip: "rock", fromAbove: true }, flightSeconds: 1 });
  await t.frame({ type: "projectileEnd", id: 10, landed: false });
  expect(t.log).toEqual(["shot1.setActive(true)", "shot1.Fly(rock, actor2, actor1, true, 1)", "shot1.Fizzle()"]);
  t.clock.now += 149;
  await t.frame();
  expect(t.log).toHaveLength(3);
  t.clock.now += 1;
  await t.frame();
  expect(t.log.slice(3)).toEqual(["shot1.setActive(false)"]);
  // 화면에 없는 배우가 쏘거나 맞는 발사체는 보이지 않는다.
  t.log.length = 0;
  await t.frame(
    { type: "launch", id: 11, by: 99, targets: [1], look: ARROW, flightSeconds: 0.2 },
    { type: "launch", id: 12, by: HERO_ID, targets: [99], look: ARROW, flightSeconds: 0.2 },
  );
  expect(t.log).toEqual([]);
});

test("goblin arrows and magic use the same actor anchor path as the hero's shots", async () => {
  const t = setUp();
  await t.frame({
    ...withEnemies,
    enemies: withEnemies.enemies.map((enemy, i) => ({
      ...enemy, look: { ...enemy.look, clips: i === 0 ? "goblin_archer" : "goblin_shaman" },
    })),
  });
  t.log.length = 0;
  await t.frame(
    { type: "launch", id: 9, by: 1, targets: [HERO_ID], look: ARROW, flightSeconds: 0.2 },
    { type: "launch", id: 10, by: 2, targets: [HERO_ID], look: { clip: "orb", fromAbove: false }, flightSeconds: 0.3 },
  );
  expect(t.log.filter(call => call.includes(".Fly("))).toEqual([
    "shot1.Fly(arrow, actor2, actor1, false, 0.2)", "shot2.Fly(orb, actor3, actor1, false, 0.3)",
  ]);
});

test("cast uses the launch point, a slash the front edge, and shield break the body while the heal is grounded", async () => {
  const t = setUp();
  await t.frame(withEnemies);
  t.log.length = 0;
  await t.frame(
    { type: "fx", target: HERO_ID, clip: "cast-fire" },
    { type: "fx", target: 1, clip: "slash" },
    { type: "fx", target: 1, clip: "shield-break" },
    { type: "fx", target: HERO_ID, clip: "heal" },
  );
  expect(t.log).toEqual([
    "stage1.PlayLaunchEffect(cast-fire, actor1, false, false)",
    "stage1.PlayFrontEffect(slash, actor2, true, true)",
    "stage1.PlayActorEffect(shield-break, actor2, false, true, false, true)",
    "stage1.PlayActorEffect(heal, actor1, true, false, false, false)",
  ]);
});

test("effect icons go to the fighter's EffectIcons and a damage-over-time tick moves its bar and floats a small number", async () => {
  const t = setUp();
  await t.frame(withEnemies);
  t.log.length = 0;
  await t.frame(
    { type: "effects", target: 1, auras: [["aura-burn", false], ["aura-stun", false, 0.68]], effects: [{ icon: "effect_burn", color: [0.7, 0.35, 0.9], seconds: 3, total: 3 }, { icon: "", color: [1, 0.85, 0.2], seconds: 1, total: 1.5 }] },
    { type: "effects", target: HERO_ID, effects: [], auras: [["aura-regen", false, "feet"]] },
    { type: "effects", target: 99, effects: [], auras: [] },
  );
  expect(t.log).toEqual(["actor2fx.SetCount(2)", "actor2fx.Show(0, effect_burn, 0.7, 0.35, 0.9, 3, 3)", "actor2fx.Show(1, , 1, 0.85, 0.2, 1, 1.5)",
    "stage1.SetAura(aura-burn, actor2, true, false, false, -1)", "stage1.SetAura(aura-stun, actor2, true, false, false, 0.68)",
    "actor1fx.SetCount(0)", "stage1.SetAura(aura-regen, actor1, true, false, true, -1)"]);

  t.log.length = 0;
  await t.frame({ type: "dot", target: 1, text: "20", heal: false, hpRatio: 0.25, fx: "dot-burn" }, { type: "dot", target: HERO_ID, text: "+5", heal: true, hpRatio: 1, fx: "dot-heal" });
  expect(t.log).toEqual([
    "actor2.SetHp(0.25)", "stage1.PlayActorEffect(dot-burn, actor2, false, true, false, true)", "text1.setActive(true)", "text1.ShowOnActor(20, 0.82, 0.65, 1, actor2, 0.6, true)",
    "actor1.SetHp(1)", "stage1.PlayActorEffect(dot-heal, actor1, true, false, false, false)", "text2.setActive(true)", "text2.ShowOnActor(+5, 0.45, 1, 0.7, actor1, 0.6, false)",
  ]);
});

test("the hero walks in place while the stage scrolls by its step and the others shift back by it, a long jump walks, and hits float on the moving actor", async () => {
  const t = setUp();
  await t.frame(withEnemies);
  t.log.length = 0;
  await t.frame({ type: "move", places: [{ id: HERO_ID, x: -1.8, moving: true }, { id: 1, x: 1.1, moving: true }, { id: 99, x: 0, moving: true }] });
  // 영웅이 앞으로 걸은 만큼 배경이 흐르고, 걷지 않은 적 2도 화면에서 그만큼 뒤로 간다(걷지 않는 채로).
  const step = -1.8 - -2;
  expect(t.log).toEqual([
    "actor1.MoveTo(-2, 0, 0.1, true)", `stage1.Scroll(${step}, 0.1)`, `actor2.MoveTo(${1.1 - step}, 0, 0.1, true)`, `actor3.MoveTo(${2 - step + 0.75}, -0.1, 0.1, false)`,
  ]);
  // 한 번에 멀리 옮겨지면 거리 ÷ 6초 동안 걸어간다. 적 1을 앞질렀으므로 앞자리에 서고 적 1이 뒤로 물러난다.
  t.log.length = 0;
  await t.frame({ type: "move", places: [{ id: 2, x: -1, moving: false }] }, { type: "hit", by: HERO_ID, target: 2, hpRatio: 1, text: "1", crit: false, fx: "hit" });
  expect(t.log).toEqual([
    `actor2.MoveTo(${1.1 - step + 0.75}, -0.1, 0.125, true)`,
    `actor3.MoveTo(${-1 - step}, 0, ${Math.abs(-1 - step - (2 - step + 0.75)) / 6}, true)`, "actor3.Hit(1)", "stage1.PlayActorEffect(hit, actor3, false, false, false, true)",
    "text1.setActive(true)", "text1.ShowOnActor(1, 1, 1, 1, actor3, 0, true)",
  ]);
  t.log.length = 0;
  // 경계에서 영웅이 제자리로 돌아가는 것은 배경을 흘리지 않는다.
  t.log.length = 0;
  await t.frame({ type: "move", places: [{ id: HERO_ID, x: -2, moving: false }] });
  expect(t.log).toEqual(["actor1.MoveTo(-2, 0, 0.1, false)", "actor2.MoveTo(1.85, -0.1, 0.1, true)", "actor3.MoveTo(-1, 0, 0.1, false)"]);
});

test("a hit stop and a shake go to the world's camera", async () => {
  const t = setUp();
  await t.frame({ type: "hitStop", seconds: 0.05 }, { type: "shake", strength: 0.06, seconds: 0.12 });
  expect(t.log.filter(entry => entry.startsWith("world."))).toEqual(["world.hitStop(0.05)", "world.shake(0.06, 0.12)"]);
});

test("removing an aura stops its loop and a returning actor cannot inherit the old pool occupant's aura", async () => {
  const t = setUp();
  const shield = [ "aura-shield", false ] as const;
  const slow = [ "aura-slow", true, 0.44 ] as const;
  await t.frame(withEnemies, { type: "effects", target: 1, effects: [], auras: [shield, slow] });
  expect(t.log).toContain("stage1.SetAura(aura-shield, actor2, true, false, false, -1)");
  t.log.length = 0;
  await t.frame({ type: "effects", target: 1, effects: [], auras: [slow] });
  expect(t.log).toContain("stage1.SetAura(aura-shield, actor2, false, false, false, -1)");
  expect(t.log).toContain("stage1.SetAura(aura-slow, actor2, true, true, false, 0.44)");

  t.log.length = 0;
  await t.frame({ type: "death", id: 1 });
  expect(t.log).toEqual([
    "stage1.PlayActorEffect(death, actor2, true, true, false, true)",
    "stage1.SetAura(aura-slow, actor2, false, true, false, 0.44)",
    "actor2.Die()", "actor3.MoveTo(2, 0, 0.125, true)",
  ]);
  t.clock.now += 300;
  await t.frame({ type: "monsterAppear", id: 3, look: SLIME, boss: false, x: 3 });
  expect(t.log.filter(call => call.startsWith("stage1.SetAura"))).toHaveLength(1);
  expect(t.log).toContain("actor2.setActive(true)");
});
