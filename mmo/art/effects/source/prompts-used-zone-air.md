# 전투 구역의 공기에 떠 있는 것의 모양

2026-12-25에 Antigravity의 `generate_image`(Nano Banana)로 비율 4:3, 같은 프롬프트로 두 장을 뽑았습니다([첫 장](zone_air_shapes.png), [두 번째 장](zone_air_shapes_2.png)). [zone_air.py](zone_air.py)가 칸으로 나눠 [zone_air.png](../zone_air.png) 한 장으로 묶습니다. 두 번째 장에서는 꽃잎, 나뭇잎, 도깨비불, 눈결정을 다른 모양으로 더 씁니다.

실사처럼 그린 첫 그림은 기존의 부드러운 빛 점과 느낌이 달라 버렸습니다. 흑백의 단순한 모양만 그림으로 만들고 색과 빛은 `MmoZoneAir.inl`이 입힙니다.

```text
Use case: simple particle texture sheet for a game engine particle system (like the plain white sprites in a stock VFX particle pack)
A single sheet with exactly 12 separate small shapes in a strict grid of 4 columns and 3 rows, each shape perfectly centred in its own equal square cell, filling about 65% of the cell, with generous empty margin, nothing touching or crossing between cells, no cell borders, no grid lines.
Background: PURE BLACK (#000000) everywhere, no gradient, no haze.
Style: WHITE ONLY, greyscale. Very simple stylised silhouettes: smooth clean outline, slightly soft blurred edge, one smooth gradient inside from white in the middle to light grey at the rim, a faint soft glow around it. Minimal, iconic, readable at 16 pixels. NOT photorealistic, no photographic detail, no surface texture, no veins, no fibres, no shadows, no 3D render, no colour.
Row 1, left to right: (1) one cherry blossom petal: a plump rounded teardrop with one small notch at the wide tip; (2) the same petal turned sideways: a slim curved crescent-like petal; (3) one simple leaf: a pointed oval with one single thin darker centre line; (4) one slim curved leaf, gently bent like a boomerang, pointed at both ends.
Row 2, left to right: (5) one dandelion seed as a simple icon: a short thin stalk with nine thin straight hairs fanning out at the top, a tiny dot at the bottom; (6) one small angular stone chip: a simple five-sided shard with two flat facets; (7) one water droplet: a simple rounded teardrop; (8) one bubble: a thin clean ring with one small highlight, empty inside.
Row 3, left to right: (9) one will-o'-the-wisp: a simple round flame drop with one wavy tail tapering upward; (10) one simple six-armed snowflake with short straight side branches; (11) one four-pointed star sparkle with thin tapering rays and a bright round centre; (12) one horizontal wind streak: a thin smooth gently S-curved stroke fading out at both ends.
No text, no letters, no numbers, no logo, no watermark.
```
