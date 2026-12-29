# 효과음의 원본과 프롬프트

2026-12-28에 Codex의 `generate-audio` 스킬(OpenAI Sound, audiogen 플러그인)로 만들었습니다. 이 폴더의 wav는 받은 그대로이고, [process.py](process.py)가 모노로 합치고 앞의 빈 곳을 자르고 크기를 맞춰 위 폴더의 `S_*.wav`를 만듭니다. 게임의 소리 표는 `MmoCreateEffectAssets`가 가져옵니다.

- 소리마다 게임을 찍은 짧은 영상(0.5–2초)과 그 프레임을 시각과 함께 늘어놓은 그림을 주고, 영상에서 본 순간에 소리가 놓이게 했습니다.
- 모든 설명 끝에 "single isolated game sound effect, dry, close, no music, no voice, no ambience, ends in silence"를 붙였습니다.
- 베기(`101_hit`)와 화살비(`304_hit`)의 맞는 소리는 Sound가 막아서 만들지 않았습니다. 둘은 전부터 있던 `S_Hit.ogg`를 씁니다.
- 상점의 동전 소리(`ui_coin`)는 두 번 다 소리가 거의 없는 파일이 나와 넣지 않았습니다. 사고팔 때는 줍는 소리(`S_UiPickUp`, 동전이 가죽 주머니에 떨어지는 소리)를 씁니다.
- 쓰러짐(`die_*`), 채집과 제작(`work_*`), 귀환·도착·물약·장비·퀘스트·제작 완료의 소리는 2026-12-28에 같은 방법으로 더했습니다.

## 공통 지시

```text
You are the sound designer of a dark-fantasy mobile MMORPG (reference feel: ROM: Remember of Majesty, Vampir, Night Crows): weighty, punchy, layered, dry, close-up game effects.
Use the installed "generate-audio" skill (Sound / audiogen, generate_audio) to make every effect in the list below.

For EACH effect:
1. Watch the short sample video of the real game: clips/<name>.mp4. If you cannot play video, open strips/<name>.jpg: consecutive frames of that same clip, each stamped with its time in seconds. Find when things move, burst and fade.
2. Call generate_audio once with `seconds` as given and a caption.description that places the sounds at the times you saw. The first transient must start within the first 0.03 s of the file unless the picture clearly shows a wind-up. Always include: "single isolated game sound effect, dry, close, no music, no voice, no ambience, ends in silence".
3. Save the original WAV as out/<name>.wav in the current directory.
Submit up to 4 effects at a time to save time. Never synthesize a substitute with code and never reuse one effect for two names. If the tool is missing, blocked or out of quota, stop and reply with one line starting with "BLOCKED:" and the reason.
When all are saved, reply with a table: name | seconds | what you saw in the clip | the description you used.

List (name | seconds | what it is):
```

## 소리마다 쓴 설명

| 원본 | 설명 |
| --- | --- |
| `101_cast` | At 0.00 a tight grip creak, rising steel hiss at 0.13, wide heavy longsword whoosh at 0.27 with a razor edge peaking at 0.40, gone by 0.56. |
| `102_cast` | 0.00 gauntlet snap, rising blade tension to 0.20, heavy two-handed descending low whoosh at 0.27, peaks at 0.40, stops by 0.57. |
| `102_hit` | 0.00 deep shield slam, thick armour clank at 0.07, short dizzy wavering steel ring from 0.13 fading by 0.95. |
| `103_cast` | 0.00 metallic guard clang, warm golden barrier hum swells at 0.20, shimmering shell locks at 0.60, pulses gently until 1.10, fades by 1.38. |
| `104_cast` | Two loud, fast longsword air whooshes. LOUD and full from the first 0.03 s, peak near full scale. First sweeps through 0.27s, heavier second at 0.43s, decaying by 0.9s. Dry close-up sound effect, no music, no voice |
| `104_hit` | 0.00 sharp steel clash, layered blade collisions at 0.07, 0.13 and 0.27 with one massive bass hit at 0.20, sparks die by 0.78. |
| `105_cast` | One fast, heavy low sword whoosh. LOUD and full from the first 0.03 s, peak near full scale. Short sharp metal scrape at 0.33s, decay by 0.6s. Dry close-up sound effect, no music, no voice |
| `105_hit` | 0.00 blade tick, light steel strike on armour at 0.07, bright ping at 0.13, dull drop at 0.33, fades by 0.74. |
| `106_cast` | 0.00 ignition snap, deep growl of brass and fire builds from 0.07, explosive bass burst at 0.53, roaring red aura recedes at 0.93, embers crackle to 1.45. |
| `201_cast` | 0.00 staff click, violet electric whine winds tight to 0.53, punchy charged zap and ripping bolt whoosh at 0.60, cut by 0.79. |
| `201_hit` | 0.00 electric snap, heavy crystalline burst at 0.07, splintering arc crackle to 0.33, fine glass fizz fades by 0.76. |
| `202_charge` | LOUD, full, near full scale within 0.03s. Deep rumble punches in, approaching meteor fire roar grows from 0.2s, surges at 1.3s, decays quickly. Dry close-up sound effect, no music, no voice. |
| `202_hit` | 0.00 flame slap, massive meteor crash at 0.07, explosive bass punch and splitting rock at 0.13, debris clatters to 0.80, molten fissures hiss and crackle out by 1.73. |
| `203_cast` | 0.00 warm bell strike blooms with a rounded healing pulse at 0.13, luminous leaves flutter upward from 0.40 to 1.10, golden tinkles dissolve by 1.45. |
| `203_charge` | LOUD, full, near full scale within 0.03s. Warm pulse, soft luminous healing shimmer rises from 0.2s, blooms at 0.5s, gently decays by 1s. Dry close-up sound effect, no music, no voice. |
| `204_cast` | 0.00 crisp frost snap, icy air coils faster from 0.07 to 0.53, heavy ground slam at 0.60 sends a sharp outward rush, cut by 0.79. |
| `204_hit` | 0.00 deep ice fracture, spikes erupt in sharp layered cracks at 0.07–0.20, strained ice creaks until 0.73, glassy shatter at 0.80, shards scatter away by 1.28. |
| `205_cast` | 0.00 punchy ignition pop, fierce fireball whoosh peaks at 0.07–0.13, hot tearing air streaks away by 0.47. |
| `205_charge` | LOUD, full, near full scale within 0.03s. Heavy ignition, swirling fire builds from 0.2s into a roaring vortex at 1.3s, crackling rush decays by 2s. Dry close-up sound effect, no music, no voice. |
| `205_hit` | 0.00 sharp combustion crack, tight powerful fire explosion at 0.07, heavy bass thump at 0.13, flame rush to 0.47, sizzling embers fade by 1.40. |
| `206_cast` | 0.00 liquid snap, deep ghostly bloom at 0.07, watery shockwave spreads to 0.33, curling blue spirit rises in rippling shimmer from 0.47 to 1.13, droplets dissolve by 1.73. |
| `206_charge` | 0.00 hollow rune tap, ethereal low hum rises at 0.20, whispering wind circles faster from 0.40 to 1.27, concentrates into a bright airy pulse at 1.73, fades by 1.98. |
| `301_cast` | 0.00 taut string tick, 0.07–0.46 spiraling air gathers, 0.48 hard bowstring snap launches a razor gust, cuts by 0.68. |
| `301_hit` | 0.00 heavy arrow thunk, 0.07 cutting wind explodes in a tight double spiral, thins at 0.40, gone by 0.63. |
| `302_cast` | 0.00 wood clicks under tension, rising limb creak to 0.46, 0.48 punchy bowstring snap and leafy shaft zip, gone by 0.68. |
| `302_hit` | LOUD, full, near full scale within 0.03s. Heavy ground crack, thorny vines erupt at 0.2s, wood creaks tight at 0.5s, twigs snap, leaves decay by 1.2s. Dry close-up sound effect, no music, no voice. |
| `303_cast` | LOUD, full, near full scale within 0.03s. Deep humming pulse, bright golden metallic shimmer rises at 0.2s, flares wide at 0.6s, ringing wisps decay by 1.4s. Dry close-up sound effect, no music, no voice. |
| `304_cast` | 0.00 nock click, taut draw to 0.38, 0.40–0.55 several staggered hard bowstring cracks, clustered arrows whistle sharply upward and vanish by 0.78. |
| `305_cast` | 0.00 soft string tick, dark violet hum builds to 0.46, 0.49 muffled bow snap, narrow moon arrow hiss swallowed by 0.68. |
| `305_hit` | LOUD, full, near full scale within 0.03s. Sharp dark magic crack, violet energy slams at 0.2s, muffled heavy bass boom at 0.35s decays through 1.2s. Dry close-up sound effect, no music, no voice. |
| `306_cast` | 0.00 crisp nock click, metallic tension rises to 0.46, 0.49 bright bowstring snap, 0.53 ringing star ping and fast shaft zip, cut by 0.69. |
| `306_hit` | LOUD, full, near full scale within 0.03s. Piercing metallic strike, brilliant golden starburst at 0.2s, sparkling high ring decays from 0.4s to 1.2s. Dry close-up sound effect, no music, no voice. |
| `boss_appear` | Dry close-up dark-fantasy sound effect, no music, no voice. LOUD, full, near-full-scale peak within 0.03s. Instant low hide drum boom, deep ominous war horn enters at 0.13s with stone-grinding undertones, one sustained blast decays through 2s. |
| `boss_slam` | Dry close-up sound effect, no music, no voice. LOUD and full within 0.03s, peak near full scale. Huge stone giant ground impact, ice fractures at 0.13s, falling rubble patters 0.4–0.93s, rumble decays by 1.53s. |
| `click` | Dry close-up sound effect, no music, no voice. LOUD and full from 0s, peak near full scale within 0.03s. Tiny muted brass button tick against thick leather, cushioned release at 0.13s, decays by 0.2s. |
| `critical` | Dry close-up sound effect, no music, no voice. LOUD and full from 0s, peak near full scale within 0.03s. Heavy blade rush, massive steel armour clash and deep boom at 0.20s, sharp ringing decays by 0.8s. |
| `enchant_failure` | Dry close-up sound effect, no music, no voice. LOUD and full from 0s, peak near full scale within 0.03s. Brittle sword crack immediately, shards scatter at 0.13s, dull low thud at 0.20s, falling fragments decay by 1.2s. |
| `enchant_success` | Dry close-up sound effect, no music, no voice. LOUD and full from 0s, peak near full scale within 0.03s. Bright forge hammer strikes sword immediately, golden metallic shimmer blooms at 0.07s, sparkles thin and decay by 1.2s. |
| `hit_arrow` | Dry close-up sound effect, no music, no voice. LOUD and full within 0.03s, peak near full scale. Arrow lands with tight woody thunk, green streaks hiss airily at 0.07s, fading by 0.33s. |
| `hit_staff` | Dry close-up sound effect, no music, no voice. LOUD and full within 0.03s, peak near full scale. Violet bolt bursts with small crystalline pop, electric tick at 0.07s, airy sparkling decay through 0.33s. |
| `hit_sword` | Dry close-up sound effect, no music, no voice. LOUD and full within 0.03s, peak near full scale. Sword hits armour with solid low thump, crisp steel clash flares at 0.07s, muted ring dies by 0.27s. |
| `level_up` | Dry close-up dark-fantasy sound effect, no music, no voice. LOUD, full, near-full-scale peak within 0.03s. Instant golden impact, triumphant warm brass-like swell at 0.13s, shimmering bells spiral upward from 0.47s through 1.2s, decay by 1.8s. |
| `mob_arrow` | Dry close-up sound effect, no music, no voice. LOUD and full within 0.03s, peak near full scale. Small arrow ticks against armour, light shaft rattle at 0.13s, quickly settling by 0.27s. |
| `mob_bite` | Dry close-up sound effect, no music, no voice. LOUD and full within 0.03s, peak near full scale. Ice wolf growls abruptly, jaws snap at 0.13s, short frosty exhale dies by 0.4s. |
| `mob_blade` | Dry close-up sound effect, no music, no voice. LOUD and full within 0.03s, peak near full scale. Rusty blade strikes plate armour, dull chunky clank with rough scrape at 0.07s, damped by 0.2s. |
| `mob_blunt` | Dry close-up sound effect, no music, no voice. LOUD and full within 0.03s, peak near full scale. Giant club slams with deep heavy thud, compressed crunch at 0.07s, bass decays by 0.4s. |
| `mob_magic` | Dry close-up sound effect, no music, no voice. LOUD and full within 0.03s, peak near full scale. Dark pink spell pops with low punch, fizz bites at 0.13s, smoky crackle fades by 0.4s. |
| `pick_up` | Dry close-up sound effect, no music, no voice. LOUD and full from 0s, peak near full scale within 0.03s. Small gold coins clink into leather at onset, lighter pouch jingle at 0.13s, tightly damped decay by 0.4s. |
| `release_bow` | Dry close-up dark-fantasy sound effect, no music, no voice. LOUD, full, near-full-scale peak within 0.03s. Heavy bowstring snaps instantly, taut twang under a sharp arrow whoosh at 0.07s, woody vibration decays from 0.2s to silence. |
| `release_staff` | Dry close-up dark-fantasy sound effect, no music, no voice. LOUD, full, near-full-scale peak within 0.03s. Instant soft rounded magical puff, violet bolt hisses away at 0.07s, thinning into a delicate crystalline ripple at 0.4s, fading fast. |
| `revive` | Dry close-up dark-fantasy sound effect, no music, no voice. LOUD, full, near-full-scale peak within 0.03s. Immediate velvet impact, golden glass blooms at 0.2s, gentle choir-like synth shimmer rises with unfurling wings at 0.6s, dissolves by 1.5s. |
| `window` | Dry close-up sound effect, no music, no voice. LOUD and full from 0s, peak near full scale within 0.03s. Soft leather flap slides right, paper flutters at 0.13s, settles at 0.27s, rustle decays by 0.5s. |
| `arrive` | Close dry teleport sound effect, no music, no voice. Full sharp airy crack by 0.03s, low punch beneath blue flash. Glassy shimmer spirals upward at 0.25s, unravels into fine sparks from 0.65s, silent by 1.1s. |
| `die_beast` | Dry close wolf sound effect, no music, no voice. Full throaty growl by 0.03s breaks into one sharp pained animal yelp at 0.38s. Heavy furry body thumps into grass at 0.78s, rustle decays to silence by 1.15s. |
| `die_bone` | Close dry skeleton sound effect, no music, no voice. Full hollow bone knock by 0.03s. Joints snap at 0.33s, loose bones cascade down in uneven clacks. Rusty blade drops with gritty clang at 0.9s, silent by 1.17s. |
| `die_man` | Close dry orc sound effect, no music, no voice. Full low guttural creature grunt by 0.03s, cuts short at 0.45s. Leather creaks, heavy gear hits dirt at 0.85s, buckles rattle into silence by 1.16s. |
| `die_player` | Close dry knight sound effect, no music, no voice. Full plate strain by 0.03s. Two beats, steel knees buckle at 0.55s, breastplate slams down over low boom at 1.19s. Rattle decays to silence by 1.58s. |
| `die_shell` | Close dry giant insect sound effect, no music, no voice. Full brittle chitin crunch by 0.03s, short rasping insect screech peaks at 0.43s. Shell folds, hooked legs scrape earth at 0.8s, fading to silence by 1.07s. |
| `die_soft` | Close dry slime sound effect, no music, no voice. Full wet gelatinous squash by 0.03s, rubbery wobble compresses into a thick bassy splat at 0.48s. Sticky droplets patter out, silent by 0.87s. |
| `die_spirit` | Close dry cursed spirit sound effect, no music, no voice. Full hollow ghostly exhale by 0.03s, low rushing burst at 0.33s. Breath fractures into thin whispery air at 0.65s, disperses to silence by 1.24s. No words. |
| `die_stone` | Dry close golem collapse sound effect, no music, no voice. Full deep granite crack by 0.03s. Heavy boulders tumble in staggered impacts at 0.3s and 0.72s, iron fittings buckle. Grit and dust hiss into silence by 1.45s. |
| `drink` | Close dry potion sound effect, no music, no voice. Full cork pop by 0.03s, two quick liquid gulps at 0.2s and 0.42s, tiny glass clink beneath. Faint magical glimmer trails off into silence by 0.88s. |
| `ui_craft` | Dry close forge completion sound effect, no music, no voice. Final hammer lands full by 0.03s with a compact iron ring. Hot metal plunges at 0.27s, quick steam hiss blooms and dwindles to silence by 0.96s. |
| `ui_equip` | Dry close armour equip sound effect, no music, no voice. Full crisp buckle click by 0.03s, taut leather creak at 0.09s, steel plate settles with a muted clack at 0.21s. Decay to silence by 0.46s. |
| `work_anvil` | Close dry smithing sound effect, no music, no voice. One heavy hammer blow on hot iron, full anvil clang by 0.03s. Dense low knock under a bright steel ring, damping from 0.2s to silence by 0.57s. |
| `work_herb` | Dry close gathering sound effect, no music, no voice. Full soft leaf rustle by 0.03s. One fibrous root snaps free with an earthy pop at 0.16s, soil crumbles as leaves flutter, fading to silence by 0.55s. |
| `work_ore` | Dry close mining sound effect, no music, no voice. Single pickaxe strike full by 0.03s, bright metallic clink layered over a dense rock knock. Stone crumbs scatter at 0.13s, iron ring dies to silence by 0.55s. |
| `work_wood` | Dry close woodcutting sound effect, no music, no voice. One hatchet bites solid oak with a full deep thock by 0.03s. Splintery crack, a few chips flick away at 0.16s, trunk resonance decays to silence by 0.55s. |
| `recall` | LOUD, full, near full scale within 0.03s. One deep warm magical drone with bright airy shimmer spiraling upward. Loud and steady through 2.9s, then quickly decay to silence. Close, dry sound effect, no music, no voice. |
| `ui_quest` | LOUD, full, near full scale within 0.03s. Heavy close dry parchment seal thump. Warm brass and bell rise in three notes at 0.12s, 0.52s, 0.92s. Sustain through 1.6s, decay to silence by 1.75s. Quest sound effect, no music, no voice |
