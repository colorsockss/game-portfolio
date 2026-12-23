import { SkillElement } from "@idle/data-schema";

/** 반복 클립, 배우 뒤에 둘지, 기준점. 생략하면 몸 중심이고 숫자는 머리에서 아래로 떨어진 거리(유닛)다. */
export type Aura = readonly [clip: string, behind: boolean, anchor?: "feet" | number];

/** Effects 테이블의 id로 반복 클립을 고른다. */
export const AURAS: Readonly<Partial<Record<number, Aura>>> = {
  4001: ["aura-poison", false],
  4002: ["aura-burn", false],
  4003: ["aura-stun", false, 0.09],
  4004: ["aura-slow", false, 0],
  4005: ["aura-attack", true, "feet"],
  4007: ["aura-regen", false, "feet"],
  4008: ["aura-shield", false],
  4009: ["aura-ward", true, "feet"],
  4010: ["aura-move-slow", true, "feet"],
};

export type CastEffect = "slash" | "claw" | "slam" | "frost-cast" | "roar" | "cast-wolf" | "cast-heal"
  | "cast-arrow" | "cast-fire" | "cast-poison" | "cast-meteor";

export const CASTS: Readonly<Partial<Record<number, CastEffect>>> = {
  1001: "slash",
  1002: "claw",
  1006: "cast-heal",
  1007: "slam",
  1008: "frost-cast",
  1010: "roar",
  1011: "cast-wolf",
};

/** 영웅의 기본 공격. 검으로 찌르므로 베기 대신 찌르기 섬광(cast-arrow)을 칼끝에 낸다. */
export const HERO_STRIKE: CastEffect = "cast-arrow";

/** 발사체가 있는 스킬은 Projectiles.clip으로 시전 효과를 고른다. */
export const RELEASES: Readonly<Partial<Record<string, CastEffect>>> = {
  arrow: "cast-arrow",
  orb: "cast-fire",
  blob: "cast-poison",
  rock: "cast-meteor",
};

export type ImpactEffect = "hit" | "fire-impact" | "hit-ice" | "hit-poison" | "hit-holy" | "meteor-impact" | "crit";

export const IMPACTS: Readonly<Record<SkillElement, ImpactEffect>> = {
  [SkillElement.Physical]: "hit",
  [SkillElement.Fire]: "fire-impact",
  [SkillElement.Ice]: "hit-ice",
  [SkillElement.Poison]: "hit-poison",
  [SkillElement.Holy]: "hit-holy",
};

/** 닿은 프레임에서 멈추는 시간. 시뮬레이션 틱과 배우 선딜레이는 기존대로 흐른다. */
export const CRIT_FREEZE: Readonly<Partial<Record<CastEffect, number>>> = { slash: 0.14, [HERO_STRIKE]: 0.14, slam: 0.2 };

export type BannerEffect = "wave" | "boss-start" | "boss-win" | "boss-lose" | "clear";
export type ActorEffect = CastEffect | ImpactEffect | "heal" | "cleanse" | "shield-break"
  | "dot-burn" | "dot-poison" | "dot-heal" | "death" | "summon" | "summon-leave" | "revive" | "level";

/** 배우의 발사점(손, 찌르는 칼끝)에 놓는 시전 효과. */
export const LAUNCH_EFFECTS: ReadonlySet<ActorEffect> = new Set([
  "cast-wolf", "cast-heal", "cast-arrow", "cast-fire", "cast-poison", "cast-meteor",
]);

/** 배우의 앞 가장자리에서 시작하는 근접 공격 효과. */
export const FRONT_EFFECTS: ReadonlySet<ActorEffect> = new Set(["slash", "claw"]);

/** 지면을 기준으로 그린 공격 동작과 즉시 회복 효과. */
export const GROUND_ACTION_EFFECTS: ReadonlySet<ActorEffect> = new Set([
  "slam", "frost-cast", "roar", "heal",
]);
