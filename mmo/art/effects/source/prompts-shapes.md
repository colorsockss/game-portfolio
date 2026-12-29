# 스킬마다의 형체

스킬의 이름이 한눈에 읽히도록 빛으로 그린 형체입니다. Codex의 기본 `image_gen`으로 하나씩 1024×1024로 뽑아 `shapes/<이름>.png`에 둡니다. 색과 움직임은 재질 `M_VfxShape`가 입히므로 그림은 흑백입니다. [shapes.py](shapes.py)가 한 장(`../shapes.png`)으로 묶습니다.

## 공통

```text
Use case: greyscale emission mask for a game engine visual effect. The engine will tint it, dissolve it and add glow.
Background: PURE BLACK (#000000) everywhere, no haze, no vignette, no floor.
Style: WHITE / GREYSCALE ONLY. One single form made of flowing light: long tapered dry-brush strokes and fine hair-thin filaments that follow the form, with a crisp razor-thin brightest edge and a darker smoky interior where much of the inside stays black. Broken, ragged, dissolving trailing ends. Painterly and energetic like a high-end modern Korean MMORPG skill effect. It must read instantly as its silhouette at 128 pixels.
Avoid: flat filled icon, clean vector outline, perfect circles, rings, magic circles, runes, letters, numbers, logos, watermark, photographic detail, 3D render, colour, background scenery, frame.
Composition: exactly one form, centred, fills about 85% of the square, nothing touches the border.
Original design. Do not imitate any existing game, brand or character.
```

## 형체

| 파일 | 형체 |
|---|---|
| `wings.png` | A pair of huge angel wings seen straight from the front, both wings raised and spread wide and symmetrical, joined by nothing: an empty black gap in the middle where a person will stand; three layers of long separate feathers, each feather one tapered stroke of light with a bright quill, the lowest feathers dissolve into fine filaments; no body, no head, no bird |
| `shield.png` | A tall heater shield seen straight from the front, slightly curved, with a strong raised rim and one vertical central ridge, no emblem; brush strokes sweep upward along the rim, the lower tip is sharp |
| `lion.png` | The roaring head of a lion seen straight from the front, jaws wide open with fangs, fierce brow, the mane is made of rising flames that lick upward and dissolve at the top |
| `hawk.png` | A hawk seen from the front with both wings raised and fully spread wide, sharp beak and fierce eyes, each long wing feather is one tapered stroke of wind; tail feathers fade out below |
| `lance.png` | A horizontal spear of arcane energy flying to the RIGHT: a long narrow needle-sharp lance head at the right, two filaments twisting around the shaft like a drill, the tail at the left unravels into ragged ink-like smoke |
| `arrow.png` | A horizontal arrow of starlight flying to the RIGHT: large sharp swept-back barbed arrowhead at the right, thin bright shaft, three long feathered streaks at the left breaking into fine filaments |
| `moon.png` | A thin elegant crescent moon opening to the right, very sharp horns, its outer edge razor bright, ragged veils of mist and hair-thin filaments drip from its inner edge |
| `lily.png` | A single lily blossom seen from the side, six long slender petals opening upward and curling outward, thin bright petal edges, soft filaments of light rising from the heart of the flower |
