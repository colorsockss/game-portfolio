import { execFileSync } from "node:child_process";
import { cpSync, existsSync, mkdirSync, mkdtempSync, readFileSync, renameSync, rmSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { dirname, join, resolve } from "node:path";
import { fileURLToPath, pathToFileURL } from "node:url";

const revision = "5294518ce7c72e48b6100a744596e0acf57f2826";
const source = fileURLToPath(new URL(".", import.meta.url));
const target = resolve(source, "../../../client/Assets/Battle/Fx");
const [checkoutArg, reviewArg] = process.argv.slice(2);
if (!checkoutArg) throw new Error("Usage: node idle/art/source/fx/render.mjs <pixelfx checkout> [review directory]");
const checkout = resolve(checkoutArg);
const revisionAtCheckout = execFileSync("git", ["rev-parse", "HEAD"], { cwd: checkout, encoding: "utf8" }).trim();
if (revisionAtCheckout !== revision) throw new Error(`Expected pixelfx ${revision}, got ${revisionAtCheckout}`);
execFileSync("git", ["diff", "--quiet", "HEAD", "--", "src", "tools", "package.json"], { cwd: checkout });
const definitions = JSON.parse(readFileSync(join(source, "effects.json"), "utf8"));
const review = reviewArg && resolve(reviewArg);

const work = mkdtempSync(join(tmpdir(), "idle-pixelfx-"));
try {
  for (const file of ["src", "tools", "package.json"]) cpSync(join(checkout, file), join(work, file), { recursive: true });
  cpSync(join(source, "effects"), join(work, "src/fx/idle"), { recursive: true });
  const { encodePNG } = await import(pathToFileURL(join(work, "tools/lib/png.mjs")).href);
  const { loadEffect, renderFrames, contactSheet } = await import(pathToFileURL(join(work, "tools/lib/fxlib.mjs")).href);
  const clips = [];
  for (const { id, pixelfx, options } of definitions) {
    const effect = await loadEffect(pixelfx);
    const rendered = renderFrames(effect, { options });
    clips.push({ id, fps: rendered.fps, loop: effect.meta.loop, frames: cropFrames(id, rendered, effect.meta.origin) });
    if (review) {
      mkdirSync(review, { recursive: true });
      writeAtomic(join(review, `${id}.png`), contactSheet(effect, rendered, { max: 8, zoom: 4 }));
    }
  }

  execFileSync(process.execPath, ["tools/check.mjs", "idle"], { cwd: work, stdio: "inherit" });
  const atlas = pack(clips);
  writeAtomic(join(target, "Atlas.png"), encodePNG(atlas.width, atlas.height, atlas.pixels));
  writeAtomic(join(target, "Atlas.json"), JSON.stringify({
    width: atlas.width,
    height: atlas.height,
    clips: clips.map(({ id, fps, loop, frames }) => ({ id, fps, loop, frames: frames.map(({ rect }) => rect) })),
  }, null, 1) + "\n");
  console.log(`Exported ${clips.length} clips, ${clips.reduce((sum, clip) => sum + clip.frames.length, 0)} frames, one ${atlas.width}×${atlas.height} atlas.`);
} finally {
  rmSync(work, { recursive: true, force: true });
}

// 픽셀과 기준점을 그대로 두고 바깥의 투명 여백만 잘라낸다. 한 번 재생하는 효과의 빈 끝 프레임은 버린다.
function cropFrames(id, { w, h, frames }, [pivotX, pivotY]) {
  const cropped = [];
  for (const { clear } of frames) {
    const pixels = Buffer.from(clear.buffer, clear.byteOffset, clear.byteLength);
    let left = pivotX, right = pivotX, top = pivotY, bottom = pivotY, drawn = 0;
    for (let y = 0; y < h; y++) {
      for (let x = 0; x < w; x++) {
        if (pixels[(y * w + x) * 4 + 3] === 0) continue;
        drawn++;
        left = Math.min(left, x);
        right = Math.max(right, x);
        top = Math.min(top, y);
        bottom = Math.max(bottom, y);
      }
    }
    if (drawn === 0) continue;
    cropped.push({
      pixels, stride: w * 4, left, top,
      rect: { x: 0, y: 0, w: right - left + 1, h: bottom - top + 1, pivotX: pivotX - left, pivotY: pivotY - top },
    });
  }
  if (cropped.length < 2) throw new Error(`Effect ${id} has fewer than two frames`);
  return cropped;
}

// 같은 텍스처를 쓰도록 모든 프레임을 높은 것부터 빈 줄에 넣는다. 두 픽셀의 투명 여백을 각 프레임에 둔다.
function pack(clips) {
  const width = 512;
  const padding = 2;
  const frames = clips.flatMap(clip => clip.frames).sort((a, b) => b.rect.h - a.rect.h || b.rect.w - a.rect.w);
  const shelves = [];
  let used = padding;
  for (const { rect } of frames) {
    let shelf = shelves.find(row => row.x + rect.w + padding <= width && row.h >= rect.h);
    if (!shelf) {
      shelf = { x: padding, y: used, h: rect.h };
      shelves.push(shelf);
      used += rect.h + padding;
    }
    rect.x = shelf.x;
    rect.y = shelf.y;
    shelf.x += rect.w + padding;
  }
  const height = 2 ** Math.ceil(Math.log2(used));
  if (height > 4096) throw new Error(`Battle FX atlas is too tall: ${used}px`);
  const pixels = Buffer.alloc(width * height * 4);
  for (const frame of frames) {
    const { rect, stride, left, top } = frame;
    for (let row = 0; row < rect.h; row++) {
      const from = (row + top) * stride + left * 4;
      const to = ((rect.y + row) * width + rect.x) * 4;
      frame.pixels.copy(pixels, to, from, from + rect.w * 4);
    }
  }
  return { width, height, pixels };
}

function writeAtomic(path, data) {
  mkdirSync(dirname(path), { recursive: true });
  if (existsSync(path) && readFileSync(path).equals(Buffer.from(data))) return;
  const temp = `${path}.${process.pid}.tmp`;
  writeFileSync(temp, data);
  renameSync(temp, path);
}
