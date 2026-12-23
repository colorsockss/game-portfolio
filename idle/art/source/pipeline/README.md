# 픽셀 아트 제작과 검수

배우의 기준 그림 한 장과 고정 팔레트를 정한 뒤, 몸이 반복해서 찌그러지지 않도록 한 동작의 전 프레임을 한 번에 생성합니다. 도구는 원본 PNG에서 Unity용 정사각 칸 스트립을 만들고, 8배 검수 시트와 프레임별 측정값을 저장합니다. Python 3.10 이상과 Pillow를 사용합니다. 명령은 저장소 루트가 기준입니다.

## 가이드와 생성

```sh
export PYTHONDONTWRITEBYTECODE=1
pipeline=idle/art/source/pipeline
work=/absolute/path/to/art-work
python3 "$pipeline/guide.py" "$work/guide-master.png" \
  --cell 48 --scale 20 --ground 37 --height 27 --width 19
python3 "$pipeline/guide.py" "$work/guide-combat.png" \
  --cell 48 --scale 8 --columns 4 --rows 2 --ground 37 --height 27 --width 19
```

가이드의 파란 상자는 선 자세의 몸 범위이며 검, 스카프, 효과는 그 밖으로 나갈 수 있습니다. 붉은 선은 발 아래쪽 경계입니다. 회색 눈금 간격 `S`는 최종 텍셀 한 개에 대응하는 생성 이미지 픽셀 수입니다. 전체 시트에 빈 칸이 있으면 `--counts 4 4 4 4 2 3`처럼 행별 프레임 수를 지정합니다.

Codex 내장 `image_gen__imagegen`의 `referenced_image_paths`에 로컬 PNG **절대 경로 배열**을 넘겼습니다. 도구 호출 전 레퍼런스와 가이드를 열어 확인합니다. 첫 기준 그림에는 품질 시트, 한 칸 가이드, 프로젝트 배우의 정체성 참고 그림을 넣습니다. 기준 그림을 승인하면 그 배우의 네이티브 마스터를 최근접 8~12배로 늘려 세 번째 이미지에 넣습니다. 몬스터의 첫 기준 그림에는 같은 화풍의 영웅 마스터를 세 번째로 쓰고, 몬스터의 후속 동작에는 몬스터 마스터를 세 번째에 둡니다. 아이콘에는 품질 시트, 아이콘 배치 가이드, 공용 화풍의 기준 그림을 첨부합니다. 웹 참고 이미지를 쓸 때는 GIF의 주요 프레임을 PNG로 펼치고, 각 첨부의 역할을 프롬프트에 적습니다. 외부 그림에서는 명암 덩어리, 비율, 동작만 참고하고 배우의 디자인은 프로젝트 마스터를 따릅니다.

```js
const result = await tools.image_gen__imagegen({
  referenced_image_paths: [
    "/absolute/path/to/target-quality-sheet.png",
    "/absolute/path/to/guide-combat.png",
    "/absolute/path/to/stormblade-master-12x.png"
  ],
  transparent_background: true,
  prompt: "Create a 4-by-2 transparent sprite sheet. Image 1 is a quality reference only. Follow the equal cells and ground of image 2 and omit all guide marks. Image 3 is the character master. Preserve face, proportions, clothing, weapon and colors. ..."
});
text(result.output_hint);
```

`output_hint`에 적힌 생성 PNG를 작업 폴더로 복사합니다. 사용한 호출 인수와 원본을 보관합니다. 생성 명세에는 다음 내용을 포함합니다.

- 기준 그림은 배우의 고유 외형, 방향, 키와 머리 크기, 한 텍셀 외곽선, 재질별 명암 덩어리를 적습니다. 투명 배경과 가이드 삭제를 요구합니다.
- 동작 시트에는 행과 열의 수, 프레임별 자세, 발과 무기 손, 예고·타격·후속 자세를 적습니다. 스톰블레이드는 은발, 두 갈래 흰 목도리, 남색 코트, 청록색 검날을 유지합니다. 공격 행은 높은 준비 → 내려베기와 옅은 하늘색 궤적 → 검을 앞으로 뻗기 → 대기입니다. 시전 행은 빈손 들기 → 손에 불꽃 모으기 → 빈손을 내밀어 터뜨리기 → 회복입니다. 각도를 크게 바꾸고 슬림한 텍스처를 피하도록 명시합니다.
- 프레임 수가 틀리거나 손·검이 잘리면 그 행 전체를 다시 뽑습니다. 베기와 시전은 한 장에 두 행으로 묶어도 됩니다. 두 행에서 해상도나 포즈가 흔들리면 한 행에 집중합니다.

## 네이티브 스트립 조립

배우마다 기준 그림에서 12~20색을 골라 한 번 기록합니다. 불꽃과 검 궤적에 필요한 색도 시안 승인 시 함께 확인합니다. 조립 매니페스트의 `ground`는 위에서 세어 0부터 시작하는 접지 픽셀 **행**입니다. 가이드의 `--ground`와 Unity 피벗에는 바로 아래 **경계**를 쓰므로 한 칸 더합니다. 아래 매니페스트에서 `source`는 매니페스트에 상대적인 경로입니다.

```json
{
  "cell": [60, 60],
  "ground": 36,
  "outline": "151321",
  "palette": ["151321", "2b2945", "353961", "51638d", "706d86", "aaa9bf",
              "cbd1e4", "f4eff8", "dc9471", "ffd0a9", "514453", "a96745",
              "147eaa", "00c5ec", "b6efff", "90b4d8", "f97839", "ffc458",
              "fde857", "bf3e3e"],
  "defaults": {"source": "raw/combat.png", "scale": 9, "fixed_grid": true},
  "clips": {
    "attack": [
      {"tile": [0, 0, 4, 2], "source_anchor": [26, 38], "anchor_x": 29, "hand": [21, 25]},
      {"tile": [1, 0, 4, 2], "source_anchor": [24, 37], "anchor_x": 30, "hand": [31, 37]},
      {"tile": [2, 0, 4, 2], "source_anchor": [26, 38], "anchor_x": 31, "hand": [32, 37]},
      {"tile": [3, 0, 4, 2], "source_anchor": [24, 38], "anchor_x": 30, "hand": [29, 38]}
    ]
  }
}
```

```sh
python3 "$pipeline/build.py" sheet "$work/actor.json" "$work/actor"
```

- `tile`은 [열, 행, 원본 열 수, 원본 행 수]입니다. 모델이 등간격 배치를 어기면 `crop: [왼쪽, 위, 오른쪽, 아래]`에 원본 픽셀 좌표를 적습니다. 이미 네이티브 해상도이면 `scale`을 비웁니다.
- 전체 출력이 가이드와 다른 크기로 나오면 원본 치수와 동일한 재질의 반복 경계로 `S`를 추정합니다. 도구는 x·y별 색 경계의 주기 집중도를 0.8S~1.25S에서 탐색하고 같은 위상에 몰리는 지점을 찾습니다. 여러 셀에서 서로 다른 배율을 제안하거나 집중도가 약하면 같은 시트에 `fixed_grid: true`로 검증된 단일 정수 간격을 고정합니다. 1픽셀 검날이 빠졌다면 동일 간격에서 `phase: [x, y]`만 바꿔 비교합니다. 간격을 재현할 수 없거나 복수의 격자가 섞였으면 다시 생성합니다.
- 표결 전에 알파 128로 투명과 불투명을 나눕니다. 블록 절반 이상이 투명이면 그 블록은 비우고, 나머지는 가장 많이 나온 RGB를 고릅니다. CIE Lab의 ΔE76 최근접 색으로 잠급니다. 기본 20을 넘긴 픽셀의 좌표, 색, 빈도와 거리를 `registration.json`의 `palette`에 남깁니다.
- 기본값으로 8방향 연결 성분이 1~2픽셀인 조각을 지우고, 4방향으로 닫힌 1픽셀 구멍을 메웁니다. `speck_size`, `pinhole_size`로 바꿀 수 있습니다. 필요한 프레임에만 `apply_outline: true`를 써서 실루엣의 4방향 안쪽 경계를 1픽셀 잉크색으로 칠합니다. 베기 궤적과 불씨는 색 외곽선과 밝은 테두리를 직접 확인합니다.
- `source_anchor`와 `hand`는 **스냅 뒤, 정렬 전** 셀의 왼쪽 위 기준 [열, 행]입니다. `source_foot`는 표시 효과, 검, 잔해가 더 낮을 때 수동으로 지정합니다. 발은 `ground`, 몸은 `anchor_x`에 맞춥니다. 앞으로 내딛는 의도된 이동은 프레임별 `anchor_x`에 남깁니다. 자동 기준점은 매니페스트에 `anchor_reference: {"source":"master.png","box":[17,11,32,22],"colors":[...]}`를 두고 각 프레임에 `search_box`를 지정하면 머리나 몸통 마스크의 최대 IoU를 찾습니다. 측정 위치가 잘못되면 수동 기준점을 사용합니다. 수동 이동량 `offset`은 두 축 계산을 모두 대체합니다. 불투명 픽셀이 잘리는 이동은 실패합니다.
- 출력은 클립별 `<clip>.png`, 조립 기록 `registration.json`과 손을 입력한 클립의 `<clip>.launch.json`입니다. 손 좌표는 정렬 후 위치로 내보내고 Unity의 `ActorClips`가 읽는 `{"Points":[{"Frame":0,"X":24,"Y":18}]}` 형식을 사용합니다. `registration.json`의 `source_anchor` 값 역시 정렬 후 좌표입니다.

## 검과 잔상 보정

검 손잡이 픽셀을 포함한 검을 같은 크기의 투명 PNG로 분리합니다. 몸의 팔 자세는 먼저 확정합니다. 검을 Scale2x로 세 번 확대해 손잡이 중심으로 회전한 뒤, 고정 8픽셀 격자 표결로 돌아옵니다. 시계 반대 방향이 양수입니다.

```sh
python3 "$pipeline/build.py" weapon "$work/blade.png" "$work/windup.png" \
  --angle 129 --grip 36 31 --hand 24 18
```

실루엣이 끊기는 각도는 손으로 다듬습니다. 팔 뒤에 효과층을 놓고, 길게 이어지는 연한 호와 짧은 밝은 띠를 1×에서 읽히는 두 세 개 색면으로 그립니다. 검 손잡이가 주먹 위에 오는지 확인합니다.

## 검수

```json
{
  "cell": [60, 60],
  "outline": ["151321"],
  "registration": "actor/registration.json",
  "clips": {
    "attack": {"source": "actor/attack.png", "reference": "target/attack.png"}
  }
}
```

```sh
python3 "$pipeline/qa.py" "$work/actor-qa.json" "$work/qa"
python3 "$pipeline/qa.py" "$work/actor-qa.json" "$work/qa-1x" --zoom 1
```

각 스트립의 색 수, 반투명·고립 픽셀, 외곽선 비율, 바운딩 박스 높이, 접지 행, 기준점 변화량과 연속 프레임의 변경 픽셀 비율과 색을 무시한 실루엣 변화율을 출력합니다. 몸이 늘거나 줄어드는 슬라임은 `measure_centroid: true`로 불투명 영역의 무게중심을 비교할 수 있습니다. `frames`에 프레임별 `head_box`를 입력하면 가로·세로 크기 모분산을 얻습니다. 넓은 투사체나 쓰러진 포즈에 접지 행·머리 범위를 눈으로 지정할 수 있습니다. `effect_boxes`를 주면 FX 영역만 외곽선 지표에서 제외할 수 있습니다. 기본 비교는 효과를 포함합니다. 여러 팔레트를 비교할 때는 `outline_max_channel: 45` 같은 공통 기준을 사용합니다.

참고 스크린샷이 이미 정수 배율이면 `qa.py <ref.json> <출력> --extract-reference`로 텍셀 중심만 읽을 수 있습니다. 입력에 `source`, `cell`, 원본 확대 배율 `scale`, 체크무늬색 목록 `background`, 아래 경계 `ground`, 클립별 프레임 원본 좌표 목록 `clips`를 적습니다. 검수 비교에는 동일한 크기의 칸과 동일한 확대율을 사용합니다. 앵커와 프레임 수를 확인한 뒤 1×에서 움직임을 보고, 8×에서 색 덩어리·외곽선·무기 궤적을 검사합니다.

전투 배경에서 대비를 검수하려면 검수 매니페스트에 `backgrounds`를 추가합니다. `directory`는 매니페스트 기준 경로이며 각 스테이지의 `<이름>_far.png`와 `<이름>_near.png`가 들어 있습니다. 아래 예에서 `ground`와 `actor_ground`는 각각 배경과 배우 칸의 접지 경계입니다. 배우는 기본으로 가운데에 놓이고 `actor_x`로 옮길 수 있습니다. 합성 그림은 출력 폴더의 `backgrounds/<이름>/`에 1×와 최근접 10×로 저장됩니다. 108텍셀 가운데 영역을 사용하면 10× 그림의 너비가 1080px입니다.

```json
{
  "directory": "../../backgrounds",
  "scenes": ["meadow", "forest", "lava"],
  "width": 108,
  "ground": 86,
  "actor_ground": 37,
  "poses": {"idle": 0, "attack": 2}
}
```
