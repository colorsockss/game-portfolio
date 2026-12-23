import type { Scope } from "../../application/scope.js";
import { createPool, type Pool } from "../../presentation/pool.js";
import type { ViewRoot } from "../../presentation/ui/ports.js";
import { HERO_ID, TICK_MS } from "@idle/game-core";
import { type ActorLook, type BattleDirector, type Color, type Direction, type EffectIcon, type Flight } from "../../presentation/world/battle-director.js";
import { FRONT_EFFECTS, GROUND_ACTION_EFFECTS, LAUNCH_EFFECTS, type ActorEffect, type Aura } from "../../presentation/world/battle-effects.js";
import type { WorldInstance } from "../../presentation/world/ports.js";
import type { World, WorldView } from "../../presentation/world/world.js";
import type { ActorTarget, EffectIconsTarget, FloatingTextTarget, ProjectileTarget, StageTarget } from "../binding/components.js";
import { readRefs, ref, viewRefs } from "../binding/refs.js";
import { EVERY_FRAME } from "../frame.js";

// WorldRoot의 직교 카메라는 기준 화면에서 세로 반높이가 5유닛이고, CameraFraming이 전투 띠에 맞춰 배치한다.
// 영웅은 늘 HERO_X에 서고, 영웅이 걸은 만큼 배경이 흐른다. 적이 다가오면 실루엣 사이의 표시 거리를 확보한다.
/** 영웅이 서는 화면 x. 몬스터는 이보다 Constants의 spawnDistance만큼 앞(화면 오른쪽 밖)에 나온다. */
const HERO_X = -2;
/**
 * 대형에서 적은 앞의 적보다 x만큼 뒤, y만큼 아래에 선다. 아래가 앞에 그려지므로, 왼쪽을 보는 적의 얼굴이 앞에 선 큰 적에 가려지지
 * 않는다. ranks번째부터는 같은 자리다.
 */
const ENEMY_GAP = { x: 0.75, y: -0.1, ranks: 2 };
/** 뒤에 서던 적의 시뮬레이션 x가 이보다 더 앞서면 대형의 자리를 바꾼다. 틱 단위로 멈춰 생기는 차이로는 바꾸지 않는다. */
const OVERTAKE = 0.3;
/** 아군 소환수의 발은 영웅보다 4–6 월드 픽셀 뒤의 줄에 놓는다. */
const ALLY_LANES: readonly number[] = [0.28, 0.33, 0.22];
/** 한 move 지시로 옮겨 가는 시간: 시뮬레이션 한 틱. */
const STEP_SECONDS = TICK_MS / 1000;
/** 이보다 멀리 한 번에 옮겨지면(경계에서 제자리로 돌아감) 이 빠르기(유닛/초)로 걸어간다. */
const JUMP = { distance: 0.5, speed: 6 };
/** 가운데 배너의 월드 연출 기준점. 글자와 고리는 얼굴을 가리지 않게 발밑의 빈 땅에 띄운다. */
const BANNER = { x: 0, y: -0.55 };
/** 지속 피해·회복 숫자는 효과 칸을 가리지 않게 오른쪽으로 띄운다. */
const DOT_X = 0.6;
const WHITE: Color = [1, 1, 1];
const CRIT_COLOR: Color = [1, 0.78, 0.25];
const LEVEL_UP_COLOR: Color = [0.4, 1, 0.5];
const DOT_COLOR: Color = [0.82, 0.65, 1];
const HEAL_COLOR: Color = [0.45, 1, 0.7];
/** FloatingText가 떠오르며 사라지는 시간. 이만큼 지난 프레임에 풀로 돌려놓는다. */
const TEXT_MS = 800;
/** ActorView.Die가 작아지며 사라지는 시간. ActorView.Leave가 흐려지는 시간도 같다. */
const DIE_MS = 300;
/** ProjectileView.Fizzle이 작아지며 사라지는 시간. */
const FIZZLE_MS = 150;
const actorRefs = { actor: ref.object("PortfolioIdleRpg.Views.ActorView"), effects: ref.object("PortfolioIdleRpg.Views.EffectIcons") };
const textRefs = { text: ref.object("PortfolioIdleRpg.Views.FloatingText") };
const projectileRefs = { projectile: ref.object("PortfolioIdleRpg.Views.ProjectileView") };
const stageRefs = { stage: ref.object("PortfolioIdleRpg.Views.StageView") };

/** 배우 프리팹의 두 부품. */
interface ActorParts {
  readonly actor: ActorTarget;
  readonly effects: EffectIconsTarget;
}

interface Pooled<T> {
  readonly instance: WorldInstance;
  readonly view: T;
}

// 월드 인스턴스의 풀. spawn이 undefined이면 스코프가 닫힌 것이고, 풀이 그것을 보고 버린다.
function worldPool<T>(scope: Scope, world: World, key: string, read: (root: ViewRoot) => T): Pool<Pooled<T> | undefined> {
  return createPool<Pooled<T> | undefined>(scope, {
    async create() {
      const instance = await world.spawn(key, scope);
      return instance && !scope.disposed ? { instance, view: read(instance.root) } : undefined;
    },
    activate: (item, active) => item?.instance.setActive(active),
    destroy: item => item?.instance.destroy(),
  });
}

// 영웅 편은 오른쪽, 적은 왼쪽을 본다.
function setup(actor: ActorTarget, { clips, color: [r, g, b], size }: ActorLook, ally: boolean): void {
  actor.Setup(clips, r, g, b, size, 1, ally ? 1 : -1);
}

// 화면에서 distance만큼 옮겨 가는 시간: 한 틱, 그보다 멀면(프레임이 여러 틱을 건너뜀, 경계에서 제자리로 돌아감) 거리에 맞춰.
function stepSeconds(distance: number): number {
  return distance > JUMP.distance ? distance / JUMP.speed : STEP_SECONDS;
}

// 화면의 자리를 옮긴다. 한 틱보다 멀면 걸어서 간다.
function moveTo(actor: ActorTarget, from: number, x: number, y: number, moving: boolean): void {
  const distance = Math.abs(x - from);
  actor.MoveTo(x, y, stepSeconds(distance), moving || distance > JUMP.distance);
}

function showEffects(effects: EffectIconsTarget, icons: readonly EffectIcon[]): void {
  effects.SetCount(icons.length);
  icons.forEach(({ icon, color: [r, g, b], seconds, total }, i) => effects.Show(i, icon, r, g, b, seconds, total));
}

// 서 있는 적이나 소환수의 시뮬레이션 x와 화면 위치를 따로 보관한다.
interface Standing {
  readonly pooled: Pooled<ActorParts>;
  /** 아군 소환수의 줄. 적은 대형의 순서가 y를 정하므로 쓰지 않는다. */
  readonly lane: number;
  readonly ally: boolean;
  readonly formationOffset: number;
  x: number;
  screenX: number;
  y: number;
  moving: boolean;
}

/**
 * 메인 화면 뒤의 전투: 프레임마다 연출자를 진행하고 그 지시를 ActorView, FloatingText, ProjectileView, 무대(StageView의
 * 배경과 스프라이트 효과), 카메라(흔들림, 히트스톱) 호출로 옮긴다. 배우와 글자, 발사체는 풀에서 꺼내고 무대는 하나다. 꺼내기가 비동기라 지시는 한 줄로 차례차례 적용한다. 시각은 `now`(ms)로
 * 재므로 테스트가 바꿀 수 있다.
 */
export const battleView = {
  bind(scope: Scope, world: World, director: BattleDirector, now: () => number = () => Date.now()): void {
    const actors = worldPool(scope, world, "Battle/Actor", root => readRefs(viewRefs(root), actorRefs));
    const texts = worldPool(scope, world, "Battle/DamageText", root => readRefs(viewRefs(root), textRefs).text);
    const projectiles = worldPool(scope, world, "Battle/Projectile", root => readRefs(viewRefs(root), projectileRefs).projectile);
    const hero = actors.acquire();
    // 영웅의 시뮬레이션 x. 다른 배우의 화면 x는 이것을 기준으로 정한다.
    let heroX = 0;
    // 영웅을 세웠는지와 쓰러져 있는지. 이어지는 장면의 reset은 영웅을 다시 세우지 않는다.
    let heroStood = false;
    let heroDown = false;
    let stageId: number | undefined;
    // 적이 대형에 선 순서(앞이 먼저). 화면 자리만 정하고 시뮬레이션에는 영향을 주지 않는다.
    const line: Standing[] = [];
    const formationX = (standing: Pick<Standing, "x" | "ally" | "formationOffset">, rank: number) =>
      standing.ally ? HERO_X + standing.formationOffset
        : Math.max(standing.x - (heroX - HERO_X), HERO_X + standing.formationOffset) + Math.min(rank, ENEMY_GAP.ranks) * ENEMY_GAP.x;
    const formationY = ({ ally, lane }: Pick<Standing, "ally" | "lane">, rank: number) =>
      ally ? ALLY_LANES[lane] : Math.min(rank, ENEMY_GAP.ranks) * ENEMY_GAP.y;

    // 앞지른 적의 순서를 바꾸고 모두를 화면 자리로 옮긴다. `placed`는 화면 자리가 그대로여도 옮길 배우다.
    function arrange(placed: ReadonlySet<number> = new Set()): void {
      for (let i = 1; i < line.length; i++) {
        for (let j = i; j > 0 && line[j].x < line[j - 1].x - OVERTAKE; j--) [line[j - 1], line[j]] = [line[j], line[j - 1]];
      }
      for (const [id, standing] of [...enemies, ...allies]) {
        const { screenX: from, y } = standing;
        const rank = line.indexOf(standing);
        standing.screenX = formationX(standing, rank);
        standing.y = formationY(standing, rank);
        if (placed.has(id) || standing.screenX !== from || standing.y !== y)
          moveTo(standing.pooled.view.actor, from, standing.screenX, standing.y, standing.moving);
      }
    }
    const stage = world.spawn("Battle/Stage", scope).then(instance =>
      instance && !scope.disposed ? readRefs(viewRefs(instance.root), stageRefs).stage : undefined);

    // id 순서(나온 순서)라서 앞의 것이 앞 자리에 선다. 적이 부른 소환수도 적 대형에 선다.
    const enemies = new Map<number, Standing>();
    // 영웅 편 소환수.
    const allies = new Map<number, Standing>();
    // 날고 있는 발사체(발사체 id마다 대상 수만큼).
    const flights = new Map<number, Pooled<ProjectileTarget>[]>();
    // 정한 시각이 지난 프레임에 풀로 돌려놓을 것.
    let returns: { readonly at: number; readonly release: () => void }[] = [];
    // 전투 숫자는 히트스톱 동안 멈추므로 C# 애니메이션이 끝난 뒤에만 풀로 돌려놓는다.
    const combatTexts = new Set<Pooled<FloatingTextTarget>>();
    // 배너는 실제 표시 시각부터 한 칸을 쓰며, 레벨업은 다른 인스턴스에서 최신 문구를 보여 준다.
    const banners: Extract<Direction, { type: "banner" }>[] = [];
    let bannerFree = 0;
    let levelText: Awaited<ReturnType<typeof texts.acquire>>;
    // 같은 배우에서 재적용된 반복 효과는 재생을 유지하고, 사라진 것만 거둔다.
    const activeAuras = new Map<ActorTarget, readonly Aura[]>();

    function syncAuras(
      stageView: StageTarget | undefined, actor: ActorTarget, next: readonly Aura[],
    ): void {
      const setAura = ([clip, behind, anchor]: Aura, active: boolean) =>
        stageView?.SetAura(clip, actor, active, behind, anchor === "feet", typeof anchor === "number" ? anchor : -1);
      for (const aura of activeAuras.get(actor) ?? []) {
        if (!next.some(([clip]) => clip === aura[0])) setAura(aura, false);
      }
      for (const aura of next) setAura(aura, true);
      if (next.length) activeAuras.set(actor, next);
      else activeAuras.delete(actor);
    }

    function later(ms: number, release: () => void): void {
      returns.push({ at: now() + ms, release });
    }

    // 전투 숫자는 배우를 따라간다.
    async function float(
      text: string, [r, g, b]: Color, actor: ActorTarget, sideOffset: number, grounded: boolean,
    ): Promise<void> {
      const item = await texts.acquire();
      if (!item || scope.disposed) return;
      item.view.ShowOnActor(text, r, g, b, actor, sideOffset, grounded);
      combatTexts.add(item);
    }

    async function showNextBanner(): Promise<void> {
      const banner = banners[0];
      if (!banner || now() < bannerFree) return;
      banners.shift();
      const stageView = await stage;
      const item = await texts.acquire();
      if (!item || scope.disposed) return;
      const portal = banner.fx === "boss-start";
      stageView?.PlayBannerEffect(banner.fx, !portal, portal ? 0.5 : BANNER.y);
      item.view.Show(banner.text, ...WHITE, BANNER.x, BANNER.y, false);
      bannerFree = now() + TEXT_MS;
      returns.push({ at: bannerFree, release: () => texts.release(item) });
    }

    // 적은 대형의 맨 뒤에, 아군 소환수는 비어 있는 첫 줄에 세운다. 꺼내는 사이 스코프가 닫혔으면 undefined.
    async function stand(
      id: number, look: ActorLook, x: number, heroView: ActorTarget | undefined, ally = false,
    ): Promise<ActorTarget | undefined> {
      const pooled = await actors.acquire();
      if (!pooled || scope.disposed) return undefined;
      const side = ally ? allies : enemies;
      const taken = new Set([...side.values()].map(standing => standing.lane));
      let lane = 0;
      while (lane < ALLY_LANES.length && taken.has(lane)) lane++;
      if (lane === ALLY_LANES.length) lane = side.size % ALLY_LANES.length;
      const { actor } = pooled.view;
      setup(actor, look, ally);
      const y = formationY({ ally, lane }, line.length);
      const formationOffset = heroView ? actor.SetFormation(heroView, ally, y) : 0;
      const screenX = formationX({ x, ally, formationOffset }, line.length);
      const standing = { pooled, lane, ally, formationOffset, x, screenX, y, moving: false };
      side.set(id, standing);
      if (!ally) line.push(standing);
      actor.Place(screenX, y);
      return actor;
    }

    // 쓰러지거나(Die) 물러난(Leave) 적과 소환수는 0.3초 뒤 풀로 돌아간다.
    function remove(stageView: StageTarget | undefined, id: number, how: "Die" | "Leave"): void {
      const side = enemies.has(id) ? enemies : allies;
      const standing = side.get(id);
      if (!standing) return;
      side.delete(id);
      if (!standing.ally) line.splice(line.indexOf(standing), 1);
      const actor = standing.pooled.view.actor;
      syncAuras(stageView, actor, []);
      actor[how]();
      later(DIE_MS, () => actors.release(standing.pooled));
    }

    // 발사체를 대상마다 하나씩 쏜다. 쏜 배우나 대상이 화면에 없으면 그 발사체는 보이지 않는다.
    async function launch(
      { id, by, targets, look, flightSeconds }: Flight, actorOf: (id: number) => ActorTarget | undefined,
    ): Promise<void> {
      const caster = actorOf(by);
      if (!caster) return;
      for (const targetId of targets) {
        const target = actorOf(targetId);
        if (!target) continue;
        const pooled = await projectiles.acquire();
        if (!pooled || scope.disposed) return;
        pooled.view.Fly(look.clip, caster, target, look.fromAbove, flightSeconds);
        flights.set(id, [...(flights.get(id) ?? []), pooled]);
      }
    }

    function land(id: number, landed: boolean): void {
      const flying = flights.get(id) ?? [];
      flights.delete(id);
      for (const pooled of flying) {
        if (landed) {
          projectiles.release(pooled);
        } else {
          pooled.view.Fizzle();
          later(FIZZLE_MS, () => projectiles.release(pooled));
        }
      }
    }

    async function apply(direction: Direction): Promise<void> {
      const heroParts = (await hero)?.view;
      const heroView = heroParts?.actor;
      const stageView = await stage;
      if (scope.disposed) return;
      const partsOf = (id: number) => (id === HERO_ID ? heroParts : (enemies.get(id) ?? allies.get(id))?.pooled.view);
      const actorOf = (id: number) => partsOf(id)?.actor;
      const ally = (id: number) => id === HERO_ID || allies.has(id);
      const play = (clip: ActorEffect, id: number, { by = id, behind = false, atFeet = false } = {}) => {
        const actor = actorOf(id);
        if (actor) stageView?.PlayActorEffect(clip, actor, atFeet, !ally(by), behind, id !== HERO_ID);
      };
      switch (direction.type) {
        case "reset": {
          // 스테이지를 선택하거나 환생해 새 전투를 시작하면 번호를 다시 쓴다.
          const preserveInstances = (stageId === direction.stageId) && !direction.fresh;
          stageId = direction.stageId;
          if (!preserveInstances) banners.length = 0;
          stageView?.Show(direction.background);
          heroX = direction.hero.x;
          if (heroView) {
            if (!heroStood) {
              setup(heroView, direction.hero.look, true);
              heroView.Place(HERO_X, 0);
            }
            if (direction.hero.down) {
              if (!heroStood || !heroDown) {
                if (!heroStood) heroView.Revive(0);
                syncAuras(stageView, heroView, []);
                heroView.Die();
              }
            } else if (!heroStood || heroDown) {
              heroView.Revive(direction.hero.hpRatio);
            } else {
              heroView.SetHp(direction.hero.hpRatio);
            }
            heroStood = true;
            heroDown = direction.hero.down;
          }
          const staying = new Set([...direction.enemies, ...direction.summons].map(({ id }) => id));
          for (const side of [enemies, allies]) {
            for (const id of side.keys()) if (!preserveInstances || !staying.has(id)) remove(stageView, id, "Leave");
          }
          const flying = new Set(direction.projectiles.map(({ id }) => id));
          for (const [id, shots] of flights) {
            if (preserveInstances && flying.has(id)) continue;
            flights.delete(id);
            for (const pooled of shots) projectiles.release(pooled);
          }
          const places = [
            ...direction.enemies.map(enemy => ({ ...enemy, ally: false })),
            ...direction.summons,
          ];
          for (const { id, look, ally, hpRatio, x } of places) {
            const standing = (ally ? allies : enemies).get(id);
            if (standing === undefined) {
              const actor = await stand(id, look, x, heroView, ally);
              if (scope.disposed) return;
              actor?.Revive(hpRatio);
              continue;
            }
            const { actor } = standing.pooled.view;
            actor.SetHp(hpRatio);
            standing.x = x;
            standing.moving = false;
          }
          arrange();
          for (const flight of direction.projectiles) if (!flights.has(flight.id)) await launch(flight, actorOf);
          return;
        }
        case "monsterAppear":
          await stand(direction.id, direction.look, direction.x, heroView);
          return;
        case "summonAppear": {
          // 적 소환수의 시뮬레이션 시작 위치는 소환자의 자리다. 아군 소환수는 표시 대형의 뒷줄에 둔다.
          const by = direction.by === HERO_ID ? heroX : (enemies.get(direction.by) ?? allies.get(direction.by))?.x;
          const actor = await stand(direction.id, direction.look, by ?? heroX, heroView, direction.ally);
          if (actor && !scope.disposed) play("summon", direction.id, { by: direction.by, behind: true, atFeet: true });
          return;
        }
        case "summonLeave":
          play("summon-leave", direction.id, { atFeet: true });
          remove(stageView, direction.id, "Leave");
          arrange();
          return;
        case "move": {
          // 영웅은 제자리에서 걷고 배경이 걸은 만큼 흐르며, 다른 배우는 시뮬레이션의 자리가 그대로여도 화면에서 그만큼 뒤로
          // 간다. 경계에서 영웅이 0으로 돌아가는 것은 흐르지 않는다(그때는 적이 없다).
          const before = heroX;
          const places = new Map(direction.places.map(place => [place.id, place]));
          const heroPlace = places.get(HERO_ID);
          if (heroPlace) {
            heroX = heroPlace.x;
            heroView?.MoveTo(HERO_X, 0, STEP_SECONDS, heroPlace.moving);
            const walked = heroX - before;
            if (walked > 0) stageView?.Scroll(walked, stepSeconds(walked));
          }
          for (const [id, standing] of [...enemies, ...allies]) {
            const place = places.get(id);
            if (!place) continue;
            standing.x = place.x;
            standing.moving = place.moving;
          }
          arrange(new Set(places.keys()));
          return;
        }
        case "launch":
          await launch(direction, actorOf);
          return;
        case "projectileEnd":
          land(direction.id, direction.landed);
          return;
        case "effects": {
          const parts = partsOf(direction.target);
          if (parts) {
            showEffects(parts.effects, direction.effects);
            syncAuras(stageView, parts.actor, direction.auras);
          }
          return;
        }
        case "fx":
          if (LAUNCH_EFFECTS.has(direction.clip)) {
            const actor = actorOf(direction.target);
            if (actor) stageView?.PlayLaunchEffect(direction.clip, actor, !ally(direction.target), direction.target !== HERO_ID);
            return;
          }
          if (FRONT_EFFECTS.has(direction.clip)) {
            // 소환수는 영웅 뒤에 서므로 영웅을 덮지 않게 영웅의 앞에서 휘두른다.
            const friendly = ally(direction.target);
            const actor = actorOf(friendly ? HERO_ID : direction.target);
            if (actor) stageView?.PlayFrontEffect(direction.clip, actor, !friendly, !friendly);
            return;
          }
          play(direction.clip, direction.target, { atFeet: GROUND_ACTION_EFFECTS.has(direction.clip) });
          return;
        case "dot": {
          const actor = actorOf(direction.target);
          if (!actor) return;
          actor.SetHp(direction.hpRatio);
          if (direction.fx) play(direction.fx, direction.target, { atFeet: direction.heal });
          await float(direction.text, direction.heal ? HEAL_COLOR : DOT_COLOR, actor, DOT_X, direction.target !== HERO_ID);
          return;
        }
        case "attack":
          actorOf(direction.by)?.Attack(direction.clip, direction.impactSeconds);
          return;
        case "hit": {
          const actor = actorOf(direction.target);
          if (!actor) return;
          actor.Hit(direction.hpRatio);
          play(direction.fx, direction.target, { by: direction.by, atFeet: direction.fx === "meteor-impact" });
          const color = direction.crit ? CRIT_COLOR : WHITE;
          await float(direction.text, color, actor, 0, direction.target !== HERO_ID);
          return;
        }
        case "death":
          play("death", direction.id, { atFeet: true });
          if (direction.id === HERO_ID) {
            if (heroView) {
              syncAuras(stageView, heroView, []);
              heroView.Die();
            }
            heroDown = true;
          } else {
            remove(stageView, direction.id, "Die");
            arrange();
          }
          return;
        case "retreat":
          for (const id of enemies.keys()) {
            play("summon-leave", id, { atFeet: true });
            remove(stageView, id, "Leave");
          }
          return;
        case "revive":
          heroView?.Revive(1);
          if (heroDown) play("revive", HERO_ID, { behind: true, atFeet: true });
          heroDown = false;
          return;
        case "banner":
          banners.push(direction);
          return;
        case "background":
          stageId = direction.stageId;
          stageView?.Show(direction.background);
          return;
        case "cover": {
          const [r, g, b] = direction.color;
          stageView?.Cover(r, g, b);
          return;
        }
        case "levelUp":
          if (!heroView) return;
          play("level", HERO_ID, { behind: true, atFeet: true });
          levelText ??= await texts.acquire();
          if (!scope.disposed) levelText?.view.ShowLevelUp(direction.text, ...LEVEL_UP_COLOR, heroView);
          return;
        case "hitStop":
          world.hitStop(direction.seconds);
          return;
        case "shake":
          world.shake(direction.strength, direction.seconds);
          return;
      }
    }

    let applying = Promise.resolve();
    const timer = setInterval(() => {
      // 연출자는 그리기가 밀려도 프레임마다 진행한다(정산도 여기서 나간다).
      const directions = director.frame();
      applying = applying
        .then(async () => {
          // 닫힌 뒤에 남은 프레임은 이미 없앤 배우를 건드리지 않는다.
          if (scope.disposed) return;
          const time = now();
          const due = returns.filter(entry => entry.at <= time);
          returns = returns.filter(entry => entry.at > time);
          for (const entry of due) entry.release();
          for (const item of combatTexts) {
            if (item.view.gameObject.activeSelf) continue;
            combatTexts.delete(item);
            texts.release(item);
          }
          for (const direction of directions) await apply(direction);
          if (!scope.disposed) await showNextBanner();
        })
        .catch(error => {
          if (!scope.disposed) console.error("[battle] A direction failed:", error);
        });
    }, EVERY_FRAME);
    scope.add(() => {
      clearInterval(timer);
      combatTexts.clear();
    });
  },
} satisfies WorldView<BattleDirector>;
