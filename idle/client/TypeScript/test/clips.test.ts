import { existsSync, readFileSync } from "node:fs";
import { loadGameData } from "@idle/data-schema";
import { expect, test } from "vitest";

const data = await loadGameData(table => readFileSync(new URL(`../../../shared/data-schema/data/${table}.bytes`, import.meta.url)));
const clips = (name: string) => new URL(`../../Assets/Battle/Clips/${name}.asset`, import.meta.url);

// 배우와 발사체는 없는 클립 이름이면 그리지 못하므로, 테이블이 고른 묶음과 클립이 있는지는 여기서 본다.
test("every actor's clips and every projectile's clip exist in the battle clip assets", () => {
  const actors = [...data.heroes.values(), ...data.monsters.values(), ...data.summons.values()];
  for (const row of actors) {
    if (row.clips !== null) expect(existsSync(clips(row.clips)), `${row.id} ${row.clips}`).toBe(true);
  }
  const projectiles = readFileSync(clips("projectiles"), "utf8");
  for (const row of data.projectiles.values()) expect(projectiles, `${row.id} ${row.clip}`).toContain(`- Name: ${row.clip}\n`);
});

test("the packed effects preserve authored timing and pivots and include all projectile loops", () => {
  const folder = new URL("../../Assets/Battle/Fx/", import.meta.url);
  const atlas = JSON.parse(readFileSync(new URL("Atlas.json", folder), "utf8")) as {
    width: number;
    height: number;
    clips: {
      id: string;
      fps: number;
      loop: boolean;
      frames: { x: number; y: number; w: number; h: number; pivotX: number; pivotY: number }[];
    }[];
  };
  const png = readFileSync(new URL("Atlas.png", folder));
  expect([png.readUInt32BE(16), png.readUInt32BE(20)]).toEqual([atlas.width, atlas.height]);
  const definitions = JSON.parse(readFileSync(new URL("../../../art/source/fx/effects.json", import.meta.url), "utf8")) as { id: string; drop?: number }[];
  const drops = new Map(definitions.map(({ id, drop = 0 }) => [id, drop]));
  const packed = new Map(atlas.clips.map(clip => [clip.id, clip]));
  expect(packed.size).toBe(atlas.clips.length);
  for (const row of data.projectiles.values()) {
    expect(packed.get(row.clip), row.clip).toMatchObject({ loop: true });
  }
  for (const clip of atlas.clips) {
    const sheet = JSON.parse(readFileSync(new URL(`Sheets/${clip.id}.json`, folder), "utf8"));
    const info = sheet.meta.pixelfx;
    expect([clip.fps, clip.loop], clip.id).toEqual([info.fps, info.loop]);
    if (clip.loop) expect(clip.frames.length, clip.id).toBe(info.frames);
    expect(clip.frames.length, clip.id).toBeGreaterThan(1);
    for (const { x, y, w, h, pivotX, pivotY } of clip.frames) {
      // 잘라낸 칸은 제작 때의 피벗을 품는다. drop만큼 내린 피벗은 칸 밖일 수 있다.
      const authoredY = pivotY + drops.get(clip.id)!;
      if (x < 0 || y < 0 || x + w > atlas.width || y + h > atlas.height ||
          pivotX < 0 || pivotX >= w || !(authoredY >= 0 && authoredY < h)) {
        throw new Error(`Frame or pivot out of bounds in ${clip.id}`);
      }
    }
  }
});
