# 주민과 몬스터의 게임용 모델

[어라운드 시트](../sheets/)에서 캐릭터별 정면, 왼쪽을 향한 측면, 후면, 오른쪽을 향한 측면을 분리했습니다. Tripo Studio MCP의 HD v3.5로 각 캐릭터를 한 번씩 생성하고 2K PBR을 포함한 원본 GLB(`source/`)를 저장했습니다. 게임용 모델과 맵을 다시 만들 때는 저장한 파일을 사용합니다.

| 모델 | 정면 | 나머지 방향 |
|---|---|---|
| 창고지기, 경비병, 장인, 안내인 | GuildFront | Guild |
| 고블린, 고블린 궁수, 해골, 트롤 | HordeFront | Raiders |
| 오크 | HordeFront | Direction |
| 바위 거인 | Beasts | Spirits |
| 슬라임 | Wild | Wild |
| 버섯, 멧돼지, 늑대 | Beasts | Wild |

## 제작 순서

1. Blender에서 원본 방향과 높이를 맞추고 UV 경계의 중복 정점을 연결합니다. 얼굴과 손, 짐승의 주둥이와 발은 단순화할 때 우선 보존합니다. NPC는 기사 본체의 6,386삼각형을 상한으로 둡니다. 몬스터는 아래 정점 수 기준에 맞춰 모델마다 단순화할 비율을 조정합니다. [삼각형 기록](../triangles.json)의 high는 GLB 원본이고 low는 게임용 본체입니다.
2. 몸과 소매가 이어진 경우 연결부를 분리하고 둘레를 막습니다. 새 UV에 원본의 표면색과 접선 공간 노멀, 거칠기와 금속성을 투영하고 게임용 메시에서 AO를 굽습니다. BaseColor만 sRGB이고 ORM의 채널은 빨강이 AO, 초록이 거칠기, 파랑이 금속성입니다. 언리얼에서 노멀의 녹색 채널을 뒤집습니다.
3. 원본 팩에서 뼈와 동작을 읽고 대기 자세에서 새 메시의 형태가 복원되도록 바인드합니다. 한 정점은 최대 네 뼈를 따릅니다. 블렌더에서 모든 클립의 좌표 범위를 확인하고 대기, 이동, 공격의 대표 프레임을 렌더링합니다.
4. 검수본을 FBX로 내보내 기존 스켈레톤과 애니메이션 블루프린트에 연결합니다. 경비병은 NPC 3–6이 같은 게임용 모델을 공유합니다.

## 로컬 재현

저장소 루트에서 Blender 5.3과 [원본 애니메이션 팩](../../../../docs/art.md)을 사용합니다. 기본 팩 위치는 `~/.cache/mmo-art-sources`이며 `MMO_ART_SOURCE`로 바꿀 수 있습니다. 아래는 창고지기 예시입니다.

```sh
dir=mmo/art/models/cast
blender=/Applications/Blender.app/Contents/MacOS/Blender
name=Keeper
out="$(mktemp -d)/$name"
"$blender" -b --factory-startup --disable-autoexec --python-exit-code 1 -P "$dir/tripo/prepare.py" -- "$out" "$name" --review
```

출력 폴더의 Original과 Front, OriginalSide와 Side, OriginalBack과 Back을 비교합니다. Move와 Act에서 팔과 옷, 발이 이상하게 늘어나지 않는지 검사한 뒤 교체합니다.

```sh
cp "$out/$name.blend" "$dir/$name.tmp.blend" &&
mv "$dir/$name.tmp.blend" "$dir/$name.blend" &&
"$blender" -b --factory-startup --disable-autoexec --python-exit-code 1 -P "$dir/build.py" -- "$name"
```

[언리얼 가져오기](../../../../MANUAL.md)에서 `MMO_CHARACTER=Keeper`를 지정합니다. 여러 종류는 쉼표로 구분합니다. `MMO_CAST_VERIFY=1`로 연결을 다시 검사한 다음 `MmoCreateCharacterAssets -VisualsOnly`와 `-ReportTriangles`로 캐릭터별 크기 배수와 LOD 0을 확인합니다.

## 필드 몬스터 1–8

[monster_motion.py](monster_motion.py)는 게임용 메시를 바인딩할 때 사용한 대기 자세를 기준으로 이동과 일반 공격을 만듭니다. 기존 블렌드 스페이스와 표현 표가 읽는 이름으로 두 액션을 블렌더 파일에 보관합니다. 원본 팩의 대기, 피격, 사망 동작은 유지합니다.

| 모델 | 이동 주기(30 fps) | 게임 속도 | 동작 |
|---|---|---|---|
| 슬라임 | 15프레임 | 2.5 m/s | 납작하게 웅크렸다가 튀어 올라 온몸으로 내리찍음 |
| 버섯 | 16프레임 | 2.5 m/s | 뿌리로 뛰고, 젖혀 웅크렸다가 튀어 오르며 갓으로 내리찍음 |
| 멧돼지 | 15프레임 | 3.5 m/s | 엄니를 땅까지 낮춰 달려들고 받은 뒤 쳐올림 |
| 고블린 | 16프레임 | 3 m/s | 몸을 낮추고 곡도를 옆으로 휘두름 |
| 늑대 | 14프레임 | 4 m/s | 몸을 낮췄다가 앞발을 들고 뛰어들어 물고 목을 털어 뜯음 |
| 고블린 궁수 | 17프레임 | 3 m/s | 앞팔로 조준하고 반대쪽 팔로 당긴 뒤 놓음 |
| 오크 | 21프레임 | 3 m/s | 룬 망치를 들어 올린 뒤 상체가 함께 내려감 |
| 해골 | 18프레임 | 3.5 m/s | 오른손을 머리 오른쪽 위까지 들고 몸 앞을 가로질러 왼쪽 허벅지 앞으로 내리며 사선으로 벰 |

타격과 투사체 발사는 `Monsters.xlsx`의 지연 0.30초에 맞춰 0부터 센 9번 프레임에 둡니다. 이동 거리와 타격 판정은 서버가 결정합니다. 슬라임은 원본 팩의 루트 크기를 유지하도록 두 동작을 가져온 후 루트 트랙을 제거합니다.

1. 새 원본은 위 제작 순서를 따릅니다. 저장한 블렌더 파일에서 다시 내보낼 때는 `build.py`에 `-- Slime Mushroom Boar Goblin Wolf GoblinArcher Orc Skeleton`을 붙입니다.
2. 기존 프로젝트에 동작만 적용하려면 `MMO_CHARACTER=Slime,Mushroom,Boar,Goblin,Wolf,GoblinArcher,Orc,Skeleton`과 `MMO_CAST_MOTION_ONLY=1`로 `import_cast.py`를 실행합니다. 골격과 본체를 처음 준비할 때는 동작 전용 옵션을 생략합니다.
3. 같은 대상을 `MMO_CAST_VERIFY=1`로 다시 읽어 골격 연결, 동작 범위, 반복 경계와 공격 프레임을 확인합니다.

## 피격과 사망

[reaction.py](reaction.py)가 여덟 몬스터와 트롤, 바위 거인의 피격을, 사람형 넷과 두 거인의 사망을 만듭니다. 0.07초에 가장 크게 꺾였다가 돌아오고, 쓰러질 때는 몸통·다리·무기가 바닥에 닿는 높이를 프레임마다 재서 맞춥니다. [remotion.py](remotion.py)는 저장한 블렌더 파일에서 동작만 다시 굽습니다(`-- <출력 폴더> --save --react Troll`). `--react`를 빼면 이동과 공격을 굽습니다. 언리얼에는 `MMO_CHARACTER=Troll MMO_CAST_CLIPS=Death,HitRecieve`처럼 바뀐 클립만 가져옵니다. 게임이 켜져 있으면 옛 동작이 보이므로 끄고 가져옵니다.

## 몬스터 정점 수

언리얼 LOD 0의 렌더 정점은 **본체와 장비를 합쳐 최대 10,000개**입니다. 본체 약 7,000개는 참고치이며 하한은 없습니다. 실루엣이나 관절 변형에 필요한 경우에만 늘리고 장비에 따라 배분을 바꿀 수 있습니다. 예를 들어 본체 8,000개와 장비 2,000개도 허용합니다. 무기가 없으면 본체만 셉니다.

`prepare.py`의 삼각형 목표는 단순화에 쓰는 입력값입니다. UV와 법선 경계에 따라 렌더 정점이 나뉘므로 `import_cast.py`에서 실제 LOD 0의 합계를 검사합니다. 상한을 넘으면 단순화 목표를 조정하고 원본부터 베이크합니다. `MMO_CAST_VERIFY=1`로 저장한 메시를 다시 검사합니다. `-ReportTriangles`의 `Vertices` 행에서 본체(Raiment), 장비 슬롯과 합계(Total)를 확인합니다.

| 모델 | 장비 | 본체 정점 | 장비 정점 | 합계 |
|---|---|---:|---:|---:|
| 슬라임 | 없음 | 4,992 | 0 | 4,992 |
| 버섯 | 없음 | 7,982 | 0 | 7,982 |
| 멧돼지 | 없음 | 9,413 | 0 | 9,413 |
| 고블린 | 곡도(Briar) | 7,467 | 1,211 | 8,678 |
| 늑대 | 없음 | 9,666 | 0 | 9,666 |
| 고블린 궁수 | 활과 빛 화살(Moonleaf) | 7,453 | 1,584 | 9,037 |
| 오크 | 룬 망치(Ember) | 8,037 | 1,204 | 9,241 |
| 해골 | 장검(Vigil) | 8,350 | 1,484 | 9,834 |
| 트롤 | 나무 몽둥이(Burl) | 7,207 | 1,337 | 8,544 |
| 바위 거인 | 양손 수정 건틀릿(Geode) | 8,355 | 1,568 | 9,923 |

## 근접 몬스터 장비

[장비 모델 및 손 모양](relics.py)과 [공통 재질과 메시 생성 코드](gear.py)를 사용합니다. 기존 게임용 골격에 장비를 묶고, 본체와 한 FBX에 넣어 별도 재질 슬롯으로 내보냅니다. 장비의 이름은 `triangles.json`의 `accessory`에 기록합니다. 장비의 색상, 노멀, ORM은 각각 256²입니다. 바위 거인의 좌우 건틀릿은 재질을 공유하고 각각의 손 뼈를 따릅니다.

처음 적용할 때는 모델마다 위 제작 명령을 실행한 뒤 `MMO_CAST_MOTION_ONLY`를 해제하고 `MMO_CHARACTER=Goblin,Orc,Skeleton,Troll,StoneGiant`로 가져옵니다. 블렌더에서 장비가 본체의 기준 높이를 바꾸지 않는지, 이동 중 지면을 뚫지 않는지, 반복 동작 양 끝의 위치가 일치하는지 검사합니다.

## 무기별 잔상

[잔상 설정](trails.json)은 30fps 기준 시작·끝 프레임, 프레임당 표본 수와 선형 발광색을 지정합니다. [내보내기](trails.py)는 블렌더가 평가한 장비 단면에서 궤적을 추출합니다. 장비의 단면 순서를 바꿀 때에는 궤적을 읽는 위치도 확인합니다. 궁수는 설정의 `projectile`에 지정한 화살과 별도의 잔상 메시를 내보냅니다. [가져오기](../../../../client-unreal/Scripts/import_cast.py)는 근접 공격 클립에 장비별 노티파이 트랙을 하나만 두고 머티리얼, 색, 표시 시간과 정점 수를 검사합니다. 꼬리가 사라질 시간까지 포함한 노티파이 길이는 궤적 구간의 1.3배입니다.

| 몬스터 | 잔상 | 궤적 프레임 | 추가 정점 | 표시 중 합계 |
|---|---|---:|---:|---:|
| 고블린 | 곡도 끝을 잇는 연두색 호 | 5~11 | 50 | 8,728 |
| 고블린 궁수 | 화살과 깃 뒤의 금빛 잔상 | 9부터 도착까지 | 408 + 24 | 9,469 |
| 오크 | 망치 양 끝의 주황빛 두 줄 | 5~11 | 100 | 9,341 |
| 해골 | 장검의 푸른 호 | 6~13 | 58 | 9,892 |
| 트롤 | 몽둥이의 황갈색 교차 띠 | 4~11 | 88 | 8,632 |
| 바위 거인 | 양손 수정의 청록색 띠 | 6~13 | 60 | 9,983 |

고블린은 손과 곡도를 함께 돌리고 오크는 팔꿈치와 손을 잇는 축을 따라 아래팔을 돌려 타격 방향에 맞춥니다. 두 공격과 고블린 궁수의 발사는 해골과 같이 120Hz로 저장합니다. 거인 두 종류는 원래 30fps 동작에서 잔상만 더 촘촘히 추출합니다.

## 해골의 장검 잔상

[오른팔](skeleton_arm.py)은 대기 자세의 어깨·팔꿈치·손목 중심을 축으로 삼습니다. 위팔 뼈의 중간은 위팔 하나에만 묶고 관절 부근에서만 가중치를 섞습니다. 손가락과 [장검](relics.py)은 팩의 손목 말단 뼈 `L.DownLeg.001_end`를 따릅니다. 가중치나 바인딩을 바꾸면 본체도 함께 가져옵니다.

5프레임에는 오른쪽 팔꿈치가 어깨보다 높고 손잡이는 머리 위에 있으며 검 끝은 어깨 뒤로 넘어갑니다. 장검을 손에 묶을 때 별도의 비틀림을 더하지 않습니다. 0~7프레임에는 아래팔과 손목에서 손잡이 중심을 잇는 선 사이 각도가 30도 미만인지 검사합니다. 팔이 먼저 내려오고 손목이 뒤따라 풀립니다. 공격 5~13프레임에는 정면과 후면에서 손잡이와 검 끝이 같은 대각선에 놓입니다. 손목의 깊이와 팔꿈치 위치를 두 뼈의 길이로 풀고 검날을 이동 평면에 맞춥니다. 30fps 기준 9프레임 타격과 24프레임 길이를 유지하면서 이 공격을 120Hz로 구워 언리얼에 가져옵니다. [내보내기](../build.py)는 공격 6~13프레임에서 실제 검의 위치를 ¼프레임마다 평가해 29쌍의 정점을 잇습니다. `VigilTrail.fbx`의 U는 시간, V는 검 길이 방향입니다.

- 블렌더에서 장검이나 공격을 바꾸면 `build.py -- Skeleton`으로 궤적도 함께 내보냅니다. 첫 적용이나 모델 변경 시에는 `MMO_CAST_MOTION_ONLY`를 해제합니다. 동작만 갱신해도 [가져오기](../../../../client-unreal/Scripts/import_cast.py)는 전용 트랙을 교체합니다.
- [애니메이션 노티파이](../../../../client-unreal/Source/PortfolioMmo/Private/Game/MmoBladeTrail.cpp)는 개체별로 잔상을 붙여 재생 위치에 따라 `MI_Fx_smoke_01_Trail`의 색과 진행률을 갱신합니다. 0.20초부터 검을 따라가고 약 0.50초에 사라집니다. 동작을 중단해도 잔상을 제거합니다.
- `MMO_CHARACTER=Skeleton`과 `MMO_CAST_VERIFY=1`로 연결과 재생 시점을 검사합니다. 공격 중에는 해골과 장검 9,834정점에 잔상 58정점을 더한 9,892정점으로 상한을 검사합니다.

## 고블린 궁수

[archer.py](archer.py)에서 만든 초승달 활과 빛 화살은 본체와 같은 골격에 묶습니다. 왼손에 활을 고정하고 양손의 끝 뼈로 시위와 빛 화살을 움직입니다. 대기, 피격, 사망은 원본 클립을 유지합니다. 발사 순간은 30fps 기준 9프레임(0.30초)입니다.

발사 후에는 `DA_EntityVisuals`의 궁수 줄이 가리키는 `MoonleafArrow`와 `MoonleafTrail`을 함께 표시합니다. 화살은 활의 PBR 재질을 공유하고 화살촉이 원점이며 +X가 전방입니다. 금빛 띠는 깃에서 시작해 비행 거리에 따라 길어집니다. 공격 동작에 붙던 잔상 트랙은 가져올 때 제거합니다. 표적의 보간 위치로 방향을 갱신하며 도착하거나 표적이 사라지면 두 메시를 함께 지웁니다. 도입 시 화살과 잔상을 먼저 가져온 뒤 `MmoCreateCharacterAssets -VisualsOnly`로 표현 표를 갱신합니다.

- 본체 6,386삼각형에 장비와 연출 620삼각형을 더해 LOD 0은 7,006삼각형입니다. 본체의 2K 재질과 별도로 `MI_Moonleaf`에 256² 크기의 `Moonleaf_BaseColor`, `Moonleaf_Normal`, `Moonleaf_ORM`을 연결합니다.
- 최초 적용 시 위 제작 명령을 `name=GoblinArcher`로 실행합니다. `MMO_CHARACTER=GoblinArcher`로 `import_cast.py`를 실행할 때 `MMO_CAST_MOTION_ONLY`를 해제해야 본체, 장비와 재질도 교체됩니다. 다시 `MMO_CAST_VERIFY=1`로 검사하고 `-ReportTriangles`에서 실제 LOD 0을 확인합니다.

## 트롤과 바위 거인

[giants.py](giants.py)는 원본 팩의 Body 아래에 골반, 척추, 머리와 좌우 쇄골, 위팔, 아래팔, 손, 허벅지, 종아리, 발을 추가합니다. 17개를 추가해 블렌더에서는 28개, 언리얼에서는 루트를 포함해 29개입니다. 손과 무릎은 겨드랑이 아래에서 이어진 면을 따라 분리합니다. 걷는 동안 발목의 목표 위치에서 무릎을 역산합니다. 캐릭터 이동은 계속 서버가 결정합니다.

| 모델 | 키 | 3 m/s 걷기 한 주기 | 일반 공격 | 타격 시점 |
|---|---|---|---|---|
| 트롤 | 2.6 m | 22프레임 | 골반과 어깨를 돌리며 나무 몽둥이 휘두르기 | 0.30초 |
| 바위 거인 | 4.5 m | 30프레임 | 두 건틀릿을 들어 올린 뒤 상체를 낮추며 내려찍기 | 0.40초 |

30 fps 기준입니다. 게임에서 사용하는 대기, 걷기, 일반 공격, 피격, 사망 동작을 블렌더 액션으로 보관합니다. 기존 표현 표와 블렌드 스페이스가 같은 경로를 읽도록 일반 공격 파일 이름은 `Bite_InPlace`로 유지했습니다. 원본 팩을 다시 가져온 경우에도 다음 순서로 적용합니다.

1. 위 제작 명령에서 `name=Troll`, `name=StoneGiant`로 각각 실행하면 메시 FBX와 함께 캐릭터마다 동작 FBX 다섯 개가 생깁니다. 기존 블렌더 원본을 사용하면 `build.py -- Troll StoneGiant` 단계부터 실행합니다.
2. `MMO_CHARACTER=Troll,StoneGiant`로 `import_cast.py`를 실행해 메시와 확장 골격을 먼저 저장하고 동작을 가져옵니다.
3. 같은 명령에 `MMO_CAST_VERIFY=1`을 추가해 걷기 반복 경계, 손발 이동량, 타격 시점의 손과 발 위치를 검사합니다. 표현 표와 삼각형 수는 위 명령으로 갱신하고 확인합니다.

### 기존 몬스터의 표면

[표면 목록](finishes.json) 중 멧돼지와 늑대는 [bestiary.py](../../field/reserve/rig/bestiary.py)를 사용합니다. 기존 골격에 맞춘 크기 그대로 재질 경계를 찾고, 표면에서 이웃 텍셀까지의 거리를 비교할 때만 모델의 긴 축을 최대 2m로 맞춰 UV 경계를 구별합니다. 멧돼지의 갈기와 엄니, 늑대의 겉털과 뺨에는 서로 다른 결을 냅니다. 발굽·코·눈은 따로 거칠기를 지정합니다.

`$original`의 이름별 폴더에 가림을 구운 2K 원본 세 장을 둡니다. 아래 명령은 작업 폴더에 새 맵을 남깁니다. 출력 세 장의 형태와 가림 채널을 대조한 다음 `mmo/art/characters/cast` 아래 각 폴더에 적용합니다. 언리얼에서 `MMO_CAST_SURFACE=coat MMO_CHARACTER=Boar,Wolf`로 `import_cast.py`를 실행합니다.

```sh
blender --disable-autoexec --background --factory-startup --python-exit-code 1 --python mmo/art/models/field/reserve/rig/coat.py -- "$original" "$output" Boar Wolf
```

슬라임은 점액과 청록색 수정의 거칠기를 다르게 하고 작은 기포를 노멀과 색에 굽습니다. 버섯은 붉은 갓, 흰 비늘, 방사형 주름살, 자루의 결을 구분합니다. `Slime Mushroom` 순서로 베이크하고, `MMO_CAST_SURFACE=coat MMO_CHARACTER=Slime,Mushroom`로 재질만 불러옵니다.

고블린은 왼쪽 가죽 견갑에 인장을, 고블린 궁수는 녹색 후드 앞에 마름모와 두 가닥 금실을 넣었습니다. 피부와 손목에 두른 가죽의 거칠기를 분리했습니다. `Goblin GoblinArcher` 순서로 베이크하고, `MMO_CAST_SURFACE=coat MMO_CHARACTER=Goblin,GoblinArcher`로 재질만 불러옵니다.

오크와 해골은 견갑에 드러난 강철, 산화 자국과 긁힘을 노멀·거칠기·금속도에 함께 기록합니다. 오크의 장화는 가죽, 해골 몸체는 무광에 가까운 뼈입니다. `Orc Skeleton` 순서로 베이크하고, `MMO_CAST_SURFACE=coat MMO_CHARACTER=Orc,Skeleton`로 재질만 불러옵니다.

트롤은 가죽 보호대와 천, 피부, 엄니, 주황색 홍채의 거칠기를 분리합니다. 등과 어깨의 각질은 미세 노멀과 함께 굽고, 동공은 원래 색을 보존합니다. 본체의 금속도는 0입니다. `Troll` 순서로 베이크하고, `MMO_CAST_SURFACE=coat MMO_CHARACTER=Troll`로 재질만 불러옵니다.

### 버섯의 갓

아래 바위 거인 절차에서 이름을 `Mushroom`으로 지정합니다. `coat.py`는 ORM 알파에 흰 비늘을 제외한 갓의 범위, 기본색 알파에 닳은 가장자리의 양을 굽습니다. 그래프가 바뀌면 `create_entity_materials.py`로 갱신한 뒤 `MMO_CAST_SURFACE=coat MMO_CHARACTER=Mushroom`으로 `import_cast.py`를 실행합니다. `SporeCap`이 켜진 재질은 트롤과 같은 `HideVariation` 값을 사용합니다. 발광, 전투 문양과 갓은 같은 재질에서 중복으로 켤 수 없습니다.

### 트롤의 전투 문양

아래 바위 거인과 같은 절차에서 이름을 `Troll`로 지정합니다. 원본 세 장을 `coat.py`로 가공하면 트롤은 ORM 알파에 큰 문양, 기본색 알파에 이마와 팔의 보조 띠를 담습니다. 재질 그래프를 바꾼 경우 `create_entity_materials.py`를 먼저 실행한 뒤 `MMO_CAST_SURFACE=coat MMO_CHARACTER=Troll`로 `import_cast.py`를 실행합니다. `HideMarkings`를 켠 본체만 개체별 `HideVariation` 값(커스텀 프리미티브 데이터 2번)을 읽습니다. 같은 슬롯을 발광에 쓰는 모델과 문양을 쓰는 모델은 겹치지 않아야 합니다.

### 바위 거인의 암석과 심장석

[표면 설정](finishes.json)은 본체와 장비를 따로 내보낸 모델용입니다. 준비 단계에서 만든 원본 FBX와 가림이 들어 있는 2K 맵을 씁니다. [coat.py](../../field/reserve/rig/coat.py)에 이름을 지정해야 하며 이미 가공한 맵을 입력으로 쓰지 않습니다.

```sh
blender --disable-autoexec --background --factory-startup --python-exit-code 1 --python mmo/art/models/field/reserve/rig/coat.py -- "$original" "$output" StoneGiant
```

원본은 `$original/StoneGiant` 아래의 기본색·노멀·ORM입니다. 출력 세 장을 확인해 `mmo/art/characters/cast/StoneGiant`에 넣고 `MMO_CAST_SURFACE=coat MMO_CHARACTER=StoneGiant`로 `import_cast.py`를 실행합니다. 암석은 층리와 황철석, 이끼는 섬유결을 넣고 심장석은 청록 계열의 채도를 유지해 공격 예고 때 빛나게 합니다. 가림 채널은 보존합니다. 건틀릿은 별도 재질이며 기존 원본으로 BC7·BC5·BC7 압축과 축소 단계의 거칠기 보정을 적용합니다. 본체나 건틀릿의 메시와 동작을 다시 가져오지 않습니다.

### 바위 거인의 광역기

일반 공격과 별개로 스킬 901에는 양팔을 머리 위로 들어 찍는 `Quake`를 씁니다. 서버 예고 1.5초 중 마지막 0.8초에 준비 동작을 재생하며, 1.6초짜리 동작의 중간에 양쪽 건틀릿이 동시에 지면에 닿습니다.

1. 기존 `StoneGiant.blend`에서 `blender --background --factory-startup --python-exit-code 1 --python mmo/art/models/cast/tripo/giants.py`로 이 동작만 내보냅니다. 30 fps 기준 0~48 프레임의 손 간격과 바닥 높이, 복귀 자세를 검사하고 60 fps로 FBX에 굽습니다.
2. `MMO_CHARACTER=StoneGiant MMO_CAST_QUAKE_ONLY=1`로 `import_cast.py`를 실행해 기존 골격에 동작 한 개만 가져옵니다. `MMO_CHARACTER=StoneGiant MMO_CAST_VERIFY=1`로 저장된 클립을 평가합니다. 거인 전체를 가져올 때도 이 FBX가 있어야 합니다.
3. `MmoCreateCharacterAssets -QuakeOnly`로 기존 표현 표의 바위 거인에 901을 연결합니다. `MmoCreateEffectAssets -QuakeOnly`는 착지 효과만 갱신합니다.

## 동작 범위

안내인은 소매와 망토가 연결되어 있어 팔이 망토 전체를 끌어당기지 않도록 팔의 영향을 줄였습니다. 망토·천과 개별 손가락용 동작은 별도로 만들지 않았습니다.
