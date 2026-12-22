import { execFileSync } from "node:child_process";
import { cpSync, existsSync, mkdirSync, mkdtempSync, readFileSync, renameSync, rmSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { dirname, join, resolve } from "node:path";
import { fileURLToPath, pathToFileURL } from "node:url";
import { inflateSync } from "node:zlib";

const revision = "5294518ce7c72e48b6100a744596e0acf57f2826";
const source = fileURLToPath(new URL(".", import.meta.url));
const target = resolve(source, "../../../client/Assets/Battle/Fx");
// 기존 32 PPU에서 잡은 효과의 월드 크기를 유지하며 BattleArt의 밀도로 다시 그린다.
const densityScale = 18 / 32;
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
  const { loadEffect, renderFrames, contactSheet, spriteSheet } =
    await import(pathToFileURL(join(work, "tools/lib/fxlib.mjs")).href);
  const { nativeEffect, scalePixelOptions } = await import(pathToFileURL(join(work, "src/fx/idle/_native.js")).href);
  const { stockActor } = await import(pathToFileURL(join(work, "src/core/index.js")).href);
  const actor = stockActor(2);
  // 인체 색을 다시 그리는 효과에도 머리와 발 위치는 주되, Unity 배우 위에 다른 몸을 굽지 않는다.
  const emptyActor = { ...actor, mask: { ...actor.mask, data: [] }, pixels: [] };
  const sheets = join(work, "sheets");
  mkdirSync(sheets);
  const clips = [];
  for (const definition of definitions) {
    const { id, pixelfx, seed, fps, drawScale = 1, options } = definition;
    const opts = scalePixelOptions(options, densityScale);
    if (opts.actor === "empty") opts.actor = emptyActor;
    const effect = nativeEffect(await loadEffect(pixelfx), drawScale * densityScale);
    const rendered = renderFrames(effect, { fps, seed, actor: false, options: opts });
    const { png, json: metadata } = spriteSheet(effect, rendered, id);
    writeFileSync(join(sheets, `${id}.png`), png);
    writeFileSync(join(sheets, `${id}.json`), JSON.stringify(metadata, null, 1) + "\n");
    clips.push(prepareClip(definition, metadata, decodeSheet(png)));
    if (review) {
      mkdirSync(review, { recursive: true });
      writeAtomic(join(review, `${id}.png`), contactSheet(effect, rendered, { max: 8, zoom: 2 }));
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
  for (const { id } of definitions) {
    for (const extension of ["png", "json"]) {
      const file = `${id}.${extension}`;
      writeAtomic(join(target, "Sheets", file), readFileSync(join(sheets, file)));
    }
  }
  console.log(`Exported ${clips.length} clips, ${clips.reduce((sum, clip) => sum + clip.frames.length, 0)} frames, one ${atlas.width}×${atlas.height} atlas.`);
} finally {
  rmSync(work, { recursive: true, force: true });
}

// pixelfx의 고정 리비전은 RGBA 8비트와 Sub 필터만 써서 PNG 시트를 저장한다.
function decodeSheet(png) {
  const width = png.readUInt32BE(16);
  const height = png.readUInt32BE(20);
  if (png[24] !== 8 || png[25] !== 6 || png[28] !== 0) throw new Error("Unsupported pixelfx PNG format");
  const idat = [];
  for (let offset = 8; offset + 12 <= png.length;) {
    const size = png.readUInt32BE(offset);
    if (png.toString("ascii", offset + 4, offset + 8) === "IDAT") idat.push(png.subarray(offset + 8, offset + 8 + size));
    offset += size + 12;
  }
  const raw = inflateSync(Buffer.concat(idat));
  const stride = width * 4;
  const pixels = Buffer.alloc(stride * height);
  for (let y = 0; y < height; y++) {
    const input = y * (stride + 1);
    const output = y * stride;
    if (raw[input] !== 1) throw new Error("Expected PNG Sub filter");
    for (let x = 0; x < stride; x++) {
      pixels[output + x] = raw[input + x + 1] + (x < 4 ? 0 : pixels[output + x - 4]);
    }
  }
  return { width, pixels };
}

// drop은 제작 때 몸 위쪽에 그려진 효과를 기준점까지 내리는 18 PPU 픽셀 수다.
function prepareClip({ id, startSeconds, playbackSpeed, drop = 0 }, metadata, sheet) {
  const { fps, loop, pivot } = metadata.meta.pixelfx;
  const first = Math.round(startSeconds * fps);
  if (loop && (first !== 0 || playbackSpeed !== 1)) throw new Error(`Loop ${id} must keep every exported frame`);
  const frames = [];
  for (let step = 0; first + Math.round(step * playbackSpeed) < metadata.frames.length; step++) {
    const { frame } = metadata.frames[first + Math.round(step * playbackSpeed)];
    const cropped = cropFrame(frame, sheet, pivot);
    cropped.rect.pivotY -= drop;
    frames.push(cropped);
  }
  if (frames.length < 2) throw new Error(`Effect ${id} has fewer than two frames`);
  return { id, fps, loop, frames };
}

// 픽셀과 피벗을 그대로 두고 바깥의 투명 여백만 잘라낸다.
function cropFrame({ x, y, w, h }, sheet, [pivotX, pivotY]) {
  let left = pivotX, right = pivotX, top = pivotY, bottom = pivotY;
  for (let row = 0; row < h; row++) {
    for (let column = 0; column < w; column++) {
      const source = ((y + row) * sheet.width + x + column) * 4;
      if (sheet.pixels[source + 3] === 0) continue;
      left = Math.min(left, column);
      right = Math.max(right, column);
      top = Math.min(top, row);
      bottom = Math.max(bottom, row);
    }
  }
  return {
    pixels: sheet.pixels, stride: sheet.width * 4, left: x + left, top: y + top,
    rect: { x: 0, y: 0, w: right - left + 1, h: bottom - top + 1, pivotX: pivotX - left, pivotY: pivotY - top },
  };
}

// 같은 텍스처를 쓰도록 모든 프레임을 높은 것부터 빈 줄에 넣는다. 두 픽셀의 투명 여백을 각 프레임에 둔다.
function pack(clips) {
  const width = 2048;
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
