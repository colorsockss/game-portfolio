# 메뉴와 행동 기호

2026-12-23에 Antigravity의 `generate_image`(Nano Banana)로 비율 3:2 한 장을 뽑았습니다. 아래는 실제로 쓴 프롬프트이고, [process.py](process.py)가 칸으로 나눠 메뉴 다섯과 행동 다섯을 만듭니다.

## [glyph_sheet.png](glyph_sheet.png)

```text
Use case: stylized-concept
Asset type: icon sheet for a dark realistic medieval fantasy MMORPG HUD
A single sheet with exactly 10 separate icons in a strict grid of 5 columns and 2 rows, each icon perfectly centred in its own equal cell with generous empty margin, nothing touching between cells, no cell borders.
Style: flat solid heraldic silhouettes in one colour, bone white on a PURE BLACK (#000000) background. Refined engraved-stencil look: solid filled shapes with a few thin black cut lines for inner detail, sharp tapered points, slightly weathered edges, elegant and serious. Same optical size and same stroke weight for all. No gradients, no colour, no glow, no shading, no 3D.
Row 1, left to right: (1) a tied leather satchel seen from the front; (2) a closed great helm with a narrow visor, front view; (3) an open spell book with a four-pointed star above it; (4) a rolled parchment scroll with a quill crossing it; (5) a cog wheel with a small diamond in its centre.
Row 2, left to right: (6) two crossed longswords pointing up; (7) two curved arrows forming a circle around one upright dagger; (8) one upright sword with a small flame around the blade; (9) an open armoured gauntlet hand, palm forward; (10) a crosshair ring with four inward-pointing spikes.
No text, no letters, no numbers, no logo, no watermark.
```

## [glyph_npc_sheet.png](glyph_npc_sheet.png)

2026-12-28에 Codex의 image_gen으로 뽑았습니다. 위의 시트를 참고 그림으로 주었습니다. NPC의 역할 표식(상점, 창고, 제작), 퀘스트 표식(받기, 끝내기), 파티와 보내기 버튼에 쓰고, 지도·경비병·보스 칸은 아직 쓰지 않습니다.

```text
Use the built-in image_gen tool, ONE call, to create one original glyph sheet for a dark-fantasy MMORPG UI, saved in the current directory as glyph_npc_sheet.png. The attached image is the existing sheet of the same UI: match its style exactly (flat bone-white engraved pictograms, same line weight, same level of inner detail, pure black background, no glow, no gradient background, no frames, no text).
Layout: a strict grid of 5 columns x 2 rows, each glyph centred in its cell with generous equal margins, nothing crossing a cell border.
Row 1: (1) a tied coin pouch with one coin; (2) a closed iron-bound treasure chest, front view; (3) an anvil with a hammer above it; (4) a bold exclamation mark shaped like a dagger blade with a diamond dot; (5) a bold question mark of the same family with the same diamond dot.
Row 2: (1) two armoured busts side by side (party); (2) a flying arrow-like quill pointing right (send message); (3) an unrolled map with a route and a marker; (4) a kite shield with a crossed spear (guard); (5) a horned demon skull, front view (boss).
They must stay readable at 32 pixels: simple silhouettes, few inner lines.
When saved, reply with one line: name, pixel size. If image generation is unavailable or out of quota, reply only with "BLOCKED:" and the exact reason.
```
