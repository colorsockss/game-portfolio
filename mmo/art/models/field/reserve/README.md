# 전투 지역별 몬스터와 구조물

[전투 맵 10곳](../../../../MANUAL.md#전투-맵)에 지역마다 몬스터 2종과 구조물 1종을 배치했습니다. 서버의 `Monsters.xlsx`와 `Spawns.xlsx`가 능력치와 출현을, `MapObjectKinds.xlsx`와 `MapObjects.tsv`가 구조물과 통행을 정합니다. 별문과 나루는 통과할 수 있습니다.

## 모델 목록

[작업 기록](models.json)에 Tripo 생성과 내보내기 작업 ID, 모델 ID, 프롬프트, 정점 상한, 원본 SHA-256을 담았습니다. 링크는 Tripo에서 내려받은 원본 GLB입니다. 일반 GLB와 경량본의 생성 방법은 아래에 있습니다.

| 지역 | 원본 | 유형 | 용도 | 원본 정점 | 경량 정점 | 경량 삼각형 |
| --- | --- | --- | --- | ---: | ---: | ---: |
| 01 바람결 구릉 | 황금갈기 들소(`source/SheafRavager.glb`) | 네발 | 구릉의 돌진수 | 106,420 | 9,231 | 7,030 |
| 01 바람결 구릉 | 풍차길 도적(`source/MillBandit.glb`) | 인간형 | 구릉 길목 인간형 경계병 | 27,258 | 7,157 | 10,162 |
| 01 바람결 구릉 | 풍차 농가 헛간(`source/HayBarn.glb`) | 배경 | 풍차 외곽의 농가와 도로 연결 | 138,818 | 12,407 | 8,450 |
| 02 흰사슴의 고목림 | 가시뿔 사슴(`source/BriarStag.glb`) | 네발 | 고목림 돌진형 수호수 | 92,177 | 9,135 | 8,496 |
| 02 흰사슴의 고목림 | 이끼숲 척후병(`source/MossRanger.glb`) | 인간형 | 고목 사이를 지키는 척후병 | 30,610 | 7,256 | 7,424 |
| 02 흰사슴의 고목림 | 사슴뿔 제단(`source/GroveShrine.glb`) | 배경 | 흰사슴이 머무는 숲의 의식 장소 | 118,816 | 12,490 | 18,822 |
| 03 붉은이빨 채석장 | 구리광맥 파쇄자(`source/VeinBreaker.glb`) | 인간형 | 채석장 작업반의 근접 파쇄꾼 | 86,901 | 7,644 | 7,524 |
| 03 붉은이빨 채석장 | 동광석 굴착충(`source/CopperCrawler.glb`) | 곤충 | 갱도 매복형 짐승 | 28,506 | 7,718 | 9,768 |
| 03 붉은이빨 채석장 | 폐광 입구(`source/MinePortal.glb`) | 배경 | 레일 끝의 갱도 진입부 | 120,898 | 12,417 | 17,268 |
| 04 난파선의 여울 | 산호 집게왕(`source/ReefCrusher.glb`) | 갑각류 | 큼직한 집게의 해안 근접 전사 | 90,934 | 8,912 | 8,414 |
| 04 난파선의 여울 | 침몰선 약탈자(`source/DrownedCorsair.glb`) | 인간형 | 선체 주변의 근접 약탈자 | 91,523 | 7,693 | 7,386 |
| 04 난파선의 여울 | 조수 등대(`source/TideBeacon.glb`) | 배경 | 난파선 반대쪽의 항로 표식 | 31,121 | 12,392 | 17,042 |
| 05 꽃비의 수도원 | 가시 수도원장(`source/ThornPrior.glb`) | 인간형 | 수도원 정예 저주 기사 | 30,136 | 7,169 | 6,938 |
| 05 꽃비의 수도원 | 꽃비의 망령(`source/PetalWidow.glb`) | 인간형 | 수도원 원거리 마술사 | 93,123 | 7,640 | 7,056 |
| 05 꽃비의 수도원 | 장미 회랑(`source/RoseCloister.glb`) | 배경 | 수도원 옆 벽과 후면의 반복 완화 | 33,910 | 12,469 | 11,572 |
| 06 도깨비불 늪지 | 수렁의 예언자(`source/MireOracle.glb`) | 인간형 | 독안개를 쓰는 늪지 술사 | 89,242 | 7,282 | 7,532 |
| 06 도깨비불 늪지 | 늪비늘 도마뱀(`source/BogDrake.glb`) | 네발 | 늪지 물가 기습 포식자 | 28,406 | 8,068 | 10,874 |
| 06 도깨비불 늪지 | 늪지 나루(`source/FenJetty.glb`) | 배경 | 오두막 주변의 물가 전환부 | 35,948 | 12,459 | 10,826 |
| 07 서리늑대 관문 | 빙관 송곳니(`source/Rimefang.glb`) | 네발 | 서리늑대 무리의 우두머리 | 33,964 | 8,296 | 6,822 |
| 07 서리늑대 관문 | 빙벽 설인(`source/GlacierYeti.glb`) | 인간형 | 관문을 막는 강타형 설인 | 93,854 | 7,721 | 7,100 |
| 07 서리늑대 관문 | 서리 성벽(`source/FrostRampart.glb`) | 배경 | 관문 옆 빈 공간을 잇는 벽체 | 30,669 | 12,467 | 15,762 |
| 08 모래에 묻힌 왕릉 | 황금 자칼 근위병(`source/JackalGuard.glb`) | 인간형 | 왕릉 석문을 지키는 중장 근위 | 27,665 | 7,158 | 9,798 |
| 08 모래에 묻힌 왕릉 | 청금석 쇠똥구리(`source/ScarabDrone.glb`) | 곤충 | 왕릉 내실의 소형 수호충 | 28,517 | 7,552 | 9,416 |
| 08 모래에 묻힌 왕릉 | 태양 봉인비(`source/SunObelisk.glb`) | 배경 | 원형 석주를 대체할 높이 변화 | 28,836 | 12,463 | 17,758 |
| 09 검은쇠 용광로 | 용철 골렘(`source/CinderGolem.glb`) | 인간형 | 제련로를 지키는 중장 정예 | 30,490 | 7,420 | 7,628 |
| 09 검은쇠 용광로 | 잿불 사냥개(`source/SlagMastiff.glb`) | 네발 | 용광로 추격형 사냥개 | 94,029 | 9,040 | 7,808 |
| 09 검은쇠 용광로 | 주조소 톱니 장치(`source/SmelterWheel.glb`) | 배경 | 제련로 사이의 벽면과 설비 | 30,720 | 12,466 | 15,726 |
| 10 별이 잠든 성좌궁 | 천구의 파수자(`source/ZenithWarden.glb`) | 인간형 | 별문을 지키는 비선공 경비 | 28,441 | 7,166 | 9,332 |
| 10 별이 잠든 성좌궁 | 유성 추적견(`source/OrbitHound.glb`) | 네발 | 별문 주변의 비선공 추적견 | 27,516 | 8,021 | 11,654 |
| 10 별이 잠든 성좌궁 | 별문(`source/AstralArch.glb`) | 배경 | 성좌궁 외곽 입구의 대형 실루엣 | 32,187 | 12,459 | 13,444 |

## 제작과 확인

- Tripo HD v3.5 Detailed로 생성했습니다. 새 몬스터 9종과 헛간·사슴뿔 제단·폐광 입구·조수 등대는 4K 원본을 보관하고 게임에는 2K를 사용합니다. 각 항목의 `request`와 `exportSettings`가 공통값보다 우선합니다. 기본색은 sRGB이고 노멀과 ORM은 선형입니다.
- 압축을 풀고 단위 법선을 복원합니다. `rebake`가 설정된 9종은 [새 UV](unwrap.py)를 펴고 [원본에서 기본색·접선 노멀·거칠기·금속도를 다시 굽습니다](rebake.py). 나머지는 기존 UV를 유지합니다. 배경의 표 수치는 보관용 경량 GLB 기준이며 실제 FBX는 일반 GLB에서 [삼각형 상한](landmarks.json)에 맞춰 만듭니다.
- 표의 정점 수는 GLB의 POSITION 접근자 기준이며 UV 경계의 중복을 포함합니다. 장비와 공격 잔상을 포함한 언리얼 LOD 0의 몬스터 렌더 정점은 7,835–9,439개입니다. [장비 합산 1만 정점 상한](../../cast/tripo/README.md#몬스터-정점-수)은 `import_cast.py`에서 검사합니다.
- [리깅 설정](rig/cast.json)의 `id`는 몬스터 번호, `base`는 최초 능력치 설정에 참고한 몬스터 번호입니다. `height`는 높이(m), `speed`는 이동 속도(m/s), `frames`는 한 걸음 주기의 프레임 수입니다. 구조물은 [배치 규격](landmarks.json)을 사용합니다. 나루는 블렌더에서 중앙 판자 윗면이 원점 위 약 1.45 m로 측정되어, 표면을 정리한 뒤 `belowGroundMeters`에 지정한 1.37 m만큼 전체를 내립니다. UV와 판자 간격은 유지합니다. 내보낸 뒤 `MmoBuildMap -Waterline`으로 물가 경계를 다시 구하고 늪지의 가림·수련·갈대를 함께 갱신합니다.
- [골격](rig/anatomy.py)과 [동작](rig/motion.py)은 인간형, 네발짐승, 곤충과 갑각류의 체형에 맞춰 만듭니다. 대기·이동·공격·피격·사망을 30fps로 저장합니다. 이동은 제자리에서 재생하며 서버가 위치를 정합니다. 검수 이미지의 일곱 칸은 대기, 이동 두 자세, 공격 준비와 타격, 피격, 사망 순입니다.

## 공격·피격·사망

2026-12-28에 스무 종의 공격과 피격을, 무기를 든 열한 종과 늪비늘 도마뱀의 사망을 새로 만들었습니다([motion.py](rig/motion.py)의 `pounce`, `lunge`, `crush`, `flinch`, `collapse`, `posture`). 네발은 덮치거나 뿔로 받고, 무기를 든 몬스터는 왼발을 내디디며 온몸으로 베고, 갑각류는 턱·뿔·집게를 씁니다. 타격은 모두 0.3초입니다. [retake.py](rig/retake.py)는 원본 GLB 없이 게임용 FBX의 골격과 스킨을 읽어 동작과 잔상만 다시 굽습니다.

## 무기

[장비 규격](rig/weapons.json)은 손잡이 반경, 길이, 잔상을 그릴 프레임과 발광색을 정합니다. [장비 생성기](rig/weapons.py)가 오른손의 쥐는 축에 무기를 고정하고 손가락을 감습니다. 장비는 몸과 같은 스켈레탈 메시에 두 번째 재질 슬롯을 사용합니다. 나머지 아홉 종은 각자의 신체로 공격합니다.

서버 타격 시점은 0.3초입니다. 무기를 따라가는 띠(잔상)는 2026-12-30에 걷어냈습니다(사용자 결정). `import_cast.py`가 공격 클립에서 그 노티파이를 지우며, 표의 잔상 칸은 만들 때의 기록입니다. 표는 언리얼에서 UV 경계와 법선에 따라 갈라진 렌더 정점까지 합산한 값입니다.

| 몬스터 | 무기 | 본체 | 장비 | 잔상 | 합계 |
| --- | --- | ---: | ---: | ---: | ---: |
| 풍차길 도적 | 풍차길 벌목도 | 7,379 | 1,086 | 66 | 8,531 |
| 이끼숲 척후병 | 가시덩굴 낫 | 7,592 | 1,327 | 58 | 8,977 |
| 구리광맥 파쇄자 | 동광맥 곡괭이 | 7,695 | 1,108 | 264 | 9,067 |
| 침몰선 약탈자 | 해무의 커틀러스 | 7,714 | 1,172 | 66 | 8,952 |
| 가시 수도원장 | 장미 가시 철퇴 | 7,644 | 1,663 | 132 | 9,439 |
| 꽃비의 망령 | 꽃비의 초승달 홀 | 7,683 | 1,408 | 116 | 9,207 |
| 수렁의 예언자 | 늪불 영혼 지팡이 | 7,309 | 1,720 | 116 | 9,145 |
| 빙벽 설인 | 빙하 결정 곤봉 | 7,748 | 1,538 | 132 | 9,418 |
| 황금 자칼 근위병 | 태양의 코피스 | 7,444 | 1,120 | 66 | 8,630 |
| 용철 골렘 | 용광로 대형 망치 | 7,877 | 1,220 | 264 | 9,361 |
| 천구의 파수자 | 성좌의 대검 | 7,391 | 1,284 | 74 | 8,749 |

## 로컬에서 다시 변환하기

저장소 루트에서 실행합니다. Blender 5.3과 Node.js가 필요합니다. 임시 폴더에만 패키지를 설치합니다. 원본을 수정하거나 Tripo에 요청하지 않습니다.

```sh
src="$PWD/mmo/art/models/field/reserve"
out="$(mktemp -d)"
python3 -m venv "$out/uv"
export MMO_UV_PYTHON="$out/uv/bin/python"
"$MMO_UV_PYTHON" -m pip install numpy xatlas==0.0.11
npm install --prefix "$out" --no-save --ignore-scripts @gltf-transform/core@4.5.1 @gltf-transform/extensions@4.5.1 meshoptimizer@1.3.0
cp "$src/convert.mjs" "$out/"
node "$out/convert.mjs" "$src" "$out"
blender --disable-autoexec --background --factory-startup --python-exit-code 1 --python "$src/optimize.py" -- "$src" "$out"
```

두 변환 명령의 끝에 `ReefCrusher ZenithWarden`처럼 키를 붙이면 일부만 처리합니다. 일반 GLB는 `$out/standard`, 경량본은 `$out/optimized`에 저장됩니다.

아래 명령은 재베이크하지 않은 경량본만 원본 표면으로 보정한 뒤 리깅, 장비, 동작과 잔상을 만듭니다. 두 디렉터리가 모두 필요합니다. 구조물 FBX에는 일반 GLB를 사용합니다. 블렌더 파일은 `$out/blend`, 자세별 렌더와 동작 검사 기록은 `$out/review`에 생성됩니다. 끝에 모델 키를 붙이면 해당 몬스터만 처리합니다.

```sh
blender --disable-autoexec --background --factory-startup --python-exit-code 1 --python "$src/rig/build.py" -- "$out" "$out"
```

검수 후 저장소의 게임용 파일을 교체합니다. 아래 Python에는 Pillow가 필요합니다.

```sh
cp -R "$out/fbx/" mmo/art/characters/cast/
for model in "$out"/optimized/*.glb; do
    key="$(basename "$model" .glb)"
    if [ -d "mmo/art/field_props/SM_Battle$key" ]; then model="$out/standard/$key.glb"; fi
    python3 "$src/../battle/textures.py" "$model"
done
blender --disable-autoexec --background --factory-startup --python-exit-code 1 --python "$src/rig/occlusion.py" -- "$PWD/mmo/art/characters/cast"
# 위에서 꺼낸 기본색과 노멀, 가림을 구운 ORM을 사용한다. 원본을 덮기 전에 임시 폴더에서 확인한다.
blender --disable-autoexec --background --factory-startup --python-exit-code 1 --python "$src/rig/coat.py" -- "$PWD/mmo/art/characters/cast" "$out/coat"
cp -R "$out/coat/" mmo/art/characters/cast/
blender --disable-autoexec --background --factory-startup --python-exit-code 1 --python "$src/../battle/prepare.py" -- "$out" HayBarn GroveShrine MinePortal TideBeacon RoseCloister FenJetty FrostRampart SunObelisk SmelterWheel AstralArch
```

`rig/coat.py`는 `rig/cast.json`에 `coat`가 있는 열두 종을 처리합니다. 천구의 파수자는 갑옷의 남색 칠보와 은빛 모서리, 흉갑의 금테와 보석을 나눕니다. 털과 뿔은 길이 방향으로 이어지게, 얼음과 갑옷은 털과 다른 광택이 나게 설정합니다. 별 문양은 추적견의 앞다리 보호판과 등 위에 굽습니다. 왕릉의 자칼은 어두운 털과 청록색 견갑을 구분하고 쇠똥구리의 등에는 청금석의 결 위에 좌우로 나뉜 태양 무늬를 넣습니다. 용광로의 두 몬스터는 흑철판과 황동 상감, 타는 부분을 구분하고 `ember`가 켜진 본체만 ORM의 알파에 열기를 굽습니다. 풍차길 도적은 두건과 누비옷, 이끼숲 척후병은 잎과 껍질, 구리광맥 파쇄자는 금속과 앞치마를 구별합니다. 파쇄자의 이마등도 `ember`를 켜고 빛나는 부분을 알파에 넣습니다. 다시 실행할 때는 위에서 추출한 무늬 없는 파일에 가림을 구운 상태를 입력으로 사용합니다. 결과를 입력으로 쓰면 무늬가 중첩됩니다. `MMO_CAST_SURFACE=coat`로 `Scripts/import_cast.py`를 실행하면 골격과 모션은 유지하고 세 맵과 재질만 갱신합니다.

`rig/armament.py`는 기존 UV의 날, 장식, 보석, 가죽, 빛과 자루 위치에 맞춰 무기 전용 기본색·노멀·ORM을 만듭니다. `build.py`에서도 같은 함수를 씁니다. 재질만 따로 만들려면 `blender --disable-autoexec --background --factory-startup --python-exit-code 1 --python "$src/rig/armament.py" -- "$out/armament"`를 실행합니다. 끝에 `CinderGolem`처럼 역할 키를 붙이면 해당 무기만 만듭니다. 결과를 `art/characters/cast`의 같은 배역 폴더에 옮기고 `MMO_CAST_SURFACE=armament`로 가져옵니다. 장비의 노멀 참조와 본체 참조는 각각 확인합니다.

제작 순서에서 `textures.py`로 ORM을 새로 꺼낼 때는 이어서 `rig/occlusion.py`를 실행합니다. 이 스크립트는 저장소의 게임용 FBX와 ORM을 읽습니다. 인수는 결과를 둘 디렉터리와 선택 사항인 몬스터 키 목록입니다. 먼저 임시 디렉터리에 써서 검수해도 됩니다. 게임용 메시의 무기 면은 작업 장면에서 제외하고, 높이의 6.8%를 가림 거리로 정해 32샘플과 여백 7픽셀로 본체의 AO를 굽습니다. R에만 기록하며 저장 파일을 다시 읽어 G와 B가 같을 때만 교체합니다. ORM을 다시 가져오는 경우에만 `MMO_CAST_SURFACE=regional`로 1번의 FBX, 골격과 동작 임포트를 건너뛸 수 있습니다.

1. [언리얼 명령](../../../../MANUAL.md#전투-맵)에서 `Scripts/import_cast.py`에 `MMO_CHARACTER`로 모델 키를 쉼표로 구분해 전달합니다. 대상 20종은 `python3 -c 'import json,sys; print(",".join(json.load(open(sys.argv[1]))))' "$src/rig/cast.json"`으로 구합니다.
2. `MmoCreateCharacterAssets -RegionalOnly`로 지역 몬스터의 애니메이션 블루프린트와 이동 블렌드 스페이스, 전체 표현 표를 저장합니다. 같은 대상에 `MMO_CAST_VERIFY=1`로 다시 실행한 `import_cast.py`가 골격과 클립, PBR 연결, 렌더 정점을 확인합니다.
3. `Scripts/import_props.py`에 `MMO_TRIPO_PROPS_ONLY=battle`과 `MMO_BATTLE_MODELS`로 위의 구조물 키를 공백으로 구분해 전달합니다. `MmoBuildMap`으로 맵을 저장하고 `MmoExportMap -Check -CheckReflections` 및 `Scripts/check_environment.py`로 검사합니다. 실제 출현과 전투는 서버에 접속한 게임에서 확인합니다.
