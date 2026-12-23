import { existsSync, readFileSync } from "node:fs";
import { loadGameData } from "@idle/data-schema";
import { expect, test } from "vitest";
import { iconOf } from "../src/presentation/text.js";

const data = await loadGameData(table => readFileSync(new URL(`../../../shared/data-schema/data/${table}.bytes`, import.meta.url)));
const effectKeys = new Set([...data.effects.values()].map(effect => effect.nameKey));

// IconView는 없는 이름이면 숨기만 하고 EffectIcons는 색 사각형으로 보일 뿐이라, 테이블이 고른 아이콘에 그림이 있는지는 여기서 본다.
test("every icon belongs to an item, a skill or an effect and has its picture in the folder its screen reads", () => {
  const owners = new Set([...data.items.values(), ...data.skills.values(), ...data.effects.values()].map(row => row.nameKey));
  for (const { id, icon } of data.strings.values()) {
    if (icon === null) continue;
    expect(owners.has(id), id).toBe(true);
    const folder = effectKeys.has(id) ? "Battle/EffectIcons" : "UI/Sprites/Icons";
    expect(existsSync(new URL(`../../Assets/${folder}/${icon}.png`, import.meta.url)), `${id} ${icon}`).toBe(true);
  }
});

test("every item, every skill the hero can equip and every effect that lasts has an icon", () => {
  const skills = [...data.heroes.values()].flatMap(hero => hero.skillIds).map(id => data.skills.get(id));
  const effects = [...data.effects.values()].filter(effect => effect.durationSeconds > 0);
  for (const row of [...data.items.values(), ...skills, ...effects]) expect(iconOf(data.strings, row), row?.nameKey).not.toBe("");
});
