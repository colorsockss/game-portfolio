# 기사 참고 GIF의 생성 문구

2026-12-28. Codex가 직접 써서 이미지 도구의 GIF 옵션에 넣은 문구다. 첫 이미지는 모두 [생김새 판](knight.png)이고, 게임의 동작은 넣지 않았다. 둘째 이미지로 고른 대기 자세(`Idle_both.gif`의 1번)를, 따로 만든 정면에는 셋째 이미지로 같은 동작의 옆모습 프레임 시트를 넣었다. 걷기에는 두 발의 위치를 16등분해 셈하고 3D로 그린 이야기판을 넣었다. 기본 공격과 베기의 정면에는 옆모습의 가드와 칼끝 높이를 정면에 옮겨 그린 안내 그림(베기는 35° 기운 대각선 위)을, 베기의 정면과 수호에는 후보에서 맞는 프레임만 모은 이야기판을 넣었다. 수호에는 칼을 옆과 앞에서 본 그림도 넣었다. 달리기의 옆모습은 16프레임을 만들어 한 주기(14프레임)만 남겼다. 걷기는 프레임마다 투구와 바닥의 위치만 맞춰 옮겼다.

## Idle_both.gif

```text
Create one seamless animated GIF, 16 frames at 160 ms each. Royal guard battlefield idle for a commercial action MMORPG. Use image 2 as the exact drawing, proportions, sword size, stance and two-view layout throughout. Preserve its painterly metal highlights, gold ornament, dark visor and heavy crimson folds. A 3D animator must be able to study every pose. Keep detail registered from frame to frame.

Each frame is a landscape 2:1 canvas with TWO figures of the SAME knight, equal size, same floor line, centered in separate halves, never crossing the midpoint. LEFT HALF = pure RIGHT-SIDE orthographic view. He faces screen right, his forward direction, with his right sword arm and right leg nearest the camera. RIGHT HALF = pure FRONT orthographic view. He faces straight toward the camera, his forward direction, with his right sword arm on screen left and green left arm and leg on screen right. No travel. Two cameras film ONE performance at the same instant. Match crouch height, leading foot, knee bend, hand height, blade direction, chest rotation and cape energy exactly. Crest to soles about 75% of picture height. Locked cameras, no zoom or pan, constant scale, entire bodies and swords in frame. Fixed floor line, no sliding.

Image 1 top row is a neutral model sheet showing front, right side, back and left side for appearance ONLY. Ignore the spread arms. Silver and gold plate armor, crested helmet, crimson cape, one longsword in his RIGHT hand, no shield or scabbard. Paint the LEFT arm and LEFT leg green every frame, never the right limbs. Exactly two arms and two legs per knight, correct joints, one sword with one blade, right hand always closed around the grip. Green left leg and silver right leg never swap. Preserve natural far-limb occlusion in profile.

Image 1 bottom row shows the sword at true size beside him, then enlarged broad face, thin edge and tip views. The blade and winged golden guard are FLAT and coplanar. In stance and in any vertical or diagonal cut this plane is the vertical front-back plane of his body because the edge leads the cut. Here he stays in stance throughout. SIDE sees the broad blade face and wide winged guard, tip forward and down as in image 2. FRONT sees ONLY THE THIN EDGE, one thin bright vertical line hanging straight down beside his right leg, never slanting outward, with a narrow guard strip and small blue gem on each side, never a wide sunburst or broad blue blade. A blade aimed at the front camera foreshortens to a short thin line or just the narrow guard strip with a bright tip. Real length never changes. Lock both projected sword silhouettes throughout.

FRONT IS EXACTLY STRAIGHT. One vertical center line passes through helmet crest, neck, chest emblem, belt buckle and midpoint between feet. No turn or lateral tilt.

He stands upright, noble and calm, weight on both feet, green left foot slightly ahead, sword low beside his right thigh, left hand a relaxed fist. One shallow breath passes through the entire loop. The whole body acts together. Hips support the chest, shoulders follow the ribs, elbows subtly open to preserve wrist and grip positions, neck keeps the head level. The tiny respiratory weight shift is visible only in how the breastplate settles over the waist. Feet, knees, hips, hands and sword stay EXACTLY in place. No bob, shrug, gesture or sway. The rigid breastplate glides a hair over the abdominal plates without stretching. Both shoulders rise together by at most 0.3% of standing height. The cape hangs heavy and straight behind the arms and sword, never hiding them. No wind. The hem follows vertically one frame late by at most 0.2% of height, always under 1%. If in doubt, move less.

Read the table as continuous action in both views. Lift is a percentage of that tiny 0.3% shoulder excursion. Start halfway through inhalation so the seam carries smooth motion. Use the preceding lift sample for the hem, wrapping cyclically.

Frame | Lift | Action
---|---|---
01 | 50% | Ribs rising gently, eyes level.
02 | 69% | Breastplate rides slightly higher.
03 | 85% | Both pauldrons follow, elbows yield.
04 | 96% | Ease into the top of the breath.
05 | 100% | Quiet crest, collar barely lifted.
06 | 96% | Release the ribs, hem finishes rising.
07 | 85% | Shoulder plates settle together.
08 | 69% | Elbows softly recover the bend.
09 | 50% | Pass through neutral on the exhale.
10 | 31% | Let the cuirass settle toward the belt.
11 | 15% | Shoulder weight returns, grip steady.
12 | 4% | Slow into the bottom of the breath.
13 | 0% | Lowest relaxed chest, still tall.
14 | 4% | Begin the next inhale, hem finishes settling.
15 | 15% | Upper ribs lift under the armor.
16 | 31% | Continue rising smoothly into frame 1.

No duplicate endpoint or pause. Frame 16 to 1 advances by the same small step as 1 to 2. One perfectly flat opaque grey background (#c0c0c0). No divider, motion blur, trails, glow, dust, ground shadow, text, numbers or extra objects.
```

## Walk_both.gif

```text
[Download the animated GIF](file:///Users/paare/.codex/generated_images/01a2b847-5d62-7403-ade5-8f50d36f69bc/exec-e4bdd43e-b590-4184-9e33-0ef7918c9960.gif)

Generated once using all three references. Verified **16 frames at 70 ms each**. The tool returned a 312 × 312 canvas instead of the requested 2:1 landscape format. The foot positions also deviate from the exact timing table.

**Exact prompt used**

text
Create ONE animated GIF, 16 frames, 70 ms per frame, opaque background. A 3D animator studies it frame by frame.

MOTION: the solemn, heavy, unhurried walk of a great armored knight, walking on the spot (camera travels with him). Landscape canvas 2:1. TWO figures of the SAME knight side by side in every frame, same size, same floor line, each in the middle of its own half: LEFT HALF = pure RIGHT-SIDE orthographic view: he faces and moves toward screen right, his right arm with the sword and his right leg are nearest to the camera. RIGHT HALF = pure FRONT orthographic view: he faces and moves straight toward the camera, his right arm with the sword is on screen left, his green left arm and leg on screen right. Both halves show one performance at the same instant. Locked camera, no zoom or pan, whole body, whole cape and whole sword inside the picture in every frame, constant body size, fixed floor line, plain flat light grey background, no ground texture, no shadow band, no text, no numbers, no grid.

THE ONE THING THAT WAS WRONG BEFORE: THE LOOP. In earlier takes the rear leg waited behind the body, then jumped to the front within two frames, and the last frame was the same picture as the first, so the walk stuttered every time it repeated. This time the rhythm must be perfectly even.
Image 3 is the timing storyboard, 16 panels in reading order, in each panel the side view is left and the front view right. It was calculated: the 16 panels cut one full stride (two steps) into 16 exactly equal parts, and panel 16 leads into panel 1 with the same small step as every other pair of neighbours. FRAME k OF THE GIF IS PANEL k: same leg positions, same foot heights, same arm positions, same helmet height, same blade angle. Never hold, repeat, skip or reorder a panel. Frame 16 is NOT the same picture as frame 1: in frame 16 the green heel is still a little above the floor in front of him, in frame 1 it touches.

LEG TABLE (GREEN = his left leg, SILVER = his right leg):
1 green heel touches down in front, silver toe still on the floor behind. 2 green sole comes down flat. 3 weight on the green leg, silver toe about to leave the floor behind. 4 silver foot just off the floor behind, knee bending. 5 silver foot low, moving forward behind the green ankle. 6 silver foot passes beside the green foot, close to the floor. 7 silver foot in front of the green leg, shin swinging forward. 8 silver leg reaching forward, toe up, heel just above the floor; green heel lifts behind.
9 to 16 are the same eight pictures with the legs exchanged: 9 silver heel touches down in front, green toe on the floor behind. 10 silver sole flat. 11 weight on the silver leg, green toe about to leave. 12 green foot just off the floor behind. 13 green foot low behind the silver ankle. 14 green foot passes beside the silver foot. 15 green foot in front, shin swinging forward. 16 green leg reaching forward, toe up, heel just above the floor. Then frame 1.

FOOT POSITION TABLE for the side view: middle of each foot measured from the belt buckle's vertical line, in percent of the body height, + = in front (screen right), - = behind.
GREEN foot: 1: +23, 2: +19, 3: +14, 4: +9, 5: +4, 6: -2, 7: -7, 8: -11, 9: -15, 10: -19, 11: -21, 12: -15, 13: -6, 14: +5, 15: +15, 16: +22.
SILVER foot: 1: -15, 2: -19, 3: -21, 4: -15, 5: -6, 6: +5, 7: +15, 8: +22, 9: +23, 10: +19, 11: +14, 12: +9, 13: +4, 14: -2, 15: -7, 16: -11.
Most important are frames 11-16 of the green foot and 3-8 of the silver foot: the swinging foot must be at a NEW place in every frame, exactly as in the table; it must not wait behind and then jump. Frame 16 to frame 1 is a small step like all others. The figure itself stays at exactly the same place in the picture in all 16 frames: helmet, belt and floor line never drift sideways or up and down across the loop.
The planted foot glides straight back by the same distance in every frame. The swinging foot moves forward by the same distance in every frame.

UPPER BODY: upright, calm, grave, helmet almost level and looking straight ahead, never bouncy. It is not frozen: chest and shoulders turn slowly against the hips, exactly as in the storyboard. Sword hand most forward in frame 1, then a little further back every frame until frame 9, then a little further forward every frame until frame 1 again. The green fist does the opposite, hanging low beside the hip. The heavy cape follows softly and also closes its movement in 16 frames.

SWORD: pointing forward and down at the same angle in all frames; from the side the broad face of the blade and the wide golden wings are visible, from the front only the thin edge, a narrow vertical line beside his right leg. In the front view helmet crest, sun emblem, belt buckle and the gap between the feet stay on one vertical line; both feet land at the same distance from it.

STYLE: draw him in the detailed painted style, proportions and colors of images 1 and 2 (the storyboard is only a rough 3D preview: take its poses, not its rendering). The knight's left arm and left leg are tinted solid green as in the storyboard, his right arm and leg are silver armor.

```

## Run_right.gif

```text
Create one animated GIF, 16 frames at 60 ms each, for a 3D animator studying a heavy knight’s battlefield run. Render only the RIGHT-SIDE profile on the LEFT of Image 2. Match its precise painterly realism, articulated plate shapes, proportions, lighting, figure and sword scale. One knight per frame.

Cut into a long, uninterrupted run already at full speed. He drives screen right on the spot, hips fixed horizontally. Long, equally powerful strides. Lean forward from the ankles, a strong line from trailing heel through hips to helmet at full extension. Keep the gaze level. Catch the weight on a flexing knee, let the pelvis sink, then drive the floor away through hip, knee and ankle. The recovering heel tucks close, knee leads, shin unfolds late. Counter-rotate rib cage against pelvis. The near pauldron carries the sword hand in a compact low arc while the far fist pumps hard. Keep the blade pointing forward and down, tip clear of the floor. A delayed ripple travels left through the streaming crimson cape.

One full stride lasts exactly 14 frames. Two equal seven-frame steps with identical reach, lift and timing. No start, braking, pause or held pose. Each planted foot glides straight back by the same distance every frame relative to the fixed hip, locked to the moving ground without slipping. Frames 15 and 16 are exact copies of 1 and 2 including cloth.

LEG TABLE  
1 green foot lands in front of the hip, silver leg stretched behind in the air.  
2 green leg bends under the load, silver leg folds behind.  
3 green leg under the body, silver knee swings through.  
4 green leg pushes back, silver knee drives forward.  
5 last push of the green toe far behind, green leg fully stretched, silver knee high in front.  
6 FLIGHT, both feet off the floor, green leg behind, silver shin opens forward.  
7 FLIGHT, silver foot reaches down in front.  
8 silver foot lands in front of the hip, green leg stretched behind in the air.  
9 silver leg bends under the load, green leg folds behind.  
10 silver leg under the body, green knee swings through.  
11 silver leg pushes back, green knee drives forward.  
12 last push of the silver toe far behind, silver leg fully stretched, green knee high in front.  
13 FLIGHT, both feet off the floor, silver leg behind, green shin opens forward.  
14 FLIGHT, green foot reaches down in front.  
15 Exact picture of 1.  
16 Exact picture of 2.

UPPER BODY TABLE — helmet rise above lowest point as percentage of standing height  
1 | 2% | Right shoulder forward, sword hand ahead of hip, green fist behind back.  
2 | 0% | Absorb impact, right elbow yields, green fist still behind.  
3 | 0% | Chest unwinds, sword draws back, green fist passes hip.  
4 | 2% | Right elbow sweeps rearward, green fist clears hip forward.  
5 | 4% | Right shoulder retracts, green forearm folds up.  
6 | 6% | Right arm back, low grip beside rear hip, green fist in front of chest.  
7 | 5% | Right elbow reaches back, green fist crests ahead of chest.  
8 | 2% | Right shoulder still back, green fist forward at chest, brace for load.  
9 | 0% | Sword arm cushions behind hip, green fist begins descending in front of chest.  
10 | 0% | Chest unwinds, grip advances, green fist passes hip.  
11 | 2% | Drive right shoulder ahead, green fist clears hip backward.  
12 | 4% | Sword hand swings low forward, green elbow drives behind.  
13 | 6% | Right shoulder and sword arm forward, green fist behind back.  
14 | 5% | Reach forward with low grip, green fist sweeps farther behind.  
15 | 2% | Copy 1 exactly.  
16 | 0% | Copy 2 exactly.

Camera: pure RIGHT-SIDE orthographic view: he faces and moves toward screen right, his right arm with the sword and his right leg are nearest to the camera. Locked camera, no zoom or pan, whole body and whole sword inside the picture in every frame, constant body size, fixed floor line, planted feet do not slide.

Character: Image 1, top row, is a neutral model sheet (front, right side, back, left side) and shows ONLY his look; its spread arms are no pose to copy. Silver and gold plate armor, crested helmet, crimson cape, one longsword in his RIGHT hand, no shield, no scabbard. LEFT arm and LEFT leg are painted green as a marker in every frame, the right limbs never. Green from shoulder to fist and hip to toe, including every visible sliver during overlap. The nearer silver right leg covers the green leg as they pass.

SWORD, very important: Image 1, bottom row, shows it: first at true size next to the knight, then enlarged from its broad face, from its thin edge, and from the tip. It is FLAT: the blade and the winged golden guard lie in one plane. In his stance and in every vertical or diagonal cut this plane is the vertical front-back plane of his body, because the edge leads the cut. So the SIDE camera sees the broad face with the wide winged guard, and the FRONT camera sees ONLY THE THIN EDGE: the blade is one thin bright line and the guard a narrow strip with a small blue gem on each side, never a wide sunburst, never the broad blue blade. When the blade points at the front camera it is foreshortened to a short thin line or just the narrow guard strip with a bright tip. Its real length never changes. In the stance the blade points forward and down inside the front-back plane, so the front camera sees it hanging straight down beside his right leg, never slanting out to the side.

For anatomical alignment only, never render a front view. FRONT VIEW IS EXACTLY STRAIGHT: one vertical center line runs through helmet crest, neck, chest emblem, belt buckle and midway between the feet. Chest and shoulders turn by the same amount to the left and to the right of this line, the helmet stays on it and faces the camera, left and right foot land at the same small distance on either side of it. The body is never turned or tilted to one side as a whole, and the cape is spread evenly behind him.

Exactly two arms and two legs, one sword with one blade, correct joints, hand always closed around the grip. Green left leg and silver right leg never swap between neighbouring frames.  
The whole body acts: hips, chest, shoulders, elbow, wrist and head all take part, weight shifts are visible, nothing is a stiff statue with moving limbs.  
One perfectly flat grey background (#c0c0c0). No motion blur, trails, glow, dust, ground shadow, text or extra objects. The cape never hides the arms or the sword.
```

## Run_front.gif

```text
Animate ONE seamless 14-frame GIF at 60 ms per frame for a 3D animator studying a heavy knight’s battlefield run. Render only the head-on performance. Image 2 shows the stance and exact drawing style, side at left and front at right. Keep its figure and sword size, realistic proportions, finely painted metal, gold filigree and crisp silhouettes. Image 3 is the finished RIGHT-SIDE performance in reading order. Frame k is that same instant and 3D pose filmed from the front. Screen right there is toward the camera here. Use the 14 occupied cells only.

Camera: pure FRONT orthographic view: he faces and moves straight toward the camera, his right arm with the sword is on screen left, his green left arm and leg on screen right. Locked camera, no zoom or pan, whole body and whole sword inside the picture in every frame, constant body size, fixed floor line, planted feet do not slide.

Character: Image 1, top row, is a neutral model sheet (front, right side, back, left side) and shows ONLY his look; its spread arms are no pose to copy. Silver and gold plate armor, crested helmet, crimson cape, one longsword in his RIGHT hand, no shield, no scabbard. LEFT arm and LEFT leg are painted green as a marker in every frame, the right limbs never.

SWORD, very important: Image 1, bottom row, shows it: first at true size next to the knight, then enlarged from its broad face, from its thin edge, and from the tip. It is FLAT: the blade and the winged golden guard lie in one plane. In his stance and in every vertical or diagonal cut this plane is the vertical front-back plane of his body, because the edge leads the cut. So the SIDE camera sees the broad face with the wide winged guard, and the FRONT camera sees ONLY THE THIN EDGE: the blade is one thin bright line and the guard a narrow strip with a small blue gem on each side, never a wide sunburst, never the broad blue blade. When the blade points at the front camera it is foreshortened to a short thin line or just the narrow guard strip with a bright tip. Its real length never changes. In the stance the blade points forward and down inside the front-back plane, so the front camera sees it hanging straight down beside his right leg, never slanting out to the side.

FRONT VIEW IS EXACTLY STRAIGHT: one vertical center line runs through helmet crest, neck, chest emblem, belt buckle and midway between the feet. Chest and shoulders turn by the same amount to the left and to the right of this line, the helmet stays on it and faces the camera, left and right foot land at the same small distance on either side of it. The body is never turned or tilted to one side as a whole, and the cape is spread evenly behind him.

Exactly two arms and two legs, one sword with one blade, correct joints, hand always closed around the grip. Green left leg and silver right leg never swap between neighbouring frames. Green from hip to toe and shoulder to fist, including all visible fragments through overlap. The silver right leg is nearer in the SIDE reference and covers green when passing there. In FRONT preserve anatomical lanes and show depth by foreshortening.

The whole body acts: hips, chest, shoulders, elbow, wrist and head all take part, weight shifts are visible, nothing is a stiff statue with moving limbs. Drive forward in long powerful strides with one continuous lean from pushing heel through pelvis to helmet. Catch the weight, compress through ankle, knee and hip, drive the floor back, roll off the toe, float and reach. Counterrotate shoulders against hips. Let the low sword follow the shoulder with wrist lag. Stream the cape backward with a delayed wave through the gold hem.

One full stride on the spot, two equally long and equally high steps. Mirror the leg mechanics seven frames apart. Both feet touch down equally far ahead of the hips. During support the planted foot travels straight back in depth by equal increments each frame, fixed on the ground in world space. Constant tempo, no holds, no duplicated endpoint. Frame 14 descends into 1 by one ordinary increment.

LEG TABLE

1 green foot lands in front of the hip, silver leg stretched behind in the air.
2 green leg bends under the load, silver leg folds behind.
3 green leg under the body, silver knee swings through.
4 green leg pushes back, silver knee drives forward.
5 last push of the green toe far behind, green leg fully stretched, silver knee high in front.
6 FLIGHT, both feet off the floor, green leg behind, silver shin opens forward.
7 FLIGHT, silver foot reaches down in front.
8 silver foot lands in front of the hip, green leg stretched behind in the air.
9 silver leg bends under the load, green leg folds behind.
10 silver leg under the body, green knee swings through.
11 silver leg pushes back, green knee drives forward.
12 last push of the silver toe far behind, silver leg fully stretched, green knee high in front.
13 FLIGHT, both feet off the floor, silver leg behind, green shin opens forward.
14 FLIGHT, green foot reaches down in front.

UPPER BODY TABLE

Right shoulder and sword arm are driven forward at frames 13–2 and pulled back at frames 6–9. The green left arm pumps opposite: fist behind the back at 13–2, passing the hip at 3–4, in front of the chest at 6–9, passing the hip at 10–11. The helmet is lowest at frames 2–3 and 9–10 and highest at 6 and 13, about 6 percent of the body height.

SYNCHRONIZED POSE TABLE

Frame | helmet rise above deepest crouch in percent of body height | leading foot and load | right grip and green fist | blade pitch below forward horizontal in depth | chest rotation
1 | 2% sinking | green catches | grip forward at hip, fist behind waist | 42° down | right shoulder leads strongly
2 | 0% compressing | green loaded | grip low ahead of hip, fist behind belt | 40° down | right still leads, unwinding
3 | 0% rebounding | green supports, silver tucks through | grip beside upper thigh, fist sweeps past hip | 36° down | right lead diminishes
4 | 2% rising | silver swings ahead | grip behind hip, fist clears hip toward ribs | 47° down | chest passes square to green lead
5 | 4.5% extending | silver knee leads, foot tucked | grip low behind belt, fist at lower chest | 49° down | green shoulder advances
6 | 6% apex | silver foot opens ahead | grip drawn back at hip, fist forward at chest | 48° down | strong green lead
7 | 4.5% falling | silver reaches | grip behind hip, fist near sternum height | 47° down | fullest green lead
8 | 2% sinking | silver catches | grip back at upper thigh, fist forward at lower chest | 46° down | green shoulder leads strongly
9 | 0% compressing | silver loaded | grip low behind hip, fist descending at lower chest | 48° down | green still leads, unwinding
10 | 0% rebounding | silver supports, green tucks through | grip beside hip, fist drops past belt | 35° down | green lead diminishes
11 | 2% rising | green swings ahead | grip advances at belt, fist sweeps behind hip | 27° down | chest passes square to right lead
12 | 4.5% extending | green knee leads, foot tucked | grip ahead of hip, fist behind waist | 26° down | right shoulder advances
13 | 6% apex | green foot opens ahead | grip farthest forward at belt, fist behind back | 25° down, shortest visible edge | strong right lead
14 | 4.5% falling | green reaches | grip forward dropping to hip, fist behind waist | 37° down, edge lengthens | fullest right lead flowing into contact

All pitch angles describe the side view only. Every projected blade is a fine vertical line on screen left. One perfectly flat grey background (#c0c0c0). No motion blur, trails, glow, dust, ground shadow, text or extra objects. The cape never hides the arms or the sword.
```

## Attack_right.gif

```text
Create ONE animated GIF for a 3D animator to study, 16 frames at 60 ms each, play once and stop. Show one knight only in pure RIGHT-SIDE orthographic profile facing and attacking screen right. Match the exact drawing style, proportions, materials and ready pose of the LEFT figure in Image 2. Frame 16 duplicates frame 1.

One continuous action. From noble stillness he sinks onto the silver right leg, gathers the sword above his right shoulder and steps long with the green left foot. As the green heel meets the floor the hips unwind, carrying the right shoulder through. The elbow opens and the wrist releases last, sending one sharp diagonal cut from above his right shoulder toward his lower left. Reach maximum extension on 8. Brake low beyond the green knee, let the weight settle, then push back into calm readiness. The hand traces one smooth arc. The tip lags and overtakes the hand without flipping sides. No second swing. The visor tracks the target, the free fist counterbalances and the cape follows the torso with a slight delay.

Frame | Lower body and weight | Upper body and sword
---|---|---
01 | Weight even, both soles down, green left foot slightly ahead | Upright and calm, right fist beside right thigh, point forward and down, left fist relaxed.
02 | Soften both knees, settle hips slightly back over silver foot | Chin dips, right elbow softens, grip begins to float forward.
03 | Lift green foot, bent green knee leads rightward, silver heel starts rising | Draw right shoulder back, lift fist to waist, blade nearly level forward.
04 | Green knee advances clear of silver thigh, rear toes push | Coil ribs, fold elbow, fist at chest, point diagonally up-forward, green fist forward for balance.
05 | Extend green shin toward landing, rear leg lengthens | Fist beside right cheek, elbow bent, blade passes upright above shoulder.
06 | Green heel touches well ahead, knee flexed, silver heel high | Peak coil, fist just above right shoulder, tip tipped back over shoulder toward upper left, eyes level.
07 | Green sole plants, rear toes drive pelvis forward | Hips turn first, chest and shoulder chase, elbow leads forward, grip above brow, blade sweeps through upright toward upper right.
08 | HIT. Bend green knee over planted foot, silver leg almost straight behind | Project right shoulder and nearly straight arm forward at chest height, blade extended horizontally screen right, wrist aligned, green fist draws to ribs.
09 | Absorb on green thigh, hips travel slightly lower | Chest follows through, hand crosses toward lower left ahead of green knee, blade slopes down-forward.
10 | Deepest stable split stance, rear heel lifted | Brake with soft elbow, guard low beyond green knee, tip clear of floor, shoulder down and forward.
11 | Hold both foot contacts, weight forward | Hold low finish, head stays on target, cape catches up.
12 | Begin shifting pelvis back without moving feet | Keep blade low, ease tension in shoulder and elbow.
13 | Push off green forefoot, silver heel descends | Lift chest, bend elbow, draw grip back toward hip with point still down-forward.
14 | Green foot travels back under bent knee, silver foot takes weight | Unwind ribs to neutral, hand lowers beside thigh, cape settles.
15 | Green foot lands slightly ahead at original mark, weight evens | Straighten gently, relax green fist, settle blade into starting angle.
16 | Exact frame 1 foot placement and balance | Exact frame 1 silhouette, grip, blade, helmet and cape.

Keep the green LEFT leg visibly green from thigh through boot, bent and completely visible in front, farther screen right from lift through the lunge until step-back. Silver RIGHT leg stays behind to screen left, nearly stretched with heel up during the lunge. Anchor the silver toe throughout. No foot sliding or limb swaps. Exactly two arms, two legs, correct joints, one sword with one blade, right hand always closed around grip. Animate hips, chest, shoulders, elbow, wrist and head together.

Image 1 top row is appearance only, front, right side, back, left side. Ignore spread arms. Silver and gold plate armor, crested helmet, crimson cape, one longsword in RIGHT hand, no shield or scabbard. Only LEFT arm and LEFT leg painted green every frame. Right limbs nearest camera, never green. Cape stays behind, clear of arms and sword.

Image 1 bottom row shows sword at true size beside knight, then enlarged broad face, thin edge and tip. Maintain real length throughout. Flat blade and winged golden guard share one plane, the vertical front-back plane of the body in stance and diagonal or vertical cuts, edge leading. This SIDE camera sees the broad blade face and wide winged guard.

Front-view construction reference only, never render a second view. From straight front the sword shows ONLY a thin bright edge and narrow guard strip with a small blue gem on each side, never a wide sunburst or broad blue blade. Pointing at that camera it shortens to a thin line or narrow guard with bright tip. In stance it projects straight down beside his right leg without lateral slant. The exact straight front stance has one vertical center line through helmet crest, neck, chest emblem, belt buckle and midpoint between feet, no turn or tilt.

Lock camera, scale and floor level. Reserve room overhead, behind and ahead for the entire sword and whole body in every frame. No pan or zoom. Perfectly flat opaque grey #c0c0c0 throughout. No visible floor line, ground shadow, motion blur, trails, glow, dust, text, labels or extra objects.
```

## Attack_front.gif

```text
Create ONE animated GIF, 16 frames at 60 ms each, playing once. Show one knight per frame. Match the detailed painted metal, proportions, lighting and drawing style of Image 2, right figure. This is a precise front-view keyframe study for a 3D animator.

One fast, sharp one-handed sword cut travels from above his right shoulder down to his lower left as he steps into the target. Compress briefly, coil while stepping, drive from the rear toes through hips and shoulder, then release the elbow and wrist. The fist traces one smooth arc. The blade never jumps sides. Catch the weight on the green leg, let the cut run out low, hold a beat and recover cleanly. The cape trails the acceleration and settles behind him.

Image 3 is the most important reference, the BLADE GUIDE. Read its 16 numbered pairs in row order. The left half of each pair is the finished RIGHT-SIDE view at that instant. Screen right there is toward our camera. Reconstruct that same 3D pose from the FRONT. The right half gives the exact front projection. Orange dot locates the golden guard, blue segment runs from guard to tip, grey vertical marks body center. Match both endpoint heights across the dashed lines and the segment direction and length. Allow extra headroom throughout for the full raised sword. Render no guide marks, numbers, side views or diagrams.

Camera: pure FRONT orthographic view: he faces and moves straight toward the camera, his right arm with the sword is on screen left, his green left arm and leg on screen right. Locked camera, no zoom or pan, whole body and whole sword inside the picture in every frame, constant body size, fixed floor line, planted feet do not slide.

Character: Image 1, top row, is a neutral model sheet (front, right side, back, left side) and shows ONLY his look; its spread arms are no pose to copy. Silver and gold plate armor, crested helmet, crimson cape, one longsword in his RIGHT hand, no shield, no scabbard. LEFT arm and LEFT leg are painted green as a marker in every frame, the right limbs never.

SWORD, very important: Image 1, bottom row, shows it: first at true size next to the knight, then enlarged from its broad face, from its thin edge, and from the tip. It is FLAT: the blade and the winged golden guard lie in one plane. In his stance and in every vertical or diagonal cut this plane is the vertical front-back plane of his body, because the edge leads the cut. So the SIDE camera sees the broad face with the wide winged guard, and the FRONT camera sees ONLY THE THIN EDGE: the blade is one thin bright line and the guard a narrow strip with a small blue gem on each side, never a wide sunburst, never the broad blue blade. When the blade points at the front camera it is foreshortened to a short thin line or just the narrow guard strip with a bright tip. Its real length never changes. In the stance the blade points forward and down inside the front-back plane, so the front camera sees it hanging straight down beside his right leg, never slanting out to the side.

BLADE TABLE, length in percent of the body height as seen from the front: 1 straight down 32. 2 down 16, tip toward the camera, NOT sideways. 3 points straight at the camera, only the narrow guard and a bright tip, beside the right hip. 4 up 16, vertical, tip toward the camera, NOT across the chest. 5 straight up, full 40. 6 up 29, tip away behind the head. 7 up 36, tip away. 8 HIT, points straight at the camera, only guard and tip. 9-14 down and a little toward his left knee, exactly like the blue line, thin edge only. 15 almost straight down. 16 straight down 32.

FRONT VIEW IS EXACTLY STRAIGHT: one vertical center line runs through helmet crest, neck, chest emblem, belt buckle and midway between the feet. In the stance nothing is turned or tilted to one side.

Exactly two arms and two legs, one sword with one blade, correct joints, hand always closed around the grip. Green left leg and silver right leg never swap between neighbouring frames. Only the GREEN LEFT foot steps toward the camera. From lift until withdrawal keep the entire bent green leg visible in front on screen right. Silver right leg stays behind on screen left, nearly stretched with heel raised during the lunge. Keep the rear toes anchored. The whole body acts: hips, chest, shoulders, elbow, wrist and head all take part, weight shifts are visible, nothing is a stiff statue with moving limbs.

Frame | Body and footwork | Sword hand and projection
---|---|---
1 | Copy Image 2 front stance exactly. Upright, noble, calm, weight on both feet, green foot slightly ahead, left fist relaxed. | Low beside right thigh, tip forward and down.
2 | Soften both knees, load silver foot, chin dips slightly. | Elbow draws back, fist rises slightly, tip swings toward viewer.
3 | Lift green knee forward, ankle loose, green fist floats forward to balance. | Fist by right hip, tip end-on.
4 | Carry bent green knee ahead, coil right shoulder back, chest inclines. | Fold elbow, raise guard beside ribs, tip rising vertically.
5 | Extend green boot toward landing, push through silver forefoot. | Guard beside right cheek, blade upright at maximum projected length.
6 | Green heel reaches forward just above floor, pelvis begins to unwind beneath loaded chest. | Fist beside right temple, tip tips back behind head.
7 | Plant green foot, bend knee, rear heel rises. Hips drive chest, right shoulder surges forward, green elbow pulls back. | Elbow leads high, guard moves toward center, tip still trailing above.
8 | HIT. Brace on bent green knee, long silver rear leg, torso pitched toward target, visor focused forward. | Arm extended toward lens at chest height, fist just screen left of center, only narrow guard and bright tip visible.
9 | Sink into front hip as chest follows through, cape lifts behind. | Fist reaches center at waist height, edge descends slightly screen right.
10 | Absorb momentum through green thigh, rear toes fixed. | Guard just past center in front of left knee, edge down and screen right.
11 | Reach lowest point, shoulders decelerate, elbow softens. | Arrest guard at knee height, tip clear of floor.
12 | Hold low for one beat, cape settles, gaze steady. | Maintain the same low edge and grip.
13 | Press through green sole to shift hips back, chest begins to rise. | Draw guard back just screen left of center, tip still toward green knee.
14 | Transfer weight onto silver leg, withdraw green foot in depth. | Elbow returns beside ribs, guard approaches right thigh, diagonal narrows.
15 | Green boot settles slightly ahead, rear heel lowers, shoulders square. | Fist relaxes down beside thigh, edge almost vertical.
16 | Duplicate frame 1 exactly, including feet, cape folds, helmet and relaxed green fist. | Identical low guard and straight-down projection.

One perfectly flat grey background (#c0c0c0). No motion blur, trails, glow, dust, ground shadow, text or extra objects. The cape never hides the arms or the sword.
```

## Skill_right.gif

```text
Animate ONE knight performing “Slash” once, 16 frames at 70 ms each. Make a clean keyframe study for a 3D animator. Match Image 2’s left figure exactly in drawing style, proportions, lighting and ready pose. Render only that single side view throughout.

Camera locked in pure RIGHT-SIDE orthographic profile. He faces and advances screen right. His sword-bearing right arm and silver right leg are nearest the camera. No zoom or pan. Reserve space above and behind for the backswing and ahead for full extension. Whole body, cape and whole sword inside every frame at constant scale. Fixed invisible floor line. Planted feet never slide.

Image 1 top row is a neutral model sheet (front, right side, back, left side) for appearance only. Ignore the spread-arm pose. Silver and gold plate, crested helmet, crimson cape, one longsword in his RIGHT hand, no shield or scabbard. Paint the entire LEFT arm and LEFT leg green through glove and boot every frame, never the right limbs. Exactly two arms, two legs, correct joints, one sword with one blade. Right hand always closed around the grip next to the guard. Green left hand closes nearer the pommel on that same grip for frames 4–13.

Image 1 bottom row shows the sword at true size beside the knight, then enlarged broad face, thin edge and tip views. It is FLAT. Blade and winged golden guard share one plane. In stance and every vertical or diagonal cut this is the vertical front-back plane of his body, edge leading. Our SIDE camera sees the broad face and wide winged guard. Keep its real length constant. For construction only, the FRONT camera would see ONLY THE THIN EDGE, one thin bright line and a narrow guard strip with a small blue gem on each side, never a wide sunburst or broad blue blade. Pointed at that camera it foreshortens to a short thin line or just the narrow strip with a bright tip. In stance the blade points forward and down in that plane, hanging straight down beside his right leg from the front, never slanting sideways. FRONT VIEW IS EXACTLY STRAIGHT in the stance reference, one vertical center line through crest, neck, chest emblem, belt buckle and midway between feet. Nothing turned or tilted sideways. Do not draw a second view.

His strongest two-handed diagonal cut travels from his own high right to low left. Give it a long gathering breath, explosive release and a heavy stop. Shift weight visibly. Coil hips and chest, then drive from the rear toes through pelvis, ribs, shoulders, elbows and wrists in sequence. Head tracks the target. Carry the tip on one smooth arc over the shoulder and out through the target. The cape lags behind, never hiding arms or sword.

Only GREEN LEFT steps. From lift until withdrawal show the complete bent green leg clearly ahead on screen right, silver right leg behind on screen left almost stretched, heel raised, toe anchored. Never swap colors or put silver in front. Keep the green knee tracking over its toes.

Frame | Continuous action
---|---
01 | Noble calm upright stance, weight on both feet, green foot slightly ahead. Right hand low beside right thigh, tip forward and down, left fist relaxed.
02 | Soften both knees, sink hips back onto silver leg, chin level. Right elbow begins to fold.
03 | Bring hilt forward before belly, tip rising toward horizontal. Green hand reaches under right fist toward pommel.
04 | Green fingers close on grip. Both hands at belly, blade straight forward. Load rear hip, free green heel.
05 | Lift green knee forward, push off silver forefoot. Hands climb past chest, blade slopes forward and up. Right shoulder draws back.
06 | Reach green boot far ahead just above floor. Raise joined hands beside right temple, blade passing upright. Chest coils against advancing pelvis.
07 | Green heel lands far forward, knee bent. Hands high beside right helmet, elbows folded, tip tipped well back over right shoulder. Suspend at maximum tension.
08 | Green sole plants. Rear toes drive hips through first. Chest follows, hands surge forward above brow, blade still trailing overhead.
09 | HIT begins. Right shoulder punches through, both arms reach long at upper chest height, blade sweeping steeply forward and up through the upper target.
10 | HIT through the middle. Arms long without locking, hands ahead of ribs, blade nearly horizontal toward screen right. Torso hinges forward as green knee absorbs weight.
11 | Finish across to his left. Joined hands descend beside green knee, blade forward and down, tip just clear of floor. Deep lunge, silver heel high.
12 | Settle a fraction deeper into green hip. Brake sword firmly at the same low angle. Cape hem carries on behind.
13 | Hold the deep finish, both fists still on the low hilt beside left knee. Gaze forward, cape settling.
14 | Green hand releases and draws back toward ribs. Right hand retains the low sword. Push through green sole to raise chest and shift hips back.
15 | Transfer weight onto silver foot, lower silver heel. Lift and retract bent green leg toward its starting mark. Right fist returns beside thigh, cape drops.
16 | Duplicate frame 01 exactly, both feet grounded, green slightly ahead, relaxed left fist, sword low and forward-down. End playback.

Perfectly flat opaque grey #c0c0c0 throughout. No motion blur, trails, glow, dust, ground shadow, text, frame numbers or extra objects.
```

## Skill_front.gif

```text
Create one animated GIF of Skill “Slash” for a commercial action MMORPG. Play once, 16 frames at 70 ms each. Show one knight performing one continuous two-handed diagonal power cut, his strongest attack. Match the detailed painted metal, proportions, lighting and drawing style of Image 2. Make every pose clear enough for a 3D animator to keyframe.

Camera: pure FRONT orthographic view. He faces and moves straight toward the camera, his right arm with the sword is on screen left, his green left arm and leg on screen right. Locked camera, no zoom or pan, whole body and whole sword inside the picture in every frame, constant body size, fixed floor line, planted feet do not slide. Reserve headroom for frame 6 from the start. FRONT VIEW IS EXACTLY STRAIGHT. In stance one vertical center line runs through helmet crest, neck, chest emblem, belt buckle and midway between the feet. Nothing is turned or tilted to one side in stance.

Character: Image 1, top row, is a neutral model sheet (front, right side, back, left side) and shows ONLY his look. Its spread arms are no pose to copy. Silver and gold plate armor, crested helmet, crimson cape, one longsword in his RIGHT hand, no shield, no scabbard. LEFT arm and LEFT leg are painted green as a marker in every frame, the right limbs never. Exactly two arms and two legs, one sword with one blade, correct joints, right hand always closed around the grip. Green left leg and silver right leg never swap between neighbouring frames. Image 2 right is the exact first and last pose.

Image 4 is the BLADE GUIDE, the most important reference. Read its 16 numbered pairs in reading order. Left of each pair is the finished RIGHT-SIDE performance at frame k. Screen right there is toward the camera here. Right of each pair gives your FRONT projection. Orange dot is the golden guard, blue line runs from guard to tip, grey line is body center. Guard and tip are at the same height in both views as shown by dashed lines. Film that same 3D pose at that same instant from the front, matching the blue line’s height, length and direction exactly. Image 3 is the approved FRONT storyboard for body, legs and hands. Follow each corresponding panel, integrating all takes into one continuous performance. Fully render the missing bodies at 9 and 10 as directed below. In 6–8 lean the blade upper left per Image 4. Never show diagrams, dots, guide lines, numbers or side views.

THE CUT IS DIAGONAL. The red dashed line in pairs 7-13 is the path of the cut: from above HIS RIGHT SHOULDER (upper left of the picture) across the middle of his body down to the outside of HIS LEFT KNEE (lower right of the picture). The cutting plane is tilted by 35 degrees. Guard, fists AND blade all lie on this one slanted line during the whole cut: first the blade reaches up and to the UPPER LEFT, then it points at the camera and looks short, then it reaches down to the LOWER RIGHT. The blade is never vertical and never points straight down in frames 7-13, and it never swings over to the upper right. The fists move sideways too, a little further to screen right in every frame. The sword is still seen from its thin edge: a thin slanted line with a narrow guard strip.

SWORD, very important: in frames 5-13 the plane of the sword is the tilted plane of the diagonal cut described above, so the thin line of the blade is SLANTED in the front view there. Image 1, bottom row, shows it first at true size next to the knight, then enlarged from its broad face, from its thin edge, and from the tip. It is FLAT. The blade and the winged golden guard lie in one plane. Start with the vertical front-back plane of his body and tilt that plane with the diagonal cut, keeping the edge leading. The SIDE camera sees the broad face with the wide winged guard, and the FRONT camera sees ONLY THE THIN EDGE: the blade is one thin bright line and the guard a narrow strip with a small blue gem on each side, never a wide sunburst, never the broad blue blade. When the blade points at the front camera it is foreshortened to a short thin line or just the narrow guard strip with a bright tip. Its real length never changes. In the stance the blade points forward and down inside the front-back plane, so the front camera sees it hanging straight down beside his right leg, never slanting out to the side.

Build weight through a measured sink, a long advancing coil, explosive extension, a low sustained stop and a clean recovery. The whole body acts. Hips lead chest, shoulders, elbows, wrists and blade in succession. Head tracks the target as weight travels forward. The GREEN LEFT foot alone steps. From lift until step back the green leg is IN FRONT toward camera, fully visible with bent knee, further screen right in the side reference. The silver right leg stays behind, nearly stretched, heel up, ball anchored. Lock both foot contacts from 7 through 13. Right hand next to guard, green left near pommel, both on one hilt continuously from 4 through 13. One smooth blade arc. Cape follows with delayed weight and never hides arms or sword.

FRAME | CONTINUOUS ACTION | BLADE TABLE, as seen from the front, height and sideways reach of the blade in percent of the body height
---|---|---
1 | Upright, noble and calm, weight on both feet, green left foot slightly ahead, sword low beside right leg, left hand a relaxed fist. | straight down 32.
2 | Flex ankles and knees, hips sink onto the silver support leg, left elbow softens inward. | straight down 29.
3 | Right elbow folds, carrying hilt in front of belly. Green hand reaches underneath to meet it. | short, points at the camera.
4 | Green fingers close on lower grip. Compress through hips, elbows rounded forward. | points straight at the camera, only guard and a bright tip.
5 | Drive green knee forward and up, boot clear. Joined hands rise past breastplate toward his right. | up 23, leaning a little to screen left.
6 | Reach green heel far forward, toes up. Coil chest 25 degrees toward his right (screen left), raise right elbow and draw green forearm across chest. | up 42, leaning 15 to screen left.
7 | Plant green foot, bend receiving knee, brace rear forefoot. Maintain 25-degree coil. | fists beside the right side of the helmet, blade up 13 and 9 to screen left, tip away behind the right shoulder.
8 | Rear leg drives pelvis forward and starts unwinding under the still coiled chest. Hands lag high as blade tips back. | same, shorter, up 7 and 5 to screen left.
9 | Throw right shoulder through, chest opening toward front. Extend both arms toward camera, green hand pulling pommel as right hand drives guard. Sink into green knee. | CUT BEGINS: fists in front of the right shoulder at chin height, blade up 31 and 22 to the UPPER LEFT, tip toward the camera, it passes beside the helmet and not in front of it.
10 | Peak impact. Chest passes square, both arms long toward lens, elbows just soft, shoulder blades reaching forward. Fists travel down and screen right as hips continue through. | fists in front of the right half of the chest, blade short, up 14 and 10 to the UPPER LEFT, tip toward the camera.
11 | Carry through center into deep lunge. Right shoulder far forward, chest 30 degrees toward his left (screen right), torso hinged over green thigh. | fists in front of the left hip, blade down 19 and 13 to the LOWER RIGHT, tip toward the camera.
12 | Brake with loaded green thigh and long rear leg. Both hands finish low outside green knee, right arm across body, chest still turned 30 degrees. | fists beside the left knee, blade down 24 and 17 to the LOWER RIGHT.
13 | Hold the deep finish, identical grip, feet and torso. Cape settles slightly behind. | same as 12, held.
14 | Push back from green foot, lift sternum and unwind. Green hand releases and retracts to ribs as right hand guides hilt inward. | down 23 and 6 to the right, hands return to the middle.
15 | Shift onto silver foot, step green foot back, settle rear heel and lower right arm. | straight down 31 beside the right leg.
16 | Match frame 1 exactly, including cape, feet, crest, relaxed green fist and sword. | straight down 32.

One perfectly flat grey background (#c0c0c0). No motion blur, trails, glow, dust, ground shadow, text or extra objects.
```

## Bash_both.gif

```text
Animate ONE 2:1 landscape GIF, 16 frames at 70 ms each, play once. Bash skill “Smash” for a commercial action MMORPG. Make a precise dual-camera keyframe study for a 3D animator. Match image 2’s realistic painted armor, proportions, lighting and drawing style. Copy its two ready poses exactly for frames 01 and 16.

Every frame contains TWO full figures of the SAME knight, equal scale, centered one per half on the same fixed floor line. LEFT HALF is pure RIGHT-SIDE orthographic profile facing and advancing screen right, silver right arm, sword and right leg nearest us. RIGHT HALF is pure FRONT orthographic facing and advancing directly toward us, sword arm on screen left, green left arm and leg on screen right. Exactly straight front view. One vertical center line through crest, neck, chest emblem, belt buckle and midpoint between feet. No turn or side tilt in ready. Both cameras film ONE performance simultaneously. Match crouch height, leading foot, knees, hand height, blade direction, chest orientation and cape energy every instant. Lock cameras and scale. No pan or zoom. Standing body about 75% of picture height. Reserve overhead clearance. Keep entire sword and body inside their own half throughout. Both soles fixed, green left foot slightly ahead throughout, no sliding.

Image 1 top row shows appearance ONLY, front, right side, back, left side. Ignore spread arms. Silver and gold plate, crested helmet, crimson cape, one longsword in RIGHT hand, no shield or scabbard. Paint ONLY anatomical LEFT arm and LEFT leg green throughout. Exactly two arms, two legs, correct joints, no limb swaps. Right fist always closed on grip next to guard. Green hand joins nearer pommel during raise and releases in recovery.

Image 1 bottom row shows true sword size beside knight, then enlarged broad face, thin edge and tip. One rigid blade of constant length. Flat blade and winged golden guard share one vertical front-back plane, cutting edge leading. Translate this plane from right thigh to center for the blow without rolling the blade. SIDE sees broad face and wide winged guard. FRONT sees ONLY one thin bright line and a narrow guard strip with small blue gem on each side, never a wide sunburst or broad blue blade. When aimed toward camera, foreshorten to a short thin line or just narrow guard and bright tip. In ready, forward-down blade projects straight down beside right leg in front view, never slanting sideways.

One continuous action. Gather low, coil overhead, then drop the hips just before the arms drive a single stunning blow straight down the middle onto an unseen target. Let the sword catch up sharply, arrest under load, then recover calmly. No lateral sweep. Side angles below measure tip direction from forward horizontal, positive up, 90° vertical, 180° backward. Project that same sword into front view.

Frame | Body mechanics | Grip and blade
---|---|---
01 | Noble upright ready, weight even, shoulders quiet, cape hanging | Right hand low beside right leg, tip −58°, green fist relaxed.
02 | Eyes fix forward, knees soften, pelvis settles back | Right elbow draws in, hand comes forward off thigh, −35°. Green fist uncurls.
03 | Load rear right leg, hinge slightly, keep chest square | Bring hilt inward in front of belt, 0°. Green hand reaches under grip.
04 | Knees flex deeper, chest begins lifting | Green fingers close around lower grip, hands centered at ribs, +48°.
05 | Drive up through legs, lift shoulders, tuck chin | Elbows bend and lift, hands pass in front of face, +108°, clear helmet.
06 | Open chest, hips still slightly back, cape lags | Hands above crest, elbows bent forward, blade folds back to +165°.
07 | Brief loaded apex, knees unlock, pelvis starts forward | Hands hover over crown, tip nearly horizontal behind at +178°, wrists loaded.
08 | Hips drop toward green lead foot, ribs pitch forward, head tracks target | Elbows drive down first, fists clear brow in front, blade trails at +130°.
09 | Accelerate through shoulders, knees bend, cape kicks back | Hands sweep past upper chest, elbows opening, wrists uncoil to +48°.
10 | HIT. Sink hard over bent green knee, rear leg braces, torso hinges forward | Both fists stop ahead of waist, elbows soft, blade −18° dead center.
11 | Hold contact, hips absorb last inch, cape hem peaks behind | Maintain strike point and two-hand tension, no second hit.
12 | Push through both feet, head and sternum rise | Elbows yield, draw grip back a little, tip rebounds to −7°.
13 | Hips return between feet, shoulders lower, cape falls | Hilt near belt, −22°. Green fingers release pommel.
14 | Straighten knees gradually, chest stacks over pelvis | Right hand guides sword beside right thigh, −43°. Green hand withdraws to left.
15 | Balance evenly, chin levels, cape folds settle | Right elbow relaxes, −55°. Green hand closes loosely.
16 | Exact duplicate of 01 in both views, complete stillness | Low one-handed ready, −58°, relaxed green fist.

One perfectly flat opaque grey background #c0c0c0. No divider, text, frame numbers, extra objects, visible target, ground shadow, blur, trails, glow or dust. Cape stays behind arms and sword. Render only the animation, never the instructions or table.
```

## Aegis_both.gif

```text
Aegis — Guard. Create one animated GIF, 16 frames at 90 ms each, play once and stop on frame 16. Make a precise dual-camera keyframe study for a 3D action MMORPG animator. Match image 2’s detailed painted metal, proportions, contours, lighting and ready pose exactly. Image 4 is the approved storyboard. Read its 16 panels left to right, top to bottom. Frame k reproduces panel k in both views, with the corrections below. Omit all labels and panel borders.

Landscape 2:1 per frame. TWO figures of the SAME knight side by side in every frame, same size, same floor line, each centered in its own half and never crossing into the other half. LEFT HALF = pure RIGHT-SIDE orthographic view facing and moving screen right, silver right leg and sword arm nearest camera. RIGHT HALF = pure FRONT orthographic view facing and moving straight toward camera, sword arm on screen left, green left arm and leg on screen right. Both cameras film ONE performance at the same instant. Match crouch height, leading foot, knee bend, hand height, blade direction, chest turn and cape energy. Standing height about 75% of picture height. Lock scale, camera and floor. Reserve room ahead for the entire horizontal sword and above for the upright tip. No crop, zoom, pan or foot sliding. FRONT VIEW IS EXACTLY STRAIGHT. One vertical center line through crest, neck, chest emblem, belt buckle and midway between feet. No sideways turn or tilt in stance.

Image 1 top row gives appearance only. Ignore spread arms. Silver and gold plate, crested helmet, crimson cape, one longsword in RIGHT hand, no shield or scabbard. Entire LEFT arm and LEFT leg marked green throughout, never the right limbs. Exactly two arms, two legs, correct joints, one sword with one blade. Right black glove stays closed around grip. Never swap legs. Cape stays behind arms and sword. Perfectly flat grey #c0c0c0 throughout. No motion blur, trails, glow, dust, ground shadow, text or extra objects.

Image 1 bottom row gives true sword size, broad face, edge and tip. Blade and golden wings are flat in one plane. In stance and vertical or diagonal cuts this is the vertical front-back plane, edge leading. SIDE sees broad face and wide wings. FRONT sees only a thin bright line and narrow guard strip with a small blue gem each side, never a wide sunburst or broad blue blade in stance. Forward-down stance blade projects straight down beside his right leg in front view, never slanting sideways. Real length never changes.

QUARTER TURN OF THE SWORD, the most important point. This overrides stance geometry. Image 3 shows the sword as the two cameras see it during the guard. While he raises the sword (frames 2-4) both hands roll it by exactly 90 degrees around its long axis, so that during the guard (frames 5-12) the flat of the blade is turned toward the enemy like a small shield. Then the FRONT camera sees the broad blade and the golden wings spread wide to the left and right, and the SIDE camera sees the sword EDGE-ON: the blade is only one thin bright line, the guard is a small narrow upright lump of gold, no wider than his fist, with one little blue gem sticking out in front of it and one behind it. In the SIDE view no wing is spread to the front or back in frames 4-13, there is NO sunburst and NO fan of feathers there. In frames 13-15 the sword rolls back by 90 degrees while it is lowered. In stance (frames 1 and 16) it is the other way round: side camera broad face with wide wings, front camera thin edge.

Continuous action. He loads the silver leg, takes one short green-foot step and sinks between both feet as the hilt sweeps inward and up. The elbows fold and wrists roll together, bringing the blade up like a wall in front of chest and helmet. Never behind head or shoulder. He arrests its weight without rebound, holds for eight frames, then reverses smoothly into noble calm. Hips, chest, shoulders, elbows, wrists and head act together. Keep gaze level. At 3 and 14 correct the storyboard crop. SIDE shows full horizontal blade through its point. FRONT looks straight down the blade at a short bright tip over a narrow upright golden guard and blue gem, clearly visible before the joined black and green fists at belly height. Same body scale and crouch depth in both views. Sword visible in both views every frame.

Frame | Body and feet | Sword and cloth
---|---|---
01 | Upright, balanced on both feet, green foot slightly ahead | Right hand low by right thigh, point forward-down, left fist relaxed. Cape hangs heavy.
02 | Flex right ankle and knee, hips descend, green boot skims forward | Right elbow bends, hilt draws inward, green hand approaches, roll begins. Cape lags.
03 | Knees bend deeper, green heel lands ahead, chest inclines from hips | Both fists meet at belly, black nearest guard, green toward pommel. Point straight forward, end-on in front.
04 | Both soles flat, pelvis settles between feet, chin tucks slightly | Blade rises steeply forward through mid-turn, side wings already visually compressed. Finish roll into 05.
05 | Low firm brace, knees tracking toes, shoulders down, elbows bent | Lock both fists at belly center, black above green. Vertical blade centered over visor in front, clear of face in profile. Cape trails back.
06 | Maintain 05 exactly | Sword and hands frozen. Cape hem settles a hair.
07 | Same planted brace | Same sword. Last tiny fold settles.
08 | Same brace, chest expands a hair | Keep grip, wings and tip pixel-still.
09 | Same brace, breath suspended | Hold 05 silhouette and weapon exactly.
10 | Same brace, chest eases a hair | Sword motionless. Barely perceptible cape movement.
11 | Both knees stay loaded | Same locked defense, no drift.
12 | Last full frame of low brace | Hold 05 unchanged through this beat.
13 | Both soles still flat, ease pressure through elbows | Begin lowering and reverse roll from upright, still edge-on in side. Cape hangs low.
14 | Stay crouched, shift load back onto silver foot | Both hands guide point straight forward through horizontal, full side length and bright end-on front tip as in 03.
15 | Extend hips and knees, recover green boot to original slight lead | Complete reverse roll, green fist releases, right hand returns beside thigh, point forward-down. Cape follows.
16 | Duplicate 01 exactly, both feet grounded | Identical ready sword, relaxed left fist and settled cape. Stop.
```

## Whirl_right.gif

```text
WhirlC — Whirlwind, grounded version A. Create ONE animated GIF, 16 frames at 70 ms each, play once. One continuous shot of one heavy knight making one explosive 360-degree spinning BACKHAND cut. Make each frame a precise, stylish key pose for a commercial action MMORPG animator.

Image 2 shows the exact drawing style and ready stance in side view (left) and front view (right). Start and end on the left drawing. Image 3 is the storyboard of this view, its 16 panels numbered in reading order. Frame k of the GIF is panel k: same pose, same turn of the body, same height, same sword direction, made into ONE continuous evenly timed film. Omit the numbers. Corrections override the board. Join 4 and 5 smoothly with identical figure scale and ground line. The GREEN left foot plants in 5 and stays anchored through the lunge. The silver foot is airborne in 5–10. Blade in 12–14 projects at half length.

DIRECTION IS THE MOST IMPORTANT POINT: he turns to HIS RIGHT, clockwise from above: from the stance his RIGHT shoulder goes BACK and his green LEFT shoulder comes FORWARD. The sword is always ahead of the turn, back of the hand leading.

Compress like a drawn bow, hips sitting back over flexed knees, then drive through the crossing step. Hips lead, then chest, then arm, the blade whips through last and stays ahead of the rotating chest. Keep the visor on the enemy as long as possible, then snap the head around first to reacquire him. Pivot on the ball of the green foot while the silver boot hooks low behind. Open the tight spiral into one long line of force from green toes through hips to sword fist. Catch the weight on the silver foot, sink and freeze proudly for three frames. The crimson cape traces a second big arc half a beat late. Strong silhouettes readable in pure black, elegant weight and power, no jump.

TURN TABLE — Side camera. Blade horizontal from 3 to 13 as the extension of the arm, still horizontal in 14. Heights measure floor to helmet crest relative to standing height.

| Frame | Body, feet and sword |
|---|---|
| 1 | Stance facing screen right. Upright, noble and calm, weight on both feet, green left foot slightly ahead, sword held low in the right hand beside his right leg, tip forward and down, left hand a relaxed fist. |
| 2 | Coil begins. Knees soften, pelvis drops, chest winds to HIS LEFT away from the camera. Draw the right elbow in and roll the grip. Helmet still looks screen right. |
| 3 | Sink deeper, sword hand crossed in front of the belly to the left hip, blade wrapped behind his left side, pointing back to screen left and away, mostly hidden by the body. |
| 4 | Deepest coil, helmet at 75%, still looking screen right. Fold at hips and knees, chest wound away, right fist tight to left hip. Only a sliver of horizontal blade peeks out left. Load the silver foot for push-off. |
| 5 | Release facing screen right. GREEN left foot steps across in front of the silver foot, toes turned in, catches weight on the ball. Silver toes clear floor. Arm shoots forward, blade straight to screen RIGHT, full length. |
| 6 | Turned 50 degrees TOWARD the camera, three-quarter FRONT view, blade almost straight at the camera, short. Green heel free to rotate, silver knee bent and trailing. |
| 7 | Turned 100 degrees, he faces THE CAMERA, green limbs on screen right, sword arm stretched to screen LEFT, blade to screen left and toward the camera, two thirds length. Silver boot sweeps low. |
| 8 | Turned 155 degrees, three-quarter front facing SCREEN LEFT, green left side near the camera, blade to screen LEFT, nearly full length. Helmet at 90%. Silver leg hooks behind the green pivot. |
| 9 | Turned 210 degrees, back three-quarter facing left and away, cape visible, blade away from the camera, hidden behind him. Silver foot circles just above floor. Head leads the return. |
| 10 | Turned 265 degrees, his BACK and the cape to the camera, blade to screen RIGHT, full length. Green arm opens left. Silver boot swings clear to the right, still airborne. |
| 11 | Turned 315 degrees, back three-quarter facing right and away, blade to screen right and toward the camera, half length. Silver foot lands FAR IN FRONT of him, knee starts absorbing the impact. |
| 12 | Turned 360 degrees, profile facing screen right again, extremely long low lunge from screen left (green back foot) to screen right (silver front foot), chest three-quarter to the camera, arm stretched forward and out to his right, blade to screen right and toward the camera, half length. Helmet at 72%, silver knee bent over front foot, GREEN LEFT leg stretched straight behind, green arm stretched back as counterweight. |
| 13 | Hold frame 12 exactly at 72%, proud and dangerous, half-length projection. Cape hem continues its sweep. |
| 14 | Same frozen finish at 72%, blade still half length. Only the cape settles. |
| 15 | Arm lowers, wrist rolls the sword back to vertical plane. Push through the silver foot to rise, gather feet with a recovery step, draw green fist in. |
| 16 | Exact duplicate of frame 1, feet gathered into his own ready stance, cape at rest. |

Camera: pure RIGHT-SIDE orthographic view: he faces and moves toward screen right, his right arm with the sword and his right leg are nearest to the camera in stance. Locked camera, no zoom or pan, whole body, both feet, whole cape and whole sword inside the picture in every frame with an empty margin on all sides (standing body height about 62 percent of the picture height), constant body size, fixed floor line, planted feet do not slide.

Character: Image 1, top row, is a neutral model sheet (front, right side, back, left side) and shows ONLY his look; its spread arms are no pose to copy. Silver and gold plate armor, crested helmet, crimson cape, one longsword in his RIGHT hand, no shield, no scabbard. LEFT arm and LEFT leg are painted green as a marker in every frame, the right limbs never.

SWORD, very important: Image 1, bottom row, shows it: first at true size next to the knight, then enlarged from its broad face, from its thin edge, and from the tip. It is FLAT: the blade and the winged golden guard lie in one plane. In his stance and in every vertical or diagonal cut this plane is the vertical front-back plane of his body, because the edge leads the cut. So the SIDE camera sees the broad face with the wide winged guard, and the FRONT camera sees ONLY THE THIN EDGE: the blade is one thin bright line and the guard a narrow strip with a small blue gem on each side, never a wide sunburst, never the broad blue blade. When the blade points at the front camera it is foreshortened to a short thin line or just the narrow guard strip with a bright tip. From the coil to the end of the finishing pose the edge also leads, so the plane of the sword is horizontal like a table: both cameras then see only the thin edge, a thin horizontal line with a narrow horizontal guard, except when the blade is seen from the tip. The sword rolls smoothly between stance and cut. Its real length never changes. In the stance the blade points forward and down inside the front-back plane, so the front camera sees it hanging straight down beside his right leg, never slanting out to the side.

FRONT VIEW IS EXACTLY STRAIGHT: one vertical center line runs through helmet crest, neck, chest emblem, belt buckle and midway between the feet. In the stance nothing is turned or tilted to one side. This describes the stance reference only. The camera stays fixed as the knight turns.

Exactly two arms and two legs, one sword with one blade, correct joints, hand always closed around the grip. Green left leg and silver right leg never swap between neighbouring frames. The whole body acts: hips, chest, shoulders, elbow, wrist and head all take part, weight shifts are visible, nothing is a stiff statue with moving limbs.

One perfectly flat grey background (#c0c0c0). No motion blur, trails, glow, dust, ground shadow, text or extra objects. The cape never hides the arms or the sword.
```

## Whirl_front.gif

```text
WhirlC • Whirlwind • Version A grounded. Create ONE animated GIF, 16 consecutive frames at 70 ms each, play once. One knight performing one explosive full 360° spinning BACKHAND cut. This is front-view keyframe reference for a 3D animator. Match image 2’s finely painted realistic fantasy RPG rendering, crisp articulated plates, controlled metallic highlights, gold sun insignia and embroidered crimson cloth. Use its right-hand figure for the identical starting and ending pose. Image 3 is the finished RIGHT-SIDE view of this very performance, 16 frames in reading order. Frame k is the same instant and same 3D pose as frame k there, filmed from the front. Screen right there is toward the camera here. Image 4 is the front storyboard in reading order. Keep pose, turn, height and sword of every drawn panel subject to the corrections in the table. Fully draw 5, 6 and 11. Never render guide lettering or numbers.

DIRECTION IS THE MOST IMPORTANT POINT. He turns to HIS RIGHT, clockwise from above: from the stance his RIGHT shoulder goes BACK and his green LEFT shoulder comes FORWARD. The sword is always ahead of the turn, back of the hand leading. Drive a single continuous sweep through everybody around him. Compress slowly into a tight spring, cross-step, then drive the pelvis around over the planted green forefoot. The chest follows the hips, then shoulder, elbow and wrist unfold, the blade whips through last into a long clean radius. Spot the enemy as long as the neck allows, then snap the helmet around first to reacquire him. The silver leg hooks low behind and swings through to catch his weight far forward. Brake hard into a proud, dangerous three-frame freeze. The cape sweeps a second great arc half a beat late. Powerful, grounded, elegant heavy plate, strong whole-body line of action, silhouettes readable in pure black, extreme compression versus extension. No jump or flourish.

TURN TABLE • front camera • blade horizontal from 3 to 13 as the extension of the arm, still level through 14. Height is crest above floor relative to standing. Directions describe the projected blade from fist to point.

Frame | Height and support | Chest and action | Hand and blade
---|---|---|---
01 | 100%, both feet weighted, green left slightly ahead | Stance facing the camera, upright noble calm, green fist relaxed | Right hand low beside right thigh, tip forward and down, projects straight down.
02 | 95%, both knees soften, green slightly ahead, load silver | Begin winding chest to HIS LEFT (screen right), helmet still looks at camera, green fist draws in | Right elbow bends, hand rises inward to belt, blade sweeps down-right and rolls toward level.
03 | 85%, sit back over silver, green heel light, feet still staggered | Chest turns deeper screen right, visor front, green fist at ribs | Sword hand crossed in front of belly to left hip, level blade wraps around his left side pointing screen right and away.
04 | 75%, deepest tight crouch, silver bears weight, green poised to cross | Chest fully wound to HIS LEFT, back inclined from hips, helmet still looks at camera | Fist tight at left hip, elbow folded, blade horizontal screen right and away, strongly shortened.
05 | 82%, GREEN left foot steps across IN FRONT toes turned in, planted flat right below his body a little crossed to screen left, carries ALL weight. SILVER right leg BEHIND it, knee bent, heel up in air, silver shin and foot mostly hidden behind green leg | Release facing camera, hips fire, breastplate squares | Fist punches out at chest height, blade points straight at camera, only guard and tip.
06 | 86%, pivot on ball of same planted green foot, silver foot in air behind on screen right of green leg | Turned 50 degrees toward SCREEN LEFT, three-quarter front facing left, green shoulder comes forward | Right fist at shoulder height, blade to screen LEFT, nearly full length.
07 | 89%, green ball fixed, bent silver leg hooks low behind clear of floor | Turned 100, profile facing SCREEN LEFT, GREEN left side near camera, green arm opens behind | Sword fist at shoulder height, blade to screen left and away, two thirds.
08 | 90%, highest turning beat, pivot on green ball, silver toes skim through air behind | Turned 155, back three-quarter facing left and away, cape bellies outward, helmet snaps ahead | Right hand high at shoulder, blade away from camera, short, a little to screen right.
09 | 88%, flex green support knee, silver foot still airborne circling low | Turned 210, his BACK and the cape, gold sun visible, green arm counterbalances | Fist shoulder high outside cape, blade to screen RIGHT, full length.
10 | 86%, pivot on green ball, silver knee leads through, silver foot reaching forward still OFF floor | Turned 265, profile facing SCREEN RIGHT, silver right side near camera, helmet leads home | Sword fist upper chest high, blade toward camera, short.
11 | 81%, silver foot lands FAR IN FRONT close to camera, green foot far behind, begin bending silver knee | Turned 315, three-quarter front facing right, visor finds enemy, pelvis brakes | Fist shoulder high, blade to screen left and toward camera, half length.
12 | 72%, drop into extremely long low lunge STRAIGHT TOWARD THE CAMERA. Silver front foot big and low in picture right under helmet, silver knee bent over it. GREEN LEFT leg stretched straight out directly behind, foreshortened and small, green foot far away only a little to screen right. NOT a wide side stance | Turned 360, facing camera again, chest lifted, green arm stretched back as counterweight | Sword arm stretched to screen LEFT and a little toward camera at shoulder height, blade to screen LEFT nearly full length. Lock the hit.
13 | 72%, same silver front knee loaded, straight green leg far back in depth | Hold identical front-facing finish, only cape swings on, hem fans screen left | Identical shoulder-high fist and long horizontal edge screen left.
14 | 72%, identical deep silver-forward lunge, green foot distant nearly hidden behind | Third frozen frame facing camera, proud still visor, cape curls and settles | Same unwavering extended arm and level blade screen left.
15 | 88%, push up through silver foot, green back foot steps in, silver still ahead | Chest rises square to camera, green elbow gathers in | Sword hand lowers to hip, blade rolls down and forward, briefly projects down-left.
16 | 100%, feet come together to original spacing, green slightly ahead, weight even | Exact duplicate of 01, straight front, calm, cape settled, relaxed left fist | Right hand low beside right thigh, blade hangs straight down in projection.

Camera: pure FRONT orthographic view: he faces and moves straight toward the camera, his right arm with the sword is on screen left, his green left arm and leg on screen right in stance. Locked camera, no zoom or pan, whole body, both feet, whole cape and whole sword inside the picture in every frame with an empty margin on all sides (standing body height about 62 percent of the picture height), constant body size, fixed floor line, planted feet do not slide. FRONT VIEW IS EXACTLY STRAIGHT: one vertical center line runs through helmet crest, neck, chest emblem, belt buckle and midway between the feet. In the stance nothing is turned or tilted to one side.

Character: Image 1, top row, is a neutral model sheet (front, right side, back, left side) and shows ONLY his look. Its spread arms are no pose to copy. Silver and gold plate armor, crested helmet, crimson cape, one longsword in his RIGHT hand, no shield, no scabbard. LEFT arm and LEFT leg are painted green as a marker in every frame, the right limbs never.

SWORD, very important: Image 1, bottom row, shows it: first at true size next to the knight, then enlarged from its broad face, from its thin edge, and from the tip. It is FLAT: the blade and the winged golden guard lie in one plane. In his stance and in every vertical or diagonal cut this plane is the vertical front-back plane of his body, because the edge leads the cut. So the SIDE camera sees the broad face with the wide winged guard, and the FRONT camera sees ONLY THE THIN EDGE: the blade is one thin bright line and the guard a narrow strip with a small blue gem on each side, never a wide sunburst, never the broad blue blade. When the blade points at the front camera it is foreshortened to a short thin line or just the narrow guard strip with a bright tip. From the coil to the end of the finishing pose the edge also leads, so the plane of the sword is horizontal like a table: both cameras then see only the thin edge, a thin horizontal line with a narrow horizontal guard, except when the blade is seen from the tip. The sword rolls smoothly between stance and cut. Its real length never changes. In the stance the blade points forward and down inside the front-back plane, so the front camera sees it hanging straight down beside his right leg, never slanting out to the side.

Exactly two arms and two legs, one sword with one blade, correct joints, hand always closed around the grip. Green left leg and silver right leg never swap between neighbouring frames. Never a third leg. The whole body acts: hips, chest, shoulders, elbow, wrist and head all take part, weight shifts are visible, nothing is a stiff statue with moving limbs. One perfectly flat grey background (#c0c0c0). No motion blur, trails, glow, dust, ground shadow, text or extra objects. The cape never hides the arms or the sword.
```

## Hamstring_right.gif

```text
HamB • Hamstring, version B • Knee slide. Create ONE animated GIF, 16 frames at 65 ms each, play once. One continuous right-side shot for a 3D animator to study frame by frame. One knight performs one long low lunge and one wide one-handed BACKHAND cut just above the floor at an unseen enemy’s legs.

Image 2 shows his own ready stance and the exact drawing style, in side view (left) and front view (right). Start and end on the left drawing. Image 3 is the approved storyboard of this view, its 16 panels numbered in reading order. Frame k of the GIF is panel k: same pose, same turn of the body, same height, same sword direction, made into ONE continuous evenly timed film. Ignore loose blade fragments at panel edges belonging to neighbours. Reconstruct the full silhouette inside each frame. Correct the oversized blurred silver foot in 5 to normal size and sharp focus. Lean the torso back a little in 10–13. Follow the written sweep and floor contacts precisely wherever the board is ambiguous.

DIRECTION IS THE MOST IMPORTANT POINT: the cut goes from HIS LOWER LEFT to HIS LOWER RIGHT, back of the sword hand leading. The blade is never on his right side before the hit and never on his left side after it. The sword never rises above the hip between 4 and 13.

From stillness he folds tight over the loaded green leg, drawing the silver elbow across his belly. He drives his pelvis under the enemy’s guard, sending the silver heel far ahead. The landing catches his weight as the green knee and shin skim the floor. The hips unwind first, the breastplate follows, the shoulder draws the elbow through, then the wrist releases the blade last in a huge low half circle. His green arm reaches back and out for balance. The visor tracks the enemy as long as possible and snaps back on target first. The crimson cape describes a second big arc half a beat later, clear of both arms and steel. He arrests the turn in a proud, dangerous kneeling freeze for three frames, then drives up and gathers into guard. Give this heavy knight the elegance and force of a signature action MMORPG skill. One strong line of action, silhouettes legible in solid black, extreme compression into full extension, no acrobatics. Vary spacing to express weight and speed at equal frame times.

SWEEP TABLE, blade almost horizontal with the tip a little lower than the hand, hand and blade at KNEE to SHIN height from 5 to 12: Side camera: 1 stance. 2-3 he sinks, chest winds to HIS LEFT (away from the camera), sword hand crosses in front of the belly to the left hip. 4 coil: blade low behind his left side, pointing to screen LEFT and away, half hidden by the legs. 5 silver foot shoots forward, blade still back and away. 6 foot lands, blade straight away from the camera, hidden, fist in front of the left shin. 7 blade forward and away, half length to screen right. 8 HIT: arm stretched, blade straight forward to screen RIGHT, full length, just above the floor. 9 blade forward and toward the camera, half length to screen right. 10 blade straight toward the camera, only guard and tip. 11-13 finishing pose held: arm stretched out to his right and a little back, blade toward the camera and to screen LEFT, half length, chest opened toward the camera. 14 rises, the wrist flicks the blade down. 15 steps back. 16 stance.

Frame | Body mechanics and timing | Sword projection
---|---|---
01 | Upright, noble and calm, weight on both feet, green left foot slightly ahead, left hand a relaxed fist | Low beside right leg, tip forward and down
02 | Soften ankles and knees, settle onto green foot, visor steady | Right fist starts across belly, forearm rolls
03 | Fold deeper, turn ribs away, draw right shoulder forward | Fist reaches left hip, blade turns edge-on
04 | Tightest coil, crest at 78% of standing height above floor | Low left and away, partly behind legs
05 | Drive off green toes, silver heel shoots forward just clear of floor, cape lags | Back and away at shin level
06 | Silver right foot lands far forward, knee bent. Green left knee and shin contact floor and stay down through 13 | Fist before left shin, blade hidden pointing away
07 | Hips lead the opening, shoulders still wound, crest reaches 56% of standing height and stays there through 13 | Forward and away, half length right
08 | HIT. Reach through shoulder and elbow, long diagonal from trailing green side to leading knuckles | Full thin line screen right just clear of floor
09 | Chest catches up, right shoulder sweeps toward viewer, cape fans behind | Half length right toward viewer
10 | Brake through planted silver sole and grounded green shin, sternum lifted, slight backward lean | End-on, guard and bright tip only
11 | Lock the kneeling finish, chest open, visor on enemy, right arm wide and slightly back | Toward viewer and screen left, half length
12 | Repeat 11 exactly, same low proud silhouette | Identical
13 | Repeat 11 exactly, complete the three-frame freeze | Identical
14 | Press through silver foot, tuck green toes, lift green knee and hips | Flick tip down, roll broad face into view
15 | Bring back foot under body, step back and stack ribs over pelvis, cape drops | Recover forward-down beside right thigh
16 | Match 01 exactly, same placement, balance, relaxed fist and cape | Same ready angle as 01

Camera: pure RIGHT-SIDE orthographic view: he faces and moves toward screen right, his right arm with the sword and his right leg are nearest to the camera. Locked camera, no zoom or pan, whole body, whole cape and whole sword inside the picture in every frame with an empty margin on all sides (standing body height about 62 percent of the picture height), constant body size, fixed floor line, planted feet do not slide.

Character: Image 1, top row, is a neutral model sheet (front, right side, back, left side) and shows ONLY his look; its spread arms are no pose to copy. Silver and gold plate armor, crested helmet, crimson cape, one longsword in his RIGHT hand, no shield, no scabbard. LEFT arm and LEFT leg are painted green as a marker in every frame, the right limbs never.

SWORD, very important: Image 1, bottom row, shows it: first at true size next to the knight, then enlarged from its broad face, from its thin edge, and from the tip. It is FLAT: the blade and the winged golden guard lie in one plane. In his stance and in every vertical or diagonal cut this plane is the vertical front-back plane of his body, because the edge leads the cut. So the SIDE camera sees the broad face with the wide winged guard, and the FRONT camera sees ONLY THE THIN EDGE: the blade is one thin bright line and the guard a narrow strip with a small blue gem on each side, never a wide sunburst, never the broad blue blade. When the blade points at the front camera it is foreshortened to a short thin line or just the narrow guard strip with a bright tip. From the coil to the end of the finishing pose the edge also leads, so the plane of the sword is horizontal like a table: both cameras then see only the thin edge, a thin horizontal line with a narrow horizontal guard, except when the blade is seen from the tip. The sword rolls smoothly between stance and cut. Its real length never changes. In the stance the blade points forward and down inside the front-back plane, so the front camera sees it hanging straight down beside his right leg, never slanting out to the side.

Front reference only, never switch camera. FRONT VIEW IS EXACTLY STRAIGHT: one vertical center line runs through helmet crest, neck, chest emblem, belt buckle and midway between the feet. In the stance nothing is turned or tilted to one side.

Exactly two arms and two legs, one sword with one blade, correct joints, hand always closed around the grip. Green left leg and silver right leg never swap between neighbouring frames.
The whole body acts: hips, chest, shoulders, elbow, wrist and head all take part, weight shifts are visible, nothing is a stiff statue with moving limbs.
One perfectly flat grey background (#c0c0c0). No motion blur, trails, glow, dust, ground shadow, text or extra objects. The cape never hides the arms or the sword.
```

## Hamstring_front.gif

```text
HamB • Hamstring, version B • Knee slide. Create ONE animated GIF, 16 frames at 65 ms each, play once. One continuous, evenly timed front-view shot for a 3D animator to study. One knight, one long low lunge, one wide one-handed BACKHAND cut at the unseen enemy’s shins.

Image 2 shows the exact drawing style and ready stance, side view on the left and front view on the right. Start and end with that right-hand image. Image 3 is the approved storyboard, numbered 1–8 across the top and 9–16 across the bottom. Frame k is panel k. Preserve its pose, body turn, height and sword direction. Reframe each pose with generous space for the complete weapon. Ignore disconnected fragments of neighboring blades or boots. Restore the missing blade in 8 and 9. In 8 show a narrow horizontal golden guard in front of the black glove and a short bright tip in front of it low between the knees. In 9 retain that tip-facing detail as the blade swings out toward screen left.

DIRECTION IS THE MOST IMPORTANT POINT. The cut goes from HIS LOWER LEFT to HIS LOWER RIGHT, back of the sword hand leading. The blade is never on his right side before the hit and never on his left side after it. The sword never rises above the hip between 4 and 13.

He sinks into a tight cross-body coil, drives off the green foot and dives under the guard. The silver boot races ahead of the pelvis. He absorbs the landing through a bent right knee as the green knee and shin skim forward along the floor. He leans slightly back, hips leading the turn, chest unwinding next, elbow opening, blade whipping through last in a huge low half circle. The green arm reaches back and out as a counterweight. The visor tracks the enemy as long as possible and snaps back to target first. The crimson cape follows half a beat late in a second broad arc behind the limbs. Strike a proud, dangerous kneeling silhouette and freeze for three frames. Drive up through the silver heel and recover to calm readiness. Noble heavy plate, grounded power, elegant restraint. One strong line of action, readable in solid black, extreme compression to full extension.

SWEEP TABLE, blade almost horizontal with the tip a little lower than the hand, hand and blade at KNEE to SHIN height from 5 to 12. Front camera.

Frame | Continuous body action | Sword projection
1 | Upright, weight on both feet, green left foot slightly ahead, left hand a relaxed fist | Stance, low beside right leg, tip forward and down.
2 | He sinks, chest winds to HIS LEFT (screen right) | Right elbow bends, sword hand starts crossing in front of the belly.
3 | Knees flex deeper, weight loads the green foot, silver shoulder comes forward | Sword hand crosses to the left hip, wrist rolls the edge flat.
4 | Tightest coil, helmet at 78 percent of standing height | Blade low beside his left leg, pointing to screen RIGHT and away.
5 | Silver foot shoots toward the camera, sole visible, green knee descending | Blade to screen RIGHT and away, two thirds.
6 | Silver right foot lands far forward, knee bent. Green left knee and shin contact the floor. Hips start opening | Blade straight to screen RIGHT, full length, close to the floor.
7 | Helmet settles at 56 percent of standing height. Chest follows hips, green arm fans back | Blade right and toward the camera, two thirds.
8 | HIT. Back of black glove drives through center, shoulder reaching forward | Blade straight at the camera, only guard and tip, low in the middle.
9 | Chest twists open to his right, silver elbow extends past the forward knee | Blade to screen LEFT and toward the camera, two thirds.
10 | Full release, arms spread in opposition, cape catches up | Blade straight to screen LEFT, full length, close to the floor.
11 | Freeze kneeling, chest opened to screen left, visor on enemy | Arm stretched out to screen LEFT and a little away, blade two thirds length to the lower left of the picture.
12 | Hold frame 11 exactly | Same arm, guard and tip.
13 | Hold frame 11 exactly, green knee and shin still grounded | Same low finish.
14 | Press through front foot, lift green knee, rise and square shoulders | Wrist flicks the blade down.
15 | Steps back, back foot under the body, cape settling | Sword returns beside silver leg.
16 | Exact duplicate of frame 1 | Stance.

Keep the green knee and shin on the floor from 6 through 13 and helmet at 56 percent of standing height from 7 through 13. Measure helmet height from the floor. The whole body acts, including hips, chest, shoulders, elbow, wrist and head. Show weight transfer through the joints.

Camera: pure FRONT orthographic view. He faces and moves straight toward the camera, his right arm with the sword is on screen left, his green left arm and leg on screen right. Locked camera, no zoom or pan, whole body, whole cape and whole sword inside the picture in every frame with an empty margin on all sides (standing body height about 62 percent of the picture height), constant body size, fixed floor line, planted feet do not slide.

Character: Image 1, top row, is a neutral model sheet (front, right side, back, left side) and shows ONLY his look. Its spread arms are no pose to copy. Silver and gold plate armor, crested helmet, crimson cape, one longsword in his RIGHT hand, no shield, no scabbard. LEFT arm and LEFT leg are painted green as a marker in every frame, the right limbs never.

SWORD, very important: Image 1, bottom row, shows it first at true size next to the knight, then enlarged from its broad face, from its thin edge, and from the tip. It is FLAT. The blade and the winged golden guard lie in one plane. In his stance and in every vertical or diagonal cut this plane is the vertical front-back plane of his body, because the edge leads the cut. So the SIDE camera sees the broad face with the wide winged guard, and the FRONT camera sees ONLY THE THIN EDGE: the blade is one thin bright line and the guard a narrow strip with a small blue gem on each side, never a wide sunburst, never the broad blue blade. When the blade points at the front camera it is foreshortened to a short thin line or just the narrow guard strip with a bright tip. From the coil to the end of the finishing pose the edge also leads, so the plane of the sword is horizontal like a table. Both cameras then see only the thin edge, a thin horizontal line with a narrow horizontal guard, except when the blade is seen from the tip. The sword rolls smoothly between stance and cut. Its real length never changes. In the stance the blade points forward and down inside the front-back plane, so the front camera sees it hanging straight down beside his right leg, never slanting out to the side.

FRONT VIEW IS EXACTLY STRAIGHT. One vertical center line runs through helmet crest, neck, chest emblem, belt buckle and midway between the feet. In the stance nothing is turned or tilted to one side.

Exactly two arms and two legs, one sword with one blade, correct joints, hand always closed around the grip. Green left leg and silver right leg never swap between neighbouring frames.

One perfectly flat grey background (#c0c0c0). No motion blur, trails, glow, dust, ground shadow, text or extra objects. The cape never hides the arms or the sword.
```

## Fury_both.gif

```text
FURY | One 1.6-second action MMORPG animation study for a 3D animator. Play once, 16 frames at 100 ms each. Each frame is a complete 2:1 landscape picture containing exactly TWO synchronized views of the SAME knight. Match image 2's precise painted game-render style, proportions, materials and ready pose. Frame 16 duplicates frame 1 exactly.

Lock both orthographic cameras. Center each full body in its own half at the same scale, standing height about 75% of picture height, soles on one fixed invisible floor line. LEFT HALF is pure RIGHT-SIDE profile facing and moving screen right, silver right leg and sword arm nearest camera. RIGHT HALF is pure FRONT facing and moving directly toward camera, sword arm on screen left, green arm and leg on screen right. Front is exactly straight throughout. One vertical center line passes through crest, neck, chest emblem, belt buckle and midpoint between feet. No sideways tilt or turn in ready. Both cameras film one performance at the same instant. Match crouch height, leading foot, knee flexion, hand heights, blade direction in space, chest rotation and cape energy. No zoom, pan, sliding feet, resizing, cropping or crossing the halfway boundary. Keep the entire sword inside its half even at full extension.

Image 1 top row shows appearance only, front, right side, back, left side. Ignore its spread-arm pose. Silver and gold plate, crested helmet, crimson cape, one longsword in RIGHT hand, no shield or scabbard. Paint anatomical LEFT arm and LEFT leg green throughout, never the right limbs. Exactly two arms and two legs per knight, correct joints, no swaps. Right hand always closed around the grip. Left hand stays a fist, tightening for the roar.

Image 1 bottom row shows true sword scale beside the knight, then enlarged broad face, thin edge and tip. One rigid blade of constant real length. Flat blade and winged golden guard share one plane. In ready and every vertical or diagonal cut the edge leads and this plane is the body's vertical front-back plane. SIDE sees broad face and wide winged guard. FRONT sees ONLY a thin bright line and narrow guard strip with a small blue gem on each side, never a wide sunburst or broad blue blade. Pointed toward camera it foreshortens to a short thin line or narrow guard strip and bright tip. Only when raised out to his side may the front see the broad face. For this roar keep the point pitched forward and down even as the arm opens wide, edge-on from front, hanging vertically below the right fist without outward slant. Keep tip clear of floor and body.

He compresses like a heavy athlete taking a sharp breath, drives through both soles, then throws his breastplate and both arms wide and roars skyward. Sustain the arch with tiny muscular pulses before a long exhale brings him home. Hips lead the rise, sternum follows, helmet tips back last. Shoulder blades draw together, elbows stay soft, wrists control the blade. In profile show the open arms foreshortened with elbows drawn behind the ribs. Cape follows the shoulders with a delayed wave, always behind arms and sword. Both boots stay planted, green left slightly ahead, knees tracking toes. No strike or step.

Frame | Continuous action in both views
---|---
01 | Image 2 ready. Upright, noble, calm, weight even, sword low beside right thigh pointing forward and down, left fist relaxed.
02 | Inhale. Knees unlock, hips ease back, chin dips, green fist tightens and both elbows begin folding.
03 | Sink quickly through ankles and knees. Hinge forward, round shoulders, draw fists toward lower ribs, bring sword point slightly forward to clear ground.
04 | Deepest coil. Hips low and back, knees bent about 65 degrees, visor bowed, elbows tucked, fists close to waist, cape settles into folds.
05 | Push through both feet. Pelvis rises first, knees start extending, chest still curled, elbows peel outward, head stays low.
06 | Explode upward. Hips come under ribs, chest sweeps forward and up, elbows drive wide and back, hands separate fast, visor passes level.
07 | Hit the roar. Legs tall with soft knees, breastplate thrust high, upper back arched, visor pitched 45 degrees skyward, arms flung wide just below shoulder level, fists hard, cape hem lagging.
08 | Reach maximum expansion. Lift chin a little farther, draw shoulders back, open elbows another few degrees, cape billows back.
09 | Sustain roar. Tiny recoil through knees and ribs, fists dip a finger width, visor still skyward, cape wave reaches hem.
10 | Second surge. Sternum lifts again, elbows quiver upward, grip stays locked, feet heavy.
11 | Hold wide. Small shudder down through shoulders and wrists, head still back, cape begins falling.
12 | Final pulse. Chest swells once more, fists lift slightly, then tension releases at the neck.
13 | Exhale. Chin lowers halfway, ribs settle over pelvis, elbows soften and descend, knees absorb the release.
14 | Visor returns level. Arms sweep inward past waist, sword hand lowers beside hip, blade steepens toward ready, cape swings in.
15 | Settle weight evenly, straighten to noble posture, ease left fist and shoulders, sword reaches ready angle, last cape fold falls.
16 | Exact duplicate of frame 01 in both views, completely calm.

Perfectly flat opaque grey #c0c0c0 throughout. Crisp readable silhouettes. No divider, text, frame numbers, motion blur, trails, glow, dust, ground shadow or extra objects.
```

## Hit_both.gif

```text
Animate ONE single-play GIF, 9 frames at 40 ms each. Hit reaction for a 3D animator to study frame by frame. Match image 2 exactly for drawing style, proportions, rendering and ready stance in both views. Duplicate frame 1 exactly for frame 9.

A heavy unseen frontal blow drives the breastplate and helmet back together without warning. The hips lag, then drop as the knees give. The planted rear silver right foot catches his weight. He arrests the fall, pulls his head and ribs forward over his base, then drives through the right boot to regain his noble composure. One sharp continuous action. No windup, attack, second hit or extra bounce. The sword has weight and follows the hand with a slight angular delay. The cape hem follows the shoulders a beat late.

| Frame | Continuous performance in both cameras |
|---|---|
| 1 · 0 ms | Image 2 ready stance. Upright, noble, calm, weight on both feet, green left foot slightly ahead. Right hand low beside right thigh, blade forward and down, relaxed left fist. |
| 2 · 40 ms | Impact. Snap sternum and helmet backward together, chest pitched back 14°, chin kicked up. Belt barely moves. Knees unlock. Shoulders recoil away from the lagging fists. Cape hem stays put. |
| 3 · 80 ms | Maximum recoil. Chest 24° back, visor angled up, shoulders behind belt. Hips sink back, knees bend. Green fist floats forward toward waist height. Right elbow flexes, lifting grip slightly as blade swings to 35° below horizontal. |
| 4 · 120 ms | Catch. Load the flat silver right boot heavily, right knee flexing over toes. Green boot stays ahead and light. Pelvis drops, chest brakes to 12° back, chin starts down. Grip near hip, blade 25° down. Cape billows behind. |
| 5 · 160 ms | Deepest compression. Crest about 15% lower than ready. Hips low, both knees bent, ribs come upright, chin tucked. Left fist braces near lower ribs. Right wrist keeps tip clear of floor. Cape hem reaches furthest back. |
| 6 · 200 ms | Reverse direction from the ground. Press right sole down, bring belt forward between feet, torso inclined 8° forward, visor levels. Knees begin extending. Elbows draw in, blade settles to 32° down. |
| 7 · 240 ms | Rise decisively through both legs. Chest lifts, shoulders settle over hips. Fists descend, right elbow opens, blade 43° down. Cape folds fall inward. |
| 8 · 280 ms | Nearly tall, weight equal again. Last softness in knees, left fist relaxes, sword eases to its resting angle. Small residual movement in cape hem. |
| 9 · 320 ms | Exact copy of frame 1. Hold the recovered stance and end playback. |

Landscape canvas 2:1 per frame. TWO figures of the SAME knight side by side, same size and floor line, centered in separate halves, never crossing the midpoint. LEFT HALF is pure RIGHT-SIDE orthographic, facing and moving forward toward screen right, recoil toward screen left. Right sword arm and right leg nearest camera. RIGHT HALF is pure FRONT orthographic, facing and moving forward straight toward camera, recoiling away. Sword arm on screen left, green left arm and leg on screen right. Two cameras filming ONE performance at the same instant. Match crouch height, leading foot, knee bend, hand height, blade direction, chest orientation and cape energy every frame. Standing height about 75% of picture height. Lock scale, floor and cameras. No zoom or pan. Whole body and whole sword always in frame. Both soles stay fixed without sliding.

Front view exactly straight. One vertical center line through helmet crest, neck, chest emblem, belt buckle and midpoint between feet in ready stance. No sideways tilt or turn. Show recoil through pitch, visor angle, foreshortening and compression. No yaw.

Image 1 top row is appearance only, front, right side, back, left side. Ignore spread arms. Silver and gold plate, crested helmet, crimson cape, one longsword in RIGHT hand, no shield or scabbard. Exactly two arms and two legs with correct joints. Anatomical LEFT arm and LEFT leg painted green throughout, right limbs never green. Never swap sides. Right hand always closed around grip.

Image 1 bottom row shows true sword size then enlarged broad face, thin edge and tip. One rigid blade of constant length. Flat blade and winged gold guard share one vertical front-back plane throughout, edge leading as in a vertical or diagonal cut. SIDE sees broad face and wide winged guard. FRONT sees ONLY thin edge, one thin bright vertical line beside right leg and narrow guard strip with small blue gem on each side. Never show wide sunburst or broad blue blade from front. As tip rises toward camera shorten the projected line down to just narrow guard and bright tip if aimed directly at lens. Never slant sideways. In stance the forward-down blade projects straight down from front.

Perfectly flat opaque grey #c0c0c0 everywhere behind figures. No motion blur, trails, glow, dust, ground shadow, text, divider, table or extra objects. Cape never hides arms or sword.
```

## Gather_both.gif

```text
GATHER • Create one animated GIF for a 3D character animator to study. Play once, 16 frames at 150 ms each, 2.4 seconds. Each frame is one landscape 2:1 canvas containing exactly TWO full figures of the SAME knight. Match image 2’s precise painted MMORPG rendering, proportions, armor detail and ready pose in both projections. Duplicate frame 01 exactly for frame 16.

LEFT HALF = pure RIGHT-SIDE orthographic view. He faces and advances toward screen right. His silver right leg and sword arm are nearest the camera. RIGHT HALF = pure FRONT orthographic view. He faces and advances directly toward the camera. His sword arm is on screen left, green left arm and leg on screen right. Two locked cameras filming ONE performance at the same instant. Match crouch height, leading foot, knee flexion, hand heights, blade direction, chest rotation and cape energy on every beat. Center each performance in its own half with room ahead for the entire sword. Never cross the midpoint. Same scale and fixed floor line in both views. Standing height about 75% of picture height. Preserve bone lengths and scale as he kneels. No pan, zoom, perspective, cropping or foot sliding. FRONT VIEW IS EXACTLY STRAIGHT. In ready stance one vertical center line runs through helmet crest, neck, chest emblem, belt buckle and midway between feet. No turn or tilt.

Image 1 top row is a neutral model sheet showing front, right side, back and left side for appearance only. Ignore spread arms. Silver and gold plate, crested helmet, crimson cape, one longsword in RIGHT hand, no shield or scabbard. His anatomical LEFT arm through fingertips and LEFT leg through boot stay green throughout. Right limbs never green. Exactly two arms, two legs, correct joints, no swaps between frames. Right hand always closed around grip.

Image 1 bottom row shows true sword size beside knight, then enlarged broad face, thin edge and tip. One rigid blade of constant real length. Blade and winged gold guard are FLAT in one plane. Keep that plane vertical and front-to-back throughout, as in stance and edge-leading vertical or diagonal cuts. SIDE sees broad face and wide winged guard. FRONT sees ONLY THE THIN EDGE, a thin bright line and narrow guard strip with a small blue gem on each side, never a wide sunburst or broad blue blade. In stance the tip points forward and down, projecting straight down beside his right leg in front view, never slanting sideways. As he lowers, draw the right elbow back and keep the fist outboard of the right thigh. Ease the tip toward horizontal to clear the ground. Front projection shortens to a tiny vertical line or just narrow guard and bright tip as it points toward camera. Keep the sword low, clear of both legs and the picking hand, never supporting weight.

Play one continuous measured action. He sights herbs, steps with green left foot, sinks onto silver right knee, plucks twice beside the outside of the green boot, then rises and steps back into guard. Convey invisible stems entirely through finger contact and resistance. Keep a long dignified straight back, hinging at hips for reach. Let pelvis lead weight transfers, chest follow, shoulders glide, elbows and wrists articulate, and gaze anticipate each contact. Cape trails changes of speed, folds behind him on landing and settles without hiding arms or sword. Each pluck has a distinct low pinch and upward recoil. Timing table is direction only. Render no labels.

Frame | Lower body and balance | Upper body and action
---|---|---
01 | Weight even, green left foot slightly ahead | Noble upright calm guard exactly as image 2, relaxed left fist, sword low beside right leg, tip forward and down.
02 | Soften knees, load silver right foot, free left heel | Visor dips toward target, left fingers loosen, right elbow eases back.
03 | Green boot swings forward low, heel leading | Hips travel forward, chest tall, left hand floats ahead, cape lags.
04 | Green heel lands a stride ahead and sole plants | Receive weight through left hip, right heel peels up, sword begins to level.
05 | Bend both knees deeply, right toes anchored, right knee descends | Pelvis drops, spine stays long, left elbow unfolds past raised knee, cape lifts behind.
06 | Cushion silver right knee onto floor under hip, green shin near vertical | Settle low, hinge forward from hips, left shoulder reaches outside green knee, sword nearly level.
07 | Right knee and left sole fixed, hips sink toward rear heel | First contact. Visor tracks green thumb and forefinger closing at ground level beside boot, wrist flexed.
08 | Maintain half-kneel, pelvis rocks back slightly | First pluck. Bend left elbow sharply, draw pinched fingers to mid-shin, lift sternum a little.
09 | Shift forward again over planted sole | Open fingers and reach a handbreadth farther ahead, shoulder follows, eyes lead.
10 | Stay grounded on right knee, compress at hips | Second contact. Extend green arm, close thumb and fingers firmly at ground, pause under tension.
11 | Rock back over right knee | Second pluck. Pull closed green hand up to knee height, elbow leads back, chest opens, helmet lifts.
12 | Transfer weight over green midfoot, tuck right toes firmly under | Draw left fist toward hip, brace straight torso over front thigh, keep sword clear.
13 | Press through green heel and rear toes, silver knee lifts free | Hips and shoulders rise together, cape hem trails, tip starts angling down.
14 | Extend left knee, regain height, lower right heel and shift back onto right foot | Straighten hips, raise gaze, lower left fist, restore sword angle.
15 | Lift green boot and step back to original slight lead | Ease upright, shoulders square, right hand settles beside thigh, cape falls into place.
16 | Both feet planted evenly at original marks | Exact copy of frame 01 in both views. End playback.

Perfectly flat opaque grey #c0c0c0 everywhere behind both figures. No visible herbs, props, ground shadow, floor marks, divider, lettering, text, motion blur, trails, glow, dust or extra objects. Crisp stable silhouettes and consistent lighting throughout.
```

## Death_both.gif

```text
Create ONE animated GIF, 16 frames at 150 ms each. Play once and stop on frame 16. Death — Defeated. A noble knight quietly loses strength. The sword slips free first, then both knees give, then one last effort of the green left arm briefly arrests his fall. The elbow folds and he comes to rest asleep-like on his chest. Family-friendly. No enemy, wound or blood. Make the weight and contacts clear enough for a 3D animator to keyframe from each drawing.

Match image 2 exactly for drawing style, proportions and opening pose. Image 1 top row is a neutral model sheet showing front, right side, back and left side for appearance only. Ignore its spread-arm pose. Preserve silver and gold plate, sun emblem, crested helmet, crimson cape with gold trim and one longsword initially in his RIGHT hand. No shield or scabbard. His anatomical LEFT arm and LEFT leg are painted green throughout, including glove and boot. Right limbs never green. Exactly two arms, two legs and one single-bladed sword per view. Correct joints. Never swap limb colors between frames.

Every frame is a landscape 2:1 canvas with TWO equal-sized figures of the SAME knight side by side on the same fixed floor line. Center each performance within its own square half, leaving room for the full forward fall. Never cross the midpoint. LEFT HALF is pure RIGHT-SIDE orthographic, facing and moving screen right, silver right arm, sword and right leg nearest camera. RIGHT HALF is pure FRONT orthographic, facing and moving straight toward camera, sword and right arm on screen left, green left arm and leg on screen right. Exactly straight front stance with one vertical center line through crest, neck, chest emblem, belt buckle and midpoint between feet. No turn or tilt. Keep this camera head-on even when prone, with the helmet closest and the legs receding behind it. Both cameras film ONE performance at the same instant. Match crouch height, leading foot, knee bend, hand height, blade direction, chest rotation and cape energy in every pair. Standing height about 75% of picture height. Locked scale and cameras, no zoom or pan. Whole body and whole sword inside each half throughout. Planted contacts never slide.

Image 1 bottom row shows true sword size beside knight, then enlarged broad face, thin edge and tip. Rigid constant length. Flat blade and winged golden guard share one plane. In stance and any vertical or diagonal cut this is the vertical front-back plane of his body, edge leading. SIDE sees broad face and wide winged guard. FRONT sees ONLY THE THIN EDGE, one thin bright line and narrow guard strip with a small blue gem on each side, never a wide sunburst or broad blue blade. In stance the blade points forward and down, projecting straight down beside his right leg in front view, never slanting outward. As it points toward front camera it shortens in projection to a short thin line or just narrow guard and bright tip. Keep the fallen sword beside his right side, pointing forward along the floor, end-on in front view. Hand closed around grip until release.

Continuous action, one row per instant. Let the hips carry the weight, the chest fold, shoulders yield, elbows and wrists articulate and the helmet follow through. The heavy cape lags, then settles behind the shoulders without concealing either arm or sword.

| Frame | Synchronized action in both views |
|---|---|
| 01 | Match image 2. Upright, noble and calm, weight on both soles, green left foot slightly ahead, sword low by right thigh, tip forward and down, left fist relaxed. |
| 02 | Breath leaves him. Sternum sinks, shoulders lower, chin dips and knees unlock. Right wrist droops until the point grazes the floor. |
| 03 | Right fingers open together. Grip slips visibly clear below the palm. The grounded point acts as a pivot as the hilt drops. Hips begin to sink. |
| 04 | Hilt lands outside the right boot, blade horizontal pointing forward. Empty right hand hangs loose. Both knees bend deeper, pelvis shifts slightly back, chest inclines to balance. |
| 05 | Sword stays fixed here through 16. Knees travel forward, heels peel up around planted toe pads. Belt drops fast, arms trail and cape hem bunches behind. |
| 06 | Both knees touch down, silver knee just behind green. Shins fold back, hips still above knees. Shoulders and helmet continue down from momentum. |
| 07 | Compress into the kneel. Hips dip toward heels, chest rounds, chin tucks. Empty right arm swings a little forward. Cape settles in folds. |
| 08 | Hips shift forward over knees. Torso pitches 45 degrees from upright. Green shoulder reaches ahead, left fist opens, wrist bends back, palm faces floor. |
| 09 | Green palm plants ahead of left knee just outside shoulder width, fingers spread forward. Elbow nearly straight but soft. Torso now 30 degrees above horizontal. Right arm hangs slack clear of sword. |
| 10 | Brief catch. Palm and knees stay pinned. Left shoulder presses up away from the floor, elbow flexes slightly under load. Helmet nods lower while chest height nearly holds. |
| 11 | Support fails. Green elbow bends backward toward ribs, shoulder travels forward over wrist. Chest drops, pelvis follows, right forearm brushes floor passively. |
| 12 | Green elbow folds fully, forearm meets floor. Breastplate approaches ground, hips extend, knees open and unloaded boots roll off toes to lengthen behind him. |
| 13 | Breastplate and pelvis settle onto floor. Legs finish extending back, heels relax apart. Helmet lowers gently, green forearm beside head, empty right arm loose alongside body. Cape falls onto back. |
| 14 | Final prone pose. Chest down, helmet resting on floor, both legs stretched behind, arms relaxed, cape completely settled, sword separate and still. |
| 15 | Duplicate frame 14 exactly in both views. |
| 16 | Duplicate frame 14 exactly. End still, no reset. |

Perfectly flat opaque grey #c0c0c0 everywhere behind the figures. No visible floor line, divider, shadows, motion blur, trails, glow, dust, text, frame numbers or extra objects.
```
