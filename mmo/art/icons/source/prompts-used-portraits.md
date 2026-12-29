# 직업의 초상

2026-12-28에 Codex의 image_gen으로 한 장을 뽑았습니다. 캐릭터 선택 화면에서 우리 기사, 마법사, 엘프 궁수를 찍은 그림을 참고로 주었습니다. [process.py](process.py)가 머리 둘레를 정사각형으로 잘라 `class_1.png`(기사), `class_2.png`(마법사), `class_3.png`(궁수)를 만듭니다. HUD의 체력 바 옆에 씁니다.

## [portrait_sheet.png](portrait_sheet.png)

```text
Use the built-in image_gen tool, ONE call, to create one original portrait sheet for the HUD of a dark-fantasy MMORPG, saved in the current directory as portrait_sheet.png. The attached image shows our own three characters (knight, mage, elf archer): keep each one's armour, hair, colours and face exactly recognisable.
Layout: exactly 3 square panels side by side in one row (overall aspect 3:1 or as close as possible), equal size, no gaps, no borders, no frames, no text, no letters.
Each panel: head-and-shoulders bust, head filling about 60% of the panel height, centred, three-quarter view turned slightly to the right, eyes level. Panel 1: the knight in the closed sun-engraved great helm, red cloak at the shoulders. Panel 2: the black-haired mage, navy and gold high collar, teal brooch. Panel 3: the silver-haired elf archer with pointed ears, green and white-leather collar.
Style: painterly realistic key art, crisp large shapes that still read at 64 pixels, strong warm key light from the upper left, thin cool rim light on the right edge, deep contrast. Background of every panel: the same plain very dark charcoal with a faint warm smoky glow behind the head.
When saved, reply with one line: name, pixel size. If image generation is unavailable or out of quota, reply only with "BLOCKED:" and the exact reason.
```
