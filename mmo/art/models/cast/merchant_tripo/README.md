# 상인 보리 · Tripo

[상인 시트](../merchant_sculpt/Turnaround.png)의 정면, 왼쪽을 향한 측면, 후면으로 Tripo Studio MCP에서 HD v3.5 모델 하나를 생성했습니다. [원본 GLB](Merchant.glb)에는 119,640삼각형과 2K 색상, 노멀, 거칠기·금속성 텍스처가 들어 있습니다. 게임용 변환은 저장한 GLB로 실행하며 Tripo에 다시 접속하지 않습니다.

## 게임용 변환

- [게임용 파일](../Merchant.blend)은 기존 기사 본체와 같은 6,386삼각형입니다. 얼굴과 손의 단순화 비중을 낮추고 새 UV를 폈습니다. 손가락 주름 보정은 이 원본과 Blender 5.3의 정점 순서에 맞춰져 있습니다.
- 원본에서 색상, 접선 공간 노멀, 거칠기와 금속성을 투영합니다. 깊은 주름은 더 넓은 범위에서 한 번 더 투영하고 기울기가 과한 노멀을 완화합니다. AO는 게임용 메시에서 굽습니다. 언리얼은 BaseColor만 sRGB로 읽고 Normal의 녹색 채널을 반전합니다. ORM은 빨강이 AO, 초록이 거칠기, 파랑이 금속성입니다.
- 기존 OldClassy_Male의 뼈 32개를 사용합니다. 대기 자세에서 원본의 모양이 복원되도록 가중 변환을 역산합니다. 팔뚝부터 손끝까지 이어진 정점은 팔과 손을 따라가며 옷자락은 양쪽 다리의 움직임을 나눠 받습니다. 개별 손가락 동작과 천 시뮬레이션은 없습니다.

## 재현과 검수

저장소 루트에서 Blender 5.3과 `MMO_ART_SOURCE/character-pack`의 OldClassy_Male.fbx를 사용합니다. 팩의 기본 위치는 `~/.cache/mmo-art-sources`입니다.

```sh
dir=mmo/art/models/cast
blender=/Applications/Blender.app/Contents/MacOS/Blender
out="$(mktemp -d)/Merchant"
"$blender" -b --factory-startup --disable-autoexec --python-exit-code 1 -P "$dir/merchant_tripo/prepare.py" -- "$out" --review
```

Original과 Front, OriginalSide와 Side, OriginalBack과 Back을 비교합니다. Walk와 PickUp에서 손끝이 늘어나지 않는지 확인합니다. 11개 동작의 406프레임에서 좌표 범위를 검사합니다. 검수한 결과를 반영할 때 아래 명령을 실행합니다.

```sh
cp "$out/Merchant.blend" "$dir/Merchant.tmp.blend" &&
mv "$dir/Merchant.tmp.blend" "$dir/Merchant.blend" &&
"$blender" -b --factory-startup --disable-autoexec --python-exit-code 1 -P "$dir/build.py" -- Merchant
```

[언리얼 가져오기](../../../../MANUAL.md)에서 `MMO_CHARACTER=Merchant`를 사용합니다. 마을에서는 기존 상인 보리의 스켈레톤과 상점 기능을 유지합니다.
