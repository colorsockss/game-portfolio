# 상인 보리 · Noble Man

교체 전 제작 기록입니다. 현재 게임과 공용 내보내기는 [Tripo 상인](../merchant_tripo/README.md)을 사용합니다. 아래의 교체 명령은 이전 모델용입니다.

[제공된 원본](source/)은 사용자 폴더의 FBX 한 개와 같은 이름의 FBM 폴더에 담긴 JPEG 다섯 장입니다. 다운로드 원본은 수정하지 않습니다. 이전 상인 조형과 별개이며 이 모델에 대한 사용 허가나 배포 조건은 이 폴더에 포함되어 있지 않습니다.

## 게임용 변환

- [게임용 블렌더 파일](../Merchant.blend)은 메시 한 개, 뼈 32개, 내장 맵 세 장을 사용합니다. 모델 통계의 `high`는 제공된 원본의 7,434삼각형입니다. 머리와 손을 보호하고 옷과 장화 위주로 단순화한 LOD 0은 6,386삼각형입니다.
- 원본에서 포개진 옷 뒷면과 안쪽을 향한 옆면을 고치고 회색 바탕이 보이는 패널은 같은 원단을 참조하도록 UV를 조정했습니다. 이 작업은 제공된 FBX의 정점 순서에 의존합니다.
- 2,048 × 2,048 기준으로 원본 색과 접선 공간 노멀을 사용합니다. ORM은 블렌더에서 구운 가림, 원본 거칠기, 원본 금속성 순으로 조합합니다. 합본 RM은 원본 보관용입니다. 언리얼에서 노멀의 녹색 채널을 반전합니다. 깃털 뒷면이 보이도록 상인 재질 인스턴스만 양면으로 설정합니다.
- 기존 상인의 OldClassy_Male 골격에 맞춰 대기 자세에서 원본 정점 위치가 복원되도록 혼합 변환을 역산합니다. 손가락은 손 뼈를 따르고 연결된 옷단은 두 다리의 움직임을 나눠 받습니다. 11개 클립의 406프레임에서 좌표 범위를 검사합니다.

## 재현

저장소 루트에서 Blender 5.3과 `MMO_ART_SOURCE/character-pack`의 OldClassy_Male.fbx를 사용합니다. 기본 팩 위치는 `~/.cache/mmo-art-sources`입니다.

```sh
dir=mmo/art/models/cast
blender=/Applications/Blender.app/Contents/MacOS/Blender
out="$(mktemp -d)/noble"
"$blender" -b --factory-startup --disable-autoexec --python-exit-code 1 -P "$dir/merchant_noble/prepare.py" -- "$out" --review
```

출력 폴더에서 Original과 Front를 비교합니다. Side, Other, Back으로 옷의 연결을 확인하고 Walk, PickUp, SitDown으로 동작을 확인합니다. 검수한 결과물을 반영할 때는 아래와 같이 실행합니다.

```sh
cp "$out/Merchant.blend" "$dir/Merchant.tmp.blend" &&
mv "$dir/Merchant.tmp.blend" "$dir/Merchant.blend" &&
"$blender" -b --factory-startup --disable-autoexec --python-exit-code 1 -P "$dir/build.py" -- Merchant
```

이후 [매뉴얼](../../../../MANUAL.md)의 `MMO_CHARACTER=Merchant` 옵션으로 상인만 가져옵니다. 기존 스켈레톤과 클립, 상점 상호작용 및 NPC 식별자는 유지합니다.
