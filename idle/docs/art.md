# 그림 목록

키우기에 들어갈 그림과 그 출처입니다. 그림은 직접 그리거나 AI로 생성한 것을 쓰고, 에셋 스토어 그림은 쓰지 않습니다([backlog](backlog.md) 55, 62, 63). Codex로 뽑는 프롬프트는 [art-prompts.md](art-prompts.md)에 있습니다.

그림이 들어오면 "지금" 칸을 "완료"로 바꾸고 만든 사람과 도구를 적습니다. 생성한 그림은 도구 칸에 도구와 모델을 적고(예: `Codex image_gen`), 그 약관은 아래 "생성 도구의 약관"에 한 번 적습니다. "지금" 칸의 뜻은 다음과 같습니다.

- **Unity 기본**: Unity에 들어 있는 기본 UI 스프라이트.
- **사각형**: 그림 없이 단색 사각형.
- **글자**: 그림 없이 글자만.
- **임시**: 코드로 그린 임시 그림(`ActorClips`).
- **없음**: 그림도 임시 그림도 없음.

## 생성 도구의 약관

| 도구 | 약관 | 출력의 권리 |
|---|---|---|
| Codex image_gen(OpenAI) | [OpenAI Terms of Use](https://openai.com/policies/terms-of-use) | 약관상 출력은 사용자의 것입니다 |
| Sprite Fusion Pixel Snapper | [MIT](https://github.com/Hugo-Dz/spritefusion-pixel-snapper/blob/02f9315d73d3219274d17767b36d9a231a6b1f4b/LICENSE) | 생성 그림의 격자·팔레트 후처리에 씁니다 |
| pixelfx | [MIT](../art/source/fx/LICENSE) | 전투의 효과와 발사체에 씁니다 |
| Galmuri | [SIL OFL 1.1](../art/fonts/Galmuri-OFL.txt) | UI와 전투 글자에 씁니다 |

## 합계

| 묶음 | 백로그 | 개수 |
|---|---|---|
| UI 테마 | 55, 78 | 13장(스크립트) |
| UI 아이콘 | 55, 78 | 일반 28장, 소형 17장 |
| 효과 칸 | 78 | 10×10 상태 아이콘 9장 |
| 글꼴 | 78 | Galmuri 7·9·11·14 Regular, Galmuri11 Bold |
| 영웅 | 62 | 1명, 6시트·26프레임과 검 3장 |
| 몬스터·보스·소환수 | 63 | 11종, 68시트·197프레임 |
| 스테이지 배경 | 78 | 6스테이지, 원경 6장·근경 5장 |
| 앱 아이콘 | | 기본 1장, Android 적응형 2장 |
| 전투 효과 | 78 | 발사체를 포함한 47클립 |

## 그리는 규칙

- 16비트풍 픽셀 아트로 그립니다. 월드 그림의 각 재질은 기본색과 그림자, 필요한 부분의 밝은 면까지 2–3단으로 표현합니다. 윤곽을 또렷한 픽셀 계단으로 그리고 넓은 색면으로 형태를 보여 줍니다.
- 최종 PNG는 Git LFS로 보관합니다. 배우·아이콘과 근경의 투명도는 알파 0 또는 255입니다.
- 전투 월드의 배우·배경·효과·발사체·상태 아이콘은 18 PPU입니다. 원본 픽셀을 그대로 쓰고, URP Pixel Perfect Camera가 1080×1920에서 10배, 1284×2778에서 12배로 확대합니다. UI 틀과 아이콘은 25 PPU이며 일반 UI 글자·전투 피해 숫자·배너와 함께 UI 기준 4px 격자를 씁니다. Unity 스프라이트는 Point 필터·무압축·밉맵 없음으로 가져옵니다. [기기별 배율](../client/AGENTS.md).
- 패널, 버튼, 입력란처럼 늘어나는 그림은 9-slice입니다. 늘어나도 되는 가운데와 늘어나지 않는 모서리로 나눠 그립니다. 모서리의 픽셀 수는 그림을 받은 뒤 정합니다.
- 버튼과 패널을 흰색이나 밝은 회색으로 그리면 테마의 색(주, 보조, 긍정, 위험)이 위에 입혀집니다. 색을 넣어 그리면 버튼 종류마다 따로 그려야 합니다.
- 애니메이션은 클립마다 프레임을 가로로 이어 붙인 한 장이나, 프레임마다 한 장으로 줍니다. 같은 배우의 프레임은 모두 크기가 같고 발 높이가 같아야 합니다.
- 배우 시트는 같은 크기의 정사각 프레임을 가로로 잇습니다. 피벗은 모두 접지선의 픽셀 경계에 둡니다.
- 배우의 원본은 모두 오른쪽을 봅니다. `ActorView`는 왼쪽을 보는 진영일 때 몸의 `SpriteRenderer.flipX`를 켭니다.
- 프레임 수는 지금 임시 클립의 수이고, 임시 클립이 없는 걷기는 6프레임(바위 골렘과 오우거 족장은 8프레임)입니다. 더 많이 그려도 되고, 그러면 초당 프레임과 타격 프레임을 그림에 맞춥니다.

## 다크 판타지 네이티브 픽셀 아트

| 에셋 | 원본 크기 | 적용 |
|---|---:|---|
| 스톰블레이드 | 32×32 | 오른쪽을 보는 31×30 실루엣. `hero`의 기존 클립 칸에 한 자세를 복제합니다. |
| 몬스터·소환수 | 48×48 | 접지 경계는 위에서 44행입니다. 실루엣은 초록 슬라임 27×25, 독 슬라임 28×24, 숲 멧돼지 31×26, 바위 골렘 36×33, 서리 늑대 35×25, 정령 늑대 32×28입니다. |
| 보스 | 64×64 | 접지 경계는 위에서 60행입니다. 실루엣은 오우거 족장 48×40, 화염 드래곤 48×50입니다. |
| 해질녘 초원 | 144×106 | 불투명한 원경 한 장을 가로로 반복합니다. 중앙 줄은 위에서 86행 경계에 서고 지면은 약 74–106행, 수평선은 약 45행입니다. |

네이티브 승인본과 프롬프트는 `idle/art/source/dark-fantasy/`에 보관합니다. 이 폴더의 PNG는 용량이 커서 [커밋하지 않고](../../mmo/docs/art.md#원본과-변환본은-저장소-밖에-둡니다) 제작한 컴퓨터에만 둡니다. [아트 출처](../art/art.md), [생성 기록](art-prompts.md#8-다크-판타지-네이티브-픽셀-아트).

아래 명령은 승인본을 리샘플링 없이 `idle/art/actors/`, `idle/art/backgrounds/`와 Unity `Assets/Battle`에 배치합니다. 배우는 가로 프레임을 복제하고 초원은 `meadow_far.png`만 씁니다. 에디터에서는 `Tools/Rendering/Setup Pixel Perfect` → `Tools/Battle/Build Prefabs` → `Tools/UI/Build Login Screen Prefab` 순으로 적용합니다.

```sh
python3 -B idle/art/source/pixel8/dark_fantasy.py
```

**전투 효과**와 발사체는 pixelfx의 효과 모듈입니다. [effects/](../art/source/fx/effects/)의 모듈 24개가 모양을, `effects.json`이 47클립(발사체 4개 포함)의 색과 크기를 정합니다. 속성마다 타격과 시전의 모양이 다릅니다(불은 불꽃, 얼음은 조각, 독은 방울, 신성은 십자). 보스전 승리는 뻗는 빛살, 패배는 안으로 줄어드는 고리이고, 둔화는 내려가는 갈매기표입니다. 280프레임을 512×512 아틀라스에 넣습니다.

- 단순한 배우와 어울리게 2026-12-23에 다시 그렸습니다. 이전 효과는 가는 선과 흩어진 점이라 굵은 배우 옆에서 약해 보였습니다.
- 도형은 18 PPU 격자에 바로 그립니다. 테두리, 그늘, 바탕, 흰 심(`_flat.js`의 `RAMPS`)과 그 사이 색으로 칠하고 바깥 한 칸을 테두리 색으로 두릅니다. 치명타·폭발·소환처럼 밝은 효과는 둘레에 옅은 빛(`veil`, `glow`, `pillar`)을 더합니다.
- 모양의 (0, 0)이 피벗입니다. 지면 효과는 접지선, 나머지는 몸 중심이나 발사점입니다.

바꿀 때는 아래 명령으로 pixelfx의 검사를 거쳐 이미지와 배치 파일을 함께 내보냅니다. 배치는 `clips.test.ts`가 확인합니다. [pixelfx 라이선스 및 저작자 고지](../art/source/fx/LICENSE).

```sh
node idle/art/source/fx/render.mjs <pixelfx 경로> [검수 폴더]
```

pixelfx 리비전은 `5294518ce7c72e48b6100a744596e0acf57f2826`입니다.

## 픽셀 아트 전환 (2026-11-27)

이 절은 이전 세트의 제작 이력입니다. Codex image_gen으로 배우 12종, 스테이지 6곳의 배경 키트와 아이콘 시트를 만들었습니다. 배치 JSON과 실제 프롬프트는 [생성 기록](../art/source/pixel/generated-final/)에 보관합니다. 최종 변환에 쓰는 원본 PNG는 용량이 커서 저장소에 두지 않으며, 아래 명령은 그 PNG가 같은 폴더에 있어야 돕니다.

아래 명령은 이전 세트 전체를 내보냅니다. 실행했다면 위의 다크 판타지 승인본을 다시 배치합니다. 변환에는 Python 3, Pillow, Sprite Fusion Pixel Snapper 실행 파일을 씁니다. `--review`는 배우 전 프레임을 6배 최근접 확대하고, 피벗과 전투 줄(영웅 y=0, 적 y=±0.9)을 반영한 스테이지 합성본과 원경 한 주기를 넘겨 보는 이음매 시트를 만듭니다. 자연 격자, 접지선, 팔레트, 알파, 치수와 타일 이음매는 [report.json](../art/source/pixel/report.json)에 기록합니다.

```sh
python3 -B idle/art/source/pixel/process.py /path/to/spritefusion-pixel-snapper --review /tmp/pixel-review
```

- **배우**는 `layout_hq.py`가 이전 평면 시트의 전체 자세를 덮는 정사각형을 구해 512·768·1024px 입력 셀에 배치합니다. 생성 캔버스가 기준 크기와 다르면 셀 좌표를 비례해 자릅니다. 대기 목표 높이는 이전 대기 높이 × `32/150 × size`이고 프레임 한 변은 이전 한 변에 같은 비를 곱해 짝수로 올립니다. 표시 크기를 바꾸면 배치 JSON의 `size`와 출력도 갱신합니다.
- 배우별 기준 P는 생성 대기 높이를 목표 높이로 나눈 값입니다. Snapper가 색 경계에 붙으며 바뀌는 높이를 보정해 배우당 한 격자로 전 클립을 스냅합니다. 보고서에는 기준 P, 보정 입력값, 캔버스마다 자동 측정한 격자, 기준 P가 자연 격자의 90% 미만인 경우를 기록합니다. 모든 프레임은 같은 배우의 대기에서 추출한 최대 16색을 공유합니다. 알파를 128에서 이진화하고 4픽셀 미만의 덩어리를 지웁니다. 입력의 정사각형을 통해 이전 프레임 좌표를 복원하고 가로 중심과 접지선을 정수 픽셀 이동으로 맞춥니다. 등장 자세의 높이 차는 보존합니다.
- 화염 드래곤의 걷기·등장·공격 타격과 회복, 오우거 족장의 걷기·등장을 다시 그렸습니다. 용의 걷기·등장·공격 회복과 오우거의 걷기·등장에는 첫 대기 프레임의 고정 부위를 합성해 몸통과 장비의 크기를 유지합니다. 고블린 궁수는 스냅 뒤 드러난 활시위를 크림색 1픽셀 선으로 복원합니다. 최종본과 재생성 시도의 프롬프트는 [배우별 생성 이력](../art/source/pixel/generated-final/actors/)에 있습니다.
- **배경**은 `backgrounds.py`가 조각마다 자연 격자를 측정하고 스테이지 키트에서 조립합니다. 원경은 하늘 띠, 하늘 장식, 풍경 스트립과 큰 소품으로 구성합니다. 스트립 양끝에서 실루엣과 색이 이어지는 6열 구간을 골라 원본 팔레트로 연결합니다. 설원과 용암은 주요 반복점에 중경 소품을 놓고, 요새는 원경의 아치 앞에 횃불 기둥과 깃발을, 야영지는 울타리 앞에 천막을 둡니다. 소품의 가로 간격은 중경에 최소 20픽셀, 근경에 최소 8픽셀을 확보하며 반복 경계도 검사합니다.
- 근경은 땅 타일의 정수배인 588–672px 폭으로 조립합니다. 수평선 아래 첫 18픽셀 이내에 작은 소품을 놓아 뒷줄 전투원 발 위치(약 195행)를 비우고, 그 아래는 낮은 대비의 3색 땅 타일을 반복합니다. 스테이지 이름을 시드로 소품과 간격, 높이를 정합니다. 원경과 근경은 각각 448px(14유닛) 높이이고 독립된 너비로 반복합니다.
- **아이콘**은 투명한 256px 셀의 일반·소형 시트를 스냅해 32×32·16×16에 가운데 배치합니다. `--rebuild-ui-icons`로 UI의 일반 28장과 소형 17장을 다시 만듭니다. 전투의 상태 아이콘 9장은 `idle/art/source/fx/render-icons.py`가 같은 생성 원본에서 10×10 격자로 직접 스냅하며, 위 변환 명령에서 함께 실행됩니다.
- **전투 효과**의 초기 시트는 pixelfx와 저장소 도형을 32 PPU에서 직접 그렸습니다. 일반 명중과 화상·독 틱은 작은 속성색 불꽃, 소환·보스 등장·부활·레벨업은 바닥 고리와 빛줄기를 썼습니다.
- **앱 아이콘**은 `idle/art/source/app-icon/compose.py`가 초원과 대기 프레임을 같은 격자에서 합성해 기본 1024×1024와 Android 적응형 432×432 두 겹을 만듭니다.
- **Unity**는 `Tools/Battle/Build Prefabs`에서 배우·배경·효과를, `Tools/UI/Build All Prefabs`에서 UI 글꼴·아이콘을 임포트합니다.

`UiRoot`는 UI의 세이프 에어리어를 별도로 맞춥니다. 전투 월드의 확대와 접지 배치는 [전투 매뉴얼](../MANUAL.md#전투)에 있습니다.

## 이전 배우의 몸 비율과 그림체

아래 상대 높이는 용사 몸 높이를 1로 둔 제작 기준입니다.

| 대상 | 몸 높이 | 조형·디테일 기준 |
|---|---|---|
| 용사 | 1.0 | 압축된 몸통과 짧은 팔다리. 갈색 머리·파란 옷·붉은 스카프 유지. 왼손 검 포즈. 작은 얼굴, 몸 가까운 손, 짧은 발. 머리카락의 잔가닥·갑옷의 다층 패널·손가락 묘사 축소 |
| 일반 초록 슬라임 | 0.4~0.5 | 납작한 한 덩어리, 작은 둥근 점눈, 기본색과 최소한의 명암. 날카로운 사선 눈·큰 눈꺼풀·과장된 웃음·머리처럼 솟은 돌기 제외 |
| 일반 숲 멧돼지 | 0.6~0.7 | 짧고 둥근 몸통, 짧은 다리, 코·엄니·짧은 등갈기로 종 식별. 앞뒤 다리 사이를 길게 늘리지 않음. 털을 여러 층의 가시로 나누거나 영웅 같은 표정을 넣지 않음 |
| 보스 | 1.6~2.0 | 같은 종의 일반형보다 큰 몸과 넓은 실루엣. 뿔·갑주·무기 등 주제에 맞는 큰 식별 요소를 1~2개 강조하고, 넓어진 면에 필요한 내부 표현 추가 |

당시 목표 몸 높이는 용사 1유닛, 초록 슬라임 0.45유닛, 숲 멧돼지 0.65유닛이었습니다.

## 1. UI 테마 (55, 78)

`Assets/Editor/UI/UiTheme.asset`의 스프라이트입니다. 바꾼 뒤 `Tools/UI/Build All Prefabs`가 모든 화면에 넣습니다.

[draw.py](../art/source/ui-kit/draw.py)가 배우와 같은 외곽선(`#0F0E24`), 남색 판, 금색 테두리와 아래 턱이 있는 버튼을 원본 픽셀로 그립니다. `python3 idle/art/source/ui-kit/draw.py idle/art/ui`로 [최종 PNG](../art/ui/)를 만들고 Unity에서 10 PPU·Point로 읽습니다(원본 1픽셀이 캔버스 10단위). 9-slice 테두리(`BORDERS`)는 Unity `.meta`의 `spriteBorder`와 같습니다. 회색조에는 테마 색을 곱합니다. 부트의 패치 화면이 쓰는 버튼·판·게이지·알약은 `Assets/UI/BootSprites/`에, 나머지는 `Assets/UI/Sprites/`에 있습니다.

| 그림 | 크기, 9-slice(왼·아래·오른·위) | 쓰는 곳 | 지금 | 만든 사람 | 도구 |
|---|---|---|---|---|---|
| `button.png` 버튼 | 10², 3·3·3·2 | 버튼, 탭, 고른 아래 탭(누르는 것에만) | 완료 | colorsocks | 스크립트(Claude Code, draw.py) |
| `panel.png` 남색 판 | 13², 4·4·4·4 | 팝업, 대사 창, 로그인 카드(아래 판은 테두리 없는 남색 면이라 쓰지 않음) | 완료 | colorsocks | 스크립트(Claude Code, draw.py) |
| `tile.png` 누르는 칸 | 9², 3·3·3·3 | 장비 칸(등급 색), 스킬 슬롯(속성 색). 볼록하다 | 완료 | colorsocks | 스크립트(Claude Code, draw.py) |
| `slot.png` 보기만 하는 칸 | 9², 3·3·3·3 | 강화·스킬 줄의 아이콘, 영웅 띠의 스킬, 가방 칸(장착 현황 칸은 누르므로 볼록한 칸). 위쪽 안에 그림자가 진 오목한 칸이라 버튼과 구별된다 | 완료 | colorsocks | 스크립트(Claude Code, draw.py) |
| `chip.png` 세그먼트 칸 | 7², 2·2·2·2 | 고르는 탭(장비 슬롯, 가방 종류, 강화 배수, 설정)의 고른 칸. 아래 턱 없이 납작하고 주황을 입는다 | 완료 | colorsocks | 스크립트(Claude Code, draw.py) |
| `rays.png` 빛살 | 12² | 도전할 수 있는 보스 해골 뒤에서 도는 활성 효과(노랑) | 완료 | colorsocks | 스크립트(Claude Code, draw.py) |
| `cell.png` 판 안의 줄 | 7², 2·2·2·2 | 강화·스킬 줄, 강화·합성 패널 | 완료 | colorsocks | 스크립트(Claude Code, draw.py) |
| `band.png` 띠 | 3×7, 0·2·0·2 | 위쪽 HUD, 아래 탭 막대, 영웅 띠 | 완료 | colorsocks | 스크립트(Claude Code, draw.py) |
| `track.png` 어두운 알약 | 7×6, 2·2·2·2 | 재화·능력치 알약, 게이지 바탕, 세그먼트 탭의 홈, 토스트, 로딩 | 완료 | colorsocks | 스크립트(Claude Code, draw.py) |
| `gauge.png` 게이지 채움 | 3×1 | 경험치, HP, 웨이브 진행, 합성 재료 | 완료 | colorsocks | 스크립트(Claude Code, draw.py) |
| `dot.png` 동그라미 | 5² | 알림 뱃지, 슬라이더 손잡이 | 완료 | colorsocks | 스크립트(Claude Code, draw.py) |
| `check.png` 체크 | 6² | 토글 | 완료 | colorsocks | 스크립트(Claude Code, draw.py) |
| `input.png` 입력란 | 9², 3·3·3·3 | 로그인 ID 입력 | 완료 | colorsocks | 스크립트(Claude Code, draw.py) |

2026-10-23에 Codex image_gen으로 만든 앞 그림체의 6장은 [이전 최종본](../art/source/ui/previous-style-2026-10-23/)과 [생성 원본·프롬프트](../art/source/ui/prompts.json)로 보존했습니다.

2026-11-03 개편의 [시안](../art/concepts/ui-redesign-2026-11-03/preview.html)과 [Unity 전후 비교](../art/concepts/ui-redesign-2026-11-03/unity-before-after.png), 화면별 캡처를 같은 폴더에 보존했습니다. 캡처는 개편 중의 화면이라 이후의 다듬기(탭 판의 닫기 버튼과 테두리 제거, "성장" 이름 등)는 들어 있지 않습니다.

### 글꼴

| 글꼴 | 라이선스 | 출처 | 쓰는 곳 |
|---|---|---|---|
| Galmuri v2.40.4 7·9·11·14 Regular | SIL OFL 1.1 | 이민서, `client/Assets/Fonts/Galmuri/` | UI 글자. `Tools/UI/Build Font`가 동적 TMP 에셋과 잉크 재질을 만들고 Galmuri11을 TMP 기본 글꼴로 설정 |
| Galmuri v2.40.4 11 Bold | SIL OFL 1.1 | 이민서, `client/Assets/Fonts/Galmuri/` | 전투 숫자·배너와 로그인 제목. `Tools/Battle/Build Prefabs`가 Bold 동적 TMP 에셋과 전투용 재질을 생성 |

각 변형에 완성형 한글 11,172자가 있습니다. Galmuri에 없는 글자는 번들된 Noto Sans KR이 그립니다. 어두운 바탕에서는 획 바로 아래에 한 아트 픽셀 그림자를, 크림색 판에서는 잉크 재질을 씁니다. [Galmuri 라이선스 전문](../art/fonts/Galmuri-OFL.txt).

전투 재질은 대각선을 포함한 여덟 방향에 짙은 1픽셀 윤곽선을 두고 자간을 원본보다 두 픽셀 늘립니다. 전투 글꼴 한 픽셀은 월드 확대에 맞춰 화면의 UI 픽셀과 같은 크기로 그립니다. 로그인 제목은 UI 캔버스에서 글꼴 픽셀을 두 칸(기준 8px)으로 그립니다.

## 2. 아이콘 (55, 78)

UI 아이콘은 24×24를 캔버스 120×120에, 소형 16×16을 80×80에 표시합니다. 소형 자리는 `이름_s.png`를 먼저 찾고 없으면 일반 원본을 씁니다. 효과 칸은 `client/Assets/Battle/EffectIcons/`의 10×10 원본 아이콘을 18 PPU로 읽습니다. UI 원본과 변형은 [최종 PNG](../art/icons/)에 있습니다. 2026-11-03의 벡터 그림은 [SVG 원본](../art/source/ui-kit/icons.svg)과 [이전 최종본](../art/source/icons/previous-style-2026-11-27/)에 보관합니다.

| 묶음 | 아이콘 | 지금 | 만든 사람 | 도구 |
|---|---|---|---|---|
| 재화 | `currency_gold`, `currency_exp` | 완료 | colorsocks | Codex image_gen + fine24/build.py |
| 빈 장비 슬롯(남색 윤곽) | `slot_weapon`, `slot_armor`, `slot_accessory` | 완료 | colorsocks | Codex image_gen + fine24/build.py |
| 아래 탭·설정 | `main_upgrade`, `main_skills`, `main_equipment`, `main_inventory`, `main_rebirth`, `main_settings`, `main_logout` | 완료 | colorsocks | Codex image_gen + fine24/build.py |
| 강화 줄·영웅 띠 | `stat_attack`, `stat_maxHp`, `stat_critChance` | 완료 | colorsocks | Codex image_gen + fine24/build.py |
| 스킬(`Strings.icon`) | `skill_slash`, `skill_volley`, `skill_fireball`, `skill_heal`, `skill_roar`, `skill_wolf` | 완료 | colorsocks | Codex image_gen + fine24/build.py |
| HUD·스테이지 막대·팝업·로딩 | `ui_level`, `ui_boss`, `ui_prev`, `ui_next`, `ui_lock`, `ui_close`, `ui_spinner` | 완료 | colorsocks | Codex image_gen + fine24/build.py |
| 효과 칸(`Strings.icon`) | `effect_poison`, `effect_burn`, `effect_stun`, `effect_slow`, `effect_attackUp`, `effect_regen`, `effect_shield`, `effect_cleanse`, `effect_moveSlow` | 완료 | colorsocks | Codex image_gen + simple32/build.py |

효과의 이롭고 해로움은 칸 아래 막대의 색이 보이므로 그림은 효과의 종류를 나타냅니다.

2026-10-23에 Codex image_gen으로 만든 앞 그림체의 12장은 [이전 최종본](../art/source/icons/previous-style-2026-10-23/)과 [생성 원본·프롬프트](../art/source/icons/prompts.json)로 보존했습니다. 사실적인 질감이라 배우의 평면 그림체와 어긋나서 바꿨습니다.

## 원본 방향 통일과 용사 팔 교정 (2026-10-28)

2026-10-28에는 용사와 일반 몬스터 네 종의 원본을 오른쪽을 보도록 통일했습니다. 이후 32 PPU의 이전 배우 세트도 원본 방향을 오른쪽으로 통일했습니다. 기존 일반몹의 24개 클립은 각 정사각 프레임 내부만 수평 반전해, RGBA 픽셀과 프레임 순서를 보존했습니다. 생성 당시의 왼쪽 원본은 출처 이력으로 그대로 두고, 변환 전 최종본은 각 `source/actors/<key>/before-right-facing-2026-10-28/`에 보존했습니다. 기준 `reference.png`와 후처리 `finished/`도 오른쪽으로 통일했습니다. 아래에 기록된 이전 제작 방향과 전투 캡처는 당시 이력입니다.

용사는 공격·시전·사망을 다시 생성해 대기와 팔 길이를 맞췄습니다. 공격 준비는 왼손을 허리에서 가슴 높이 사이에 두고, 손을 머리 위로 올리지 않습니다. 타격 때 검은 **먼 쪽 왼팔**에 붙어 있고, 오른팔은 뒤로 빠져 몸에 가립니다. 시전은 짧게 굽힌 오른팔로 하고, 사망 중에도 팔을 늘여 바닥을 짚지 않습니다. 교체 전 세 동작과 프롬프트는 `source/actors/hero/before-arm-fix-2026-10-28/`에 보존했습니다. [최신 프롬프트·후처리 기록](../art/source/actors/hero/prompts.json)과 [원본/반전 애니메이션 비교](../art/concepts/actor-facing-2026-10-28/preview.html)에서 확인할 수 있습니다. 내장 `image_gen`으로 교정하고 승인된 Pillow 고정 팔레트로 평탄화했습니다.

게임은 `ActorView.Setup(..., facing)`에서 `facing < 0`이면 몸의 `SpriteRenderer.flipX`를 켭니다. 아군은 1, 적은 -1이며, 0도 오른쪽입니다. 풀에서 재사용할 때마다 반전 값을 갱신합니다. HP 바·효과 표시·루트 위치는 그대로 두고, 찌르는 이동만 같은 방향을 따릅니다. `ActorClips`의 임시 몬스터·보스·소환수도 오른쪽으로 통일했으며, 이번에 실제 내용이 바뀐 `monster`, `boss` 에셋은 유지했습니다. 방향 값은 기존 코드 인자를 사용하므로 데이터 열을 중복 추가하지 않습니다.

Unity 플레이 모드에서 같은 배우를 왼쪽→오른쪽→0→왼쪽→오른쪽으로 재설정하며 8개 묶음의 프레임 반전과 HP 바 비반전을 660회 검사했습니다. 실제 전투에서도 용사 19프레임은 반전 없이, 네 일반몹의 대기·걷기·공격·피격·사망은 반전되어 재생됨을 확인했습니다. [검증 기록](../art/concepts/actor-facing-2026-10-28/verification.json)을 보존했으며 `typecheck`, `test`, 개발용 클라이언트 빌드가 통과했고 Unity 콘솔 오류는 없었습니다.

### 용사 손·시전·사망 추가 교정 (2026-10-28)

공격 2번째 프레임의 빈 오른손 주먹을 복원했습니다. 3번째는 검 손잡이를 쥔 갈색 왼손과 뒤쪽 허리에서 조금 보이는 오른손을 구분했습니다. 시전은 짧은 오른팔을 몸 앞쪽으로 옮겼고, 왼손은 내려 든 검 손잡이에 유지했습니다. 사망 세 프레임은 비틀거림 → 무릎 꿇기 → 옆으로 쓰러짐으로 다시 그렸습니다. 마지막 자세는 빈 오른손을 목도리 옆에 접고 왼손으로 검을 쥡니다.

내장 `image_gen`으로 생성·교정한 뒤 기존 7색 팔레트로 평탄화했으며, 축소 전 원본 알파를 보존했습니다. 대기·걷기·피격은 그대로입니다. 수정 전 세 시트와 프롬프트는 `source/actors/hero/before-hand-and-death-fix-2026-10-28/`에 있습니다. [동작별 실제 크기·전체 프레임 미리보기](../art/concepts/hero-motion-fix-2026-10-28/preview.html), [최종 PNG](../art/actors/hero/), [실제 프롬프트와 후처리 기록](../art/source/actors/hero/prompts.json)을 보존했습니다. Unity의 `Assets/Battle/Actors/hero/`에 같은 PNG를 넣고 기존 프리팹 빌더로 다시 임포트했습니다. 당시에는 공격·시전의 3번째 발동 프레임을 유지했습니다.

Unity 플레이 모드에서 용사 19프레임의 실제 재생을 관찰했고, 네 방향 입력(1·-1·0·1)으로 76회 검사해 스프라이트·반전·프레임 크기·PPU를 확인했습니다. 현재 콘솔 오류·경고는 0개이며 `typecheck`와 `test`가 통과했습니다. [이번 교정의 검증 기록](../art/concepts/hero-motion-fix-2026-10-28/verification.json)에 결과와 최종 PNG 해시를 남겼습니다.

그 뒤 공격 3프레임의 오른손이 팔과 떨어진 조각처럼 보이고 사망 2프레임의 무릎이 세 번째 부츠처럼 보이는 문제를 추가로 교정했습니다. 공격은 회색 어깨 보호대·짧은 팔·갈색 주먹을 연결했고, 사망은 앞발을 딛고 반대 무릎을 짚는 자세로 바꿨습니다. 이 두 칸만 교체했으며 나머지 17프레임은 RGBA 픽셀이 동일합니다. 머리카락 폭으로 기존 머리 크기를 맞추고 접지선 y=192를 유지했습니다. [개별 수정 원본·프롬프트](../art/source/actors/hero/joint-fix-2026-10-28/)를 보존했으며, 이전 적용본은 `source/actors/hero/before-knee-and-right-hand-fix-2026-10-28/`에 있습니다. 클립별 생성 원본은 이력으로 남기고, 최신 조합은 `prompts.json`의 `frameEdits`와 최종 `art/actors/hero/` 시트가 정합니다. 수정된 두 프레임을 Unity 플레이 모드에서 1·-1·1 방향으로 6회 검사했고, 실제 전투에서 공격 3프레임의 재생을 관찰했습니다. `typecheck`·`test`가 통과했으며 Unity 콘솔 오류·경고는 0개입니다.

## 3. 영웅 (62)

용사(`Heroes` 1) 한 명이고 오른쪽을 봅니다.

| 클립 | 프레임 | 반복 | 맞는 프레임 | 지금 | 만든 사람 | 도구 |
|---|---|---|---|---|---|---|
| 대기 | 2 | 예 | | 완료 | colorsocks | Codex image_gen + Pixel Snapper |
| 걷기 | 4 | 예 | | 완료 | colorsocks | Codex image_gen + Pixel Snapper |
| 공격 | 4 | | 3번째 | 완료 | colorsocks | Codex image_gen + Pixel Snapper |
| 시전 | 4 | | 3번째(발동) | 완료 | colorsocks | Codex image_gen + Pixel Snapper |
| 피격 | 2 | | | 완료 | colorsocks | Codex image_gen + Pixel Snapper |
| 사망 | 3 | | | 완료 | colorsocks | Codex image_gen + Pixel Snapper |

현재 스톰블레이드 시트는 대기·피격 64×32, 걷기·공격·시전 128×32, 사망 96×32입니다. 공격과 시전은 기존 3번째 타격·발동 칸을 유지합니다. [최종 PNG](../art/actors/hero/), [이전 용사 제작 이력](#용사-손시전사망-추가-교정-2026-10-28).

### 고르지 않은 용사 컨셉 후보 (2026-10-28)

왼손 검 기준 그림을 고르기 전에 낸 후보입니다. 확정된 설정이 아니며, 고른다면 작은 화면에서 읽히는 큰 특징 1~2개에 집중합니다.

| 후보 | 컨셉과 대표 외형 |
|---|---|
| 불씨 검사 | 꺼져가는 불씨를 지키는 검사. 숯빛 머리, 불꽃 모양 주황 스카프, 검은 넓은 검 |
| 고철 기사 | 주운 장비로 싸우는 기사. 찌그러진 양동이 투구, 투박한 고철 검 |
| 도토리 기사 | 숲의 꼬마 수호자. 도토리 투구, 잎사귀 망토, 짧은 나무 검 |
| 잠꾸러기 검사 | 싸우다가도 꾸벅 조는 검사. 축 늘어진 수면모자, 이불 망토, 졸린 눈 |
| 허수아비 검사 | 밭을 지키다 모험을 떠난 허수아비. 밀짚모자, 헝겊 얼굴, 나무 검 |
| 버섯 기사 | 작지만 당당한 버섯숲 기사. 얼굴을 덮는 버섯 투구, 짧은 단검 |
| 빵굽는 기사 | 빵집을 지키는 기사. 둥근 빵 모양 투구, 흰 앞치마, 넓은 빵칼 |
| 유령 갑옷 | 주인 없이 혼자 움직이는 갑옷. 텅 빈 투구 속 두 점눈, 짧고 낡은 검 |
| 달조각 기사 | 떨어진 달 조각을 주워 만든 기사. 초승달 투구, 남색 옷, 휘어진 달조각 검 |
| 태엽 기사 | 태엽이 풀리면 멈추는 장난감 기사. 등에 큰 태엽 하나, 둥근 투구, 짧은 장난감 검 |

## 4. 몬스터·보스·소환수 (63)

종류마다 클립이 같습니다.

- **일반 19프레임**: 대기 2(반복), 등장 2(걷기가 없을 때 대신하는 뛰어 오기, 반복), 걷기 6(화면 밖에서 나와 다가올 때, 반복. 바위 골렘은 8이라 21프레임), 공격 4(3번째에 맞음), 피격 2, 사망 3.
- **보스 24프레임**: 일반 19에 보스 전용 공격 5(4번째에 맞음)를 더합니다. 오우거 족장은 걷기가 8이라 26프레임입니다.

2026-12-22에 고블린 셋을 영웅과 같은 단순한 그림체(18 PPU, 정찰병·궁수 8색, 주술사 12색)로 다시 그렸습니다. 걷기는 이전 몬스터의 동작을 따르지 않고 새로 설계했으며, 몸 전체가 오르내리고 먼 쪽 장화를 어둡게 해 두 발을 구분하고, 보폭을 `Monsters.moveSpeed`에 맞춥니다. 시트는 48×48 칸이고 접지 경계는 위에서 44행입니다. 원본, 자세 밑그림, 프롬프트와 시트를 다시 만드는 `build.py`는 [goblin32](../art/source/dark-fantasy/goblin32/)에 있습니다. 생성된 그림은 손으로 고치지 않습니다.

2026-12-22에 초록 슬라임(새싹이 난 젤리, 6색)과 숲 멧돼지(7색)도 고블린과 같은 방식으로 다시 그렸습니다. 슬라임은 눌렸다 튀어 오르고 멧돼지는 질주합니다. 원본과 프롬프트, `build.py`는 [beast32](../art/source/dark-fantasy/beast32/)에 있습니다.

2026-12-23에 독 슬라임(6색), 바위 골렘(6색), 서리 늑대(6색), 정령 늑대(6색)와 보스인 오우거 족장(9색), 화염 드래곤(6색)도 같은 방식으로 다시 그려 모든 배우의 교체를 마쳤습니다. 보스는 56×56 격자로 생성했고 원본은 [boss32](../art/source/dark-fantasy/boss32/)에 있습니다. 이전 화염 드래곤은 폭이 62칸이라 폰 화면에서 잘렸으므로 48칸으로 줄였습니다.

같은 날 큰 눈과 표정, 네 단계 명암의 새 디자인을 11종 모두 정하고 같은 동작에 입히기 시작했습니다. 고블린 정찰병 16프레임(사망 3프레임 제외)만 들어갔고, 나머지는 위의 단순한 그림입니다. 초록 슬라임은 만들었지만 눈이 과해 쓰지 않습니다. [원본과 이어 만드는 방법](../art/source/dark-fantasy/monster32/).

몬스터는 등장 위치에서 사거리까지 걸어오므로 그동안 걷기 클립을 재생합니다. 등장은 걷기가 없는 묶음(지금은 임시 그림)이 대신 쓰는 클립이라, 걷기가 있는 그림에서는 재생되지 않습니다. 걷기를 더하기 전에 만든 배우는 걷기만 더 뽑습니다.

일반 몬스터 8종·보스 2종·소환수 1종의 픽셀 아트 시트는 총 68장·197프레임입니다. 그림을 넣는 법: 클립별 PNG를 `client/Assets/Battle/Actors/<이름>/`에 두고 `Monsters.clips`에 그 이름을 적은 뒤 `Tools/Battle/Build Prefabs`를 돌립니다.

| id | 이름 | 종류 | 프레임 | 나오는 곳 | 지금 | 만든 사람 | 도구 |
|---|---|---|---|---|---|---|---|
| 2001 | 초록 슬라임 | 일반 | 19 | 훈련의 초원, 숲의 입구 | 완료 | colorsocks | Codex image_gen + grid.py |
| 2002 | 숲 멧돼지 | 일반 | 19 | 숲의 입구 | 완료 | colorsocks | Codex image_gen + grid.py |
| 2003 | 고블린 정찰병 | 일반 | 19 | 숲의 입구, 고블린 야영지 | 완료 | colorsocks | Codex image_gen + grid.py |
| 2004 | 고블린 궁수 | 일반(원거리) | 19 | 고블린 야영지 | 완료 | colorsocks | Codex image_gen + grid.py |
| 2005 | 고블린 주술사 | 일반(아군 치유) | 19 | 고블린 야영지, 오우거의 요새 | 완료 | colorsocks | Codex image_gen + grid.py |
| 2006 | 독 슬라임 | 일반 | 19 | 오우거의 요새, 화염 드래곤의 둥지 | 완료 | colorsocks | Codex image_gen + grid.py |
| 2007 | 바위 골렘 | 일반 | 21 | 오우거의 요새, 얼어붙은 고개, 화염 드래곤의 둥지 | 완료 | colorsocks | Codex image_gen + grid.py |
| 2009 | 서리 늑대 | 일반 | 19 | 얼어붙은 고개 | 완료 | colorsocks | Codex image_gen + grid.py |
| 2008 | 오우거 대장 | 보스 | 26 | 오우거의 요새 | 완료 | colorsocks | Codex image_gen + grid.py |
| 2010 | 화염 드래곤 | 보스 | 24 | 화염 드래곤의 둥지 | 완료 | colorsocks | Codex image_gen + grid.py |
| 6001 | 정령 늑대 | 소환수(오른쪽을 봄) | 19 | 영웅의 늑대 소환 | 완료 | colorsocks | Codex image_gen + grid.py |

### 초록 슬라임·숲 멧돼지 적용 (2026-10-28)

이하 2026-10-28 및 2026-10-23의 규격과 Unity 검증은 이전 단색 그림의 제작 이력입니다.

슬라임은 둥근 몸과 작은 점눈, 멧돼지는 짧고 통통한 네 다리와 둥근 발끝, 몸통의 갈색과 구분되는 짙은 초콜릿색(`#523323`) 등 갈기로 만들었습니다. 두 배우의 대기·등장·걷기·공격·피격·사망을 기준 그림으로 다시 제작해 총 12개 클립·34프레임을 게임에 적용했습니다. 만든 사람은 colorsocks, 도구는 Codex image_gen과 사용자 승인된 Pillow 단색 후처리입니다.

슬라임은 2색, 멧돼지는 갈기색을 포함한 6색입니다. 생성 원본의 알파를 유지한 채 고정 팔레트·디더링 없음으로 면 내부를 평탄화하고, 크기를 줄일 때 외곽과 색면 경계에만 보간을 적용했습니다. 넓게 늘어나는 공격 자세가 잘리지 않도록 프레임은 384×384로 넓혔고, 대기 몸 높이 150픽셀·PPU 150·중앙 피벗·중심보다 64픽셀 아래의 접지선은 유지했습니다. 시트 크기는 768×384(대기·등장·피격), 1536×384(걷기·공격), 1152×384(사망)입니다.

`Monsters.clips`로 두 그림 묶음을 연결하고 `Monsters.size`에 슬라임 0.45, 멧돼지 0.65를 넣었습니다. 크기는 표시만 바꾸고 전투 능력치에는 영향을 주지 않습니다. `ActorArt`는 시트 높이로 정사각 프레임 크기를 정하고 NPOT 크기를 유지하고 압축(모바일 ASTC 6×6)으로 임포트합니다. 처음에는 무압축이었으나 시트 74장이 약 87 MiB라 압축으로 바꿨고, 원본과의 차이는 PSNR 39.5 dB 이상으로 눈에 띄지 않습니다.

Unity 플레이 모드에서 프레임 진행, 슬라임 걷기, 멧돼지의 자연 등장·피격 및 크기 0.65를 확인했습니다. 두 배우의 12개 클립·34개 프레임 참조에 누락이 없고 공격 타격은 3번째 프레임입니다. `npm run typecheck`, `npm test`, 개발용 클라이언트·서버 빌드를 통과했습니다.

[당시 슬라임 시트](../art/source/actors/green_slime/previous-style-2026-11-27/), [당시 멧돼지 시트](../art/source/actors/forest_boar/previous-style-2026-11-27/), [슬라임 실제 프롬프트와 처리 기록](../art/source/actors/green_slime/flat-2026-10-28/prompts.json), [멧돼지 실제 프롬프트와 처리 기록](../art/source/actors/forest_boar/flat-2026-10-28/prompts.json)을 보존했습니다. 교체 전 그림은 각 배우의 `previous-style-2026-10-28/`와 `flat-2026-10-28/previous-final/`에 있습니다. 슬라임의 평탄화 기준 그림은 `source/actors/green_slime/flat-master.png`입니다.

### 남은 몬스터·보스·소환수 7종 적용 (2026-10-28)

고블린 주술사·독 슬라임·바위 골렘·서리 늑대·오우거 대장·화염 드래곤·정령 늑대를 기존 단색 그림체로 제작했습니다. 만든 사람은 colorsocks, 도구는 내장 Codex image_gen과 사용자 승인된 Pillow 고정 팔레트 후처리입니다. 44개 시트·129프레임이며 모든 원본이 오른쪽을 봅니다. 일반 4종과 소환수는 대기 2·등장 2·걷기 4·공격 4·피격 2·사망 3의 17프레임, 보스는 여기에 특수 공격 5프레임을 더한 22프레임입니다.

| key | 특징 | 팔레트 색 수 | 표시 배율 | 프레임 한 변 |
|---|---|---|---|---|
| `goblin_shaman` | 뼈 가면·보라 깃·초록 수정 지팡이 | 6 | 0.75 | 256px |
| `poison_slime` | 보라 몸통·초록 아래쪽 띠·작은 점눈 | 3 | 0.5 | 384px |
| `rock_golem` | 둥근 돌 덩어리·이끼·짧은 주먹 | 4 | 1.05 | 256px |
| `frost_wolf` | 흰 몸·하늘색 가슴·짧은 네 다리 | 4 | 0.8 | 384px |
| `ogre_chief` | 뿔 투구·털 어깨띠·큰 칼 | 7 | 1.65 | 256px |
| `fire_dragon` | 붉은 몸·넓은 날개·주황 배 | 6 | 1.9 | 384px |
| `spirit_wolf` | 청록 윤곽·민트 가슴·흐르는 꼬리 | 4 | 0.9 | 384px |

생성 원본의 알파값은 그대로 유지하고 RGB만 고정 팔레트로 평탄화했습니다. 프레임을 분리하고 클립별 기준 자세를 150px로 맞춘 뒤 경계에만 축소 보간을 적용했습니다. PPU 150·중앙 피벗·중심보다 64px 아래의 접지선을 유지합니다. 오우거 특수 공격의 칼 손이 바뀐 초안은 이력으로 남기고, 앞쪽 같은 손으로 준비·내려치기를 이어가는 시트로 교체했습니다.

`Monsters.xlsx`의 2005–2010에 그림 키와 배율을 연결했고, 정령 늑대는 `Summons.clips`의 `spirit_wolf`를 사용합니다. `ActorClips`는 그림 폴더에 `special.png`가 있으면 보스 명세도 임포트합니다. 공격 타격은 3번째, 보스 특수 공격은 4번째 프레임이며 별도 발사체는 기존 시스템이 재생합니다.

[실제 크기·방향·프레임 미리보기](../art/concepts/remaining-actors-2026-10-28/preview.html), [같은 배율 비교](../art/concepts/remaining-actors-2026-10-28/preview-360.png), [각 배우의 원본·팔레트·프롬프트 기록](../art/source/actors/)을 저장했습니다. 각 새 배우 폴더의 `prompts.json`에 실제 프롬프트와 프레임 경계·배율이 있습니다.

Unity 플레이 모드에서 실제 `Actor.prefab`으로 새 7종의 129개 프레임 표시, 걷기 선택, 좌우 반전과 풀 재사용 시 방향 초기화, 보스 특수 공격 선택과 타격 프레임을 확인했습니다. 시간 진행에 따라 각 배우의 걷기 4프레임이 모두 재생되는 것도 관찰했습니다([검증 기록](../art/concepts/remaining-actors-2026-10-28/unity-walk-validation.json)). [Unity 비교 캡처](../art/concepts/remaining-actors-2026-10-28/unity-lineup.png)는 검증용으로 배우를 배치한 화면이며, 전체 스테이지를 자연 진행한 캡처는 아닙니다. 현재 콘솔의 컴파일·런타임 오류와 경고는 0개입니다. `npm run typecheck`, `npm test`, 개발용 클라이언트·서버 빌드를 통과했습니다.

2026-10-28에 고블린 궁수(`goblin_archer`, 2004)를 정찰병과 같은 단색 그림체로 만들고 적용했습니다. 초록 후드·짧은 활·갈색 화살통으로 구분하며, 6색의 평평한 색면과 짧은 팔다리를 유지합니다. 왼손으로 활 중앙을 잡고 오른손으로 시위를 당깁니다. 공격 2번째에서 시위를 당기고 3번째에서 놓으며, 날아가는 화살은 기존 별도 발사체가 맡습니다. 대기 2·등장 2·걷기 4·공격 4·피격 2·사망 3, 총 6개 클립·17프레임입니다.

[당시 최종 PNG](../art/source/actors/goblin_archer/previous-style-2026-11-27/)는 256×256 프레임을 가로로 이은 시트입니다. 대기 몸 높이 약 150픽셀, 접지선 y=192, PPU 150이며 `Monsters.clips=goblin_archer`, `Monsters.size=0.75`로 설정했습니다. [기준 그림·생성 원본·6색 팔레트](../art/source/actors/goblin_archer/)와 [실제 프롬프트·후처리·검증 기록](../art/source/actors/goblin_archer/prompts.json)을 보존했습니다. 사용자 승인된 Pillow 평탄화에서 원본 알파를 보존했습니다. 공격 시트의 프레임 간 간격이 좁았던 초안은 `rejected/attack-spacing.png`에 두고 여백을 다시 생성했습니다.

Unity의 고블린 야영지 전투에서 대기·걷기·공격·피격·사망의 15프레임 재생을 관찰했습니다. 등장은 걷기가 있어 사용하지 않으며, 두 프레임의 에셋 참조와 미리보기를 확인했습니다. [표시 크기별 동작 비교](../art/concepts/hero-archer-2026-10-28/preview.html)와 [실제 전투 캡처](../art/concepts/hero-archer-2026-10-28/unity-archer-walk.png)를 보존했습니다. 그림 확인을 위해 검증 실행에서만 튜토리얼 가림을 숨겼습니다. `typecheck`, `test`, 개발용 클라이언트·서버 빌드를 통과했습니다.

2026-10-28에 고블린 정찰병(`goblin_scout`, 2003)을 같은 단색 그림체로 제작해 게임에 적용했습니다. 갈색 가죽 후드·짧은 튜닉, 초록 피부와 큰 귀, 작은 단검, 짧은 팔다리로 일반몹을 구분합니다. 대기 2·등장 2·걷기 4·공격 4·피격 2·사망 3의 총 6개 클립·17프레임이며, 모든 동작에서 같은 오른손에 단검을 듭니다. 공격 3번째에는 짧은 팔을 앞으로 내밀어 찌르고 반대 팔은 몸 뒤로 빠집니다. 손이 바뀌었던 공격 초안은 `rejected/attack-hand-swap.png`에 보존했습니다.

[당시 최종 PNG](../art/source/actors/goblin_scout/previous-style-2026-11-27/)는 프레임당 256×256, 대기 몸 높이 150픽셀, 접지선 y=192, PPU 150입니다. `Monsters.clips`는 `goblin_scout`, 표시 크기 `Monsters.size`는 0.75입니다. [생성 원본·6색 팔레트](../art/source/actors/goblin_scout/), [실제 프롬프트·후처리 기록](../art/source/actors/goblin_scout/prompts.json)을 보존했습니다. 사용자 승인된 Pillow 평탄화로 그라데이션을 없애고 원본 알파를 보존했습니다. 축소 시 외곽과 색면 경계에만 보간 중간색이 생깁니다.

[표시 크기별 동작 미리보기](../art/concepts/goblin-scout-2026-10-28/preview.html)에서 슬라임·멧돼지와 크기를 비교할 수 있습니다. Unity 실제 전투에서 크기 0.75, 걷기 4프레임, 공격 4프레임, 대기·피격·사망을 확인했습니다. [걷기 캡처](../art/concepts/goblin-scout-2026-10-28/unity-walk.png)와 [공격 캡처](../art/concepts/goblin-scout-2026-10-28/unity-attack.png)는 그림 확인을 위해 검증 실행에서만 튜토리얼 가림을 숨긴 화면입니다. 모든 17프레임의 에셋 참조가 유효하며, 사용하지 않는 등장 클립은 프레임 미리보기로 확인했습니다. `typecheck`, `test`, 개발용 클라이언트·서버 빌드를 통과했습니다.

아래 2026-10-23 기록은 384×384 단색 시트로 바꾸기 전의 제작 이력입니다.

2026-10-23에 초록 슬라임(`green_slime`)의 기준 그림과 대기·등장·걷기·공격·피격·사망 6개 클립(17프레임)을 제작했습니다. 영웅의 굵은 검은 외곽선과 단순한 색면을 참고했으며, 왼쪽을 보는 둥근 젤리 형태입니다. 공격의 3번째 프레임은 왼쪽으로 늘어나며 들이받는 자세입니다.

당시 최종 PNG는 프레임당 256×256입니다. 대기·등장·피격은 512×256, 걷기·공격은 1024×256, 사망은 768×256입니다. 클립별 생성 줌을 중립 자세로 맞춘 뒤 공통 배율을 적용해, 대기 첫 몸 높이는 150픽셀이고 접지선은 y=192입니다. 등장 2번째 프레임은 11픽셀 떠 있습니다. 그림의 형태·프레임 수·투명 배경·정렬을 확인했습니다. 같은 날 Unity에 넣고(`client/Assets/Battle/Actors/green_slime/`, 150픽셀이 1유닛, 피벗은 프레임 가운데) 전투에서 색을 입히지 않은 그림으로 걸어 들어오는 것을 플레이 모드로 확인했습니다.

걷기는 기존 기준 그림으로 추가한 4프레임 반복입니다. 왼쪽을 보며 몸을 작게 눌렀다 펴는 제자리 기어가기이고, 등장보다 차분하게 움직입니다. 네 프레임 모두 바닥에 닿으며 몸 높이는 129·158·136·151픽셀입니다. 기존 대기의 배율과 접지선에 맞췄고 다른 5개 클립은 그대로 보존했습니다.

[기준 그림과 생성 원본](../art/source/actors/green_slime/), [실제로 사용한 프롬프트·후처리 기록](../art/source/actors/green_slime/prompts.json)을 보존했습니다. 처음의 넓은 기준 그림은 늘어나는 동작의 여백을 확보하려고 둥근 형태로 수정했으며, 수정 전 원본은 `rejected/reference-wide.png`에 있습니다.

2026-10-23에 숲 멧돼지(`forest_boar`)의 기준 그림과 대기 2·등장 2·걷기 4·공격 4·피격 2·사망 3, 총 6개 클립(17프레임)을 제작했습니다. 영웅과 같은 굵은 검은 외곽선과 단순한 색면으로 갈색 몸통·흰 엄니·짧은 다리·뻣뻣한 갈기를 표현했고, 모두 왼쪽을 봅니다. 걷기는 앞다리가 번갈아 내딛고 뒤로 밀리는 4박자이며, 공격 3번째는 고개를 낮춰 엄니로 들이받는 자세입니다.

당시 숲 멧돼지 최종 PNG는 프레임당 256×256입니다. 대기·등장·피격은 512×256, 걷기·공격은 1024×256, 사망은 768×256입니다. 클립별 생성 줌을 중립 자세로 맞춘 뒤 공통 배율을 적용해, 대기 첫 몸 높이는 150픽셀이고 접지선은 y=192입니다. 프레임 수·왼쪽 방향·투명 배경·정렬·잘림 여부를 확인했으며, Unity 적용과 게임 안 재생은 아직 확인하지 않았습니다.

[숲 멧돼지 기준 그림과 생성 원본](../art/source/actors/forest_boar/), [실제로 사용한 프롬프트·후처리 기록](../art/source/actors/forest_boar/prompts.json)을 보존했습니다. 걷기에서 앞다리가 고정되거나 같은 접촉 자세가 반복된 초안과 중간 수정은 `rejected/`에 있습니다.

## 앱 아이콘

앱 이름은 `idle`(Player 설정의 `productName`)입니다. 2026-12-23에 새 그림체로 다시 합성했습니다. 용의 둥지 배경 위에서 검을 든 용사(공격 동작의 두 번째 프레임)가 화염 드래곤과 맞섭니다. 모두 72×72칸 한 격자에 원본 크기로 놓습니다. 용사는 어떤 마스크에도 잘리지 않는 가운데 원 안에 있고, 드래곤은 배경층이라 가장자리가 잘려도 됩니다. 배우나 용의 둥지 배경을 바꾸면 다시 만듭니다. [합성 스크립트](../art/source/app-icon/compose.py).

| 파일(`client/Assets/AppIcon/`) | 크기 | 쓰는 곳 |
|---|---|---|
| `icon.png` | 1024×1024, 불투명 | 기본 아이콘(플랫폼 아이콘을 따로 두지 않은 곳 모두) |
| `adaptive-background.png` | 432×432, 불투명 | Android 적응형 아이콘의 배경층 |
| `adaptive-foreground.png` | 432×432, 투명 | Android 적응형 아이콘의 전경층 |

적응형 아이콘은 108dp 중 가운데 72dp가 보이므로 기본 아이콘과 같은 장면을 더 넓게 담습니다. 캐릭터는 원형 마스크에서 잘리지 않게 놓았습니다. 세 장 모두 무압축·밉맵 없음으로 임포트합니다. 기기의 런처에서 보이는 모습은 아직 확인하지 않았습니다.

## 발사체

발사체는 `Projectiles.clip` 이름으로 18 PPU 효과 시트에서 읽고, 각 클립이 정한 속도로 재생합니다.

| id | 이름 | 클립 |
|---|---|---|
| 5001 | 화살 | `arrow` |
| 5002 | 화염구 | `orb` |
| 5003 | 독 덩어리 | `blob` |
| 5004 | 운석 | `rock` |

## 스테이지 배경

모든 원경과 근경은 144×122이고 18 PPU로 읽습니다. 설원의 근경과 용의 둥지는 [stage32](../art/source/dark-fantasy/stage32/), 나머지는 [stage40](../art/source/dark-fantasy/stage40/)의 그림입니다. 아래 16칸은 1080×2400처럼 세로가 긴 화면에서 땅이 모자라지 않게 땅색으로 늘린 것입니다. [원본과 프롬프트](../art/source/dark-fantasy/stage32/), [이전 제작 이력](../art/source/pixel/generated-final/backgrounds/).

| 이름(`Stages.background`) | 스테이지 | 지금 | 만든 사람 | 도구 |
|---|---|---|---|---|
| meadow | 훈련의 초원 | 완료 | colorsocks | Codex image_gen + stage40/build.py |
| forest | 숲의 입구 | 완료 | colorsocks | Codex image_gen + stage40/build.py |
| camp | 고블린 야영지 | 완료 | colorsocks | Codex image_gen + stage40/build.py |
| fortress | 오우거의 요새 | 완료 | colorsocks | Codex image_gen + stage40/build.py |
| snow | 얼어붙은 고개 | 완료 | colorsocks | Codex image_gen + stage40/build.py(원경), stage32/build.py(근경) |
| lava | 화염 드래곤의 둥지 | 완료 | colorsocks | Codex image_gen + stage32/build.py |

원경은 `art/backgrounds/<이름>_far.png`에서 `client/Assets/Battle/Backgrounds/Far/<이름>.png`로, 근경은 `<이름>_near.png`에서 `Near/<이름>.png`로 옮깁니다. 원경은 근경의 절반 빠르기로 흐릅니다. 로그인 화면 맨 아래의 수풀은 `login_front.png`(144×38)이고 `Front/login.png`로 옮깁니다. 원본과 프롬프트는 같은 폴더에 있습니다.

## 효과 칸 아이콘

배우마다 HP 바 위에 효과 칸을 최대 넷 표시합니다. 각 아이콘은 10×10, 18 PPU이며 칸 간격과 남은 시간 막대 높이는 아트 픽셀 하나입니다. 아이콘 네 칸은 43픽셀을 차지합니다. HP 바의 너비는 배우 크기에 따라 12–30 월드 픽셀이고, 높이 4픽셀에 짙은 1픽셀 테두리를 둡니다. 채움은 한 픽셀씩 바뀝니다. 뒤쪽 줄과 가운데 줄 영웅의 바를 더 높이 두어 근접 전투에서 맞닿는 경우를 줄입니다. 발밑 그림자는 18 PPU 격자로 반투명 두 단계입니다. 지속 시간이 0인 즉시 회복은 효과 칸에 뜨지 않습니다.

| 효과 | 아이콘 | 지금 | 만든 사람 | 도구 |
|---|---|---|---|---|
| 독 | `effect_poison`(보라 물방울) | 완료 | colorsocks | Codex image_gen + simple32/build.py |
| 화상 | `effect_burn`(불꽃) | 완료 | colorsocks | Codex image_gen + simple32/build.py |
| 기절 | `effect_stun`(별) | 완료 | colorsocks | Codex image_gen + simple32/build.py |
| 둔화(공격 간격) | `effect_slow`(모래시계) | 완료 | colorsocks | Codex image_gen + simple32/build.py |
| 공격력 강화 | `effect_attackUp`(붉은 위 화살표) | 완료 | colorsocks | Codex image_gen + simple32/build.py |
| 지속 회복 | `effect_regen`(하트와 더하기) | 완료 | colorsocks | Codex image_gen + simple32/build.py |
| 보호막 | `effect_shield`(방패) | 완료 | colorsocks | Codex image_gen + simple32/build.py |
| 정화 | `effect_cleanse`(반짝임) | 완료 | colorsocks | Codex image_gen + simple32/build.py |
| 둔화(이동) | `effect_moveSlow`(장화) | 완료 | colorsocks | Codex image_gen + simple32/build.py |

## 장비별 아이콘

| id | 이름 | 슬롯 | 지금 | 만든 사람 | 도구 |
|---|---|---|---|---|---|
| 101 | 낡은 검 (`item_oldSword`) | 무기 | 완료 | colorsocks | Codex image_gen + fine24/build.py |
| 107 | 날 선 검 (`item_sharpSword`) | 무기 | 완료 | colorsocks | Codex image_gen + fine24/build.py |
| 104 | 오우거 대검 (`item_ogreGreatsword`) | 무기 | 완료 | colorsocks | Codex image_gen + fine24/build.py |
| 110 | 오우거 전쟁검 (`item_ogreWarblade`) | 무기 | 완료 | colorsocks | Codex image_gen + fine24/build.py |
| 102 | 가죽 갑옷 (`item_leatherArmor`) | 방어구 | 완료 | colorsocks | Codex image_gen + fine24/build.py |
| 108 | 징 박은 갑옷 (`item_studdedArmor`) | 방어구 | 완료 | colorsocks | Codex image_gen + fine24/build.py |
| 105 | 서리 갑옷 (`item_frostArmor`) | 방어구 | 완료 | colorsocks | Codex image_gen + fine24/build.py |
| 111 | 빙하 갑옷 (`item_glacierArmor`) | 방어구 | 완료 | colorsocks | Codex image_gen + fine24/build.py |
| 103 | 구리 반지 (`item_copperRing`) | 장신구 | 완료 | colorsocks | Codex image_gen + fine24/build.py |
| 109 | 은 반지 (`item_silverRing`) | 장신구 | 완료 | colorsocks | Codex image_gen + fine24/build.py |
| 106 | 화염 반지 (`item_flameRing`) | 장신구 | 완료 | colorsocks | Codex image_gen + fine24/build.py |
| 112 | 업화 반지 (`item_blazeRing`) | 장신구 | 완료 | colorsocks | Codex image_gen + fine24/build.py |

## 스킬 아이콘

영웅이 배우는 스킬입니다.

| id | 이름 | 지금 | 만든 사람 | 도구 |
|---|---|---|---|---|
| 1001 | 기본 공격 (`skill_slash`) | 완료 | colorsocks | Codex image_gen + fine24/build.py |
| 1004 | 연속 사격 (`skill_volley`) | 완료 | colorsocks | Codex image_gen + fine24/build.py |
| 1005 | 화염구 (`skill_fireball`) | 완료 | colorsocks | Codex image_gen + fine24/build.py |
| 1006 | 치유의 빛 (`skill_heal`) | 완료 | colorsocks | Codex image_gen + fine24/build.py |
| 1010 | 전투의 포효 (`skill_roar`) | 완료 | colorsocks | Codex image_gen + fine24/build.py |
| 1011 | 늑대 소환 (`skill_wolf`) | 완료 | colorsocks | Codex image_gen + fine24/build.py |

## 전투 버튼 아이콘

| 버튼 | 지금 | 만든 사람 | 도구 |
|---|---|---|---|
| 보스 도전 (`ui_boss`) | 완료 | colorsocks | Codex image_gen + fine24/build.py |
| 다음 스테이지 (`ui_next`) | 완료 | colorsocks | Codex image_gen + fine24/build.py |
