# 마을 건물 멀티뷰 원본

각 건물의 정면, 왼쪽, 후면, 오른쪽 원화를 Tripo HD v3.5 Detailed에 입력했습니다. 아래 GLB에는 각각 4K 기본색, 노멀, 거칠기·금속성 맵이 있습니다. 게임용 모델은 [제작 절차](../../../../../docs/art.md)에 따라 원본을 감축하고 2K PBR과 AO를 구워 만듭니다.

| 건물 | 시트 | 생성 원본 | 원본 삼각형 | 게임용 삼각형 |
| --- | --- | --- | ---: | ---: |
| 작은 집 A | [원화](cottage/turnaround.png) | [GLB](cottage/cottage-hd35-detailed.glb) | 4,991,780 | 10,468 |
| 작은 집 B | [원화](lodge/turnaround.png) | [GLB](lodge/lodge-hd35-detailed.glb) | 4,973,896 | 10,468 |
| 저택 A | [원화](manor/turnaround.png) | [GLB](manor/manor-hd35-detailed.glb) | 4,966,394 | 16,768 |
| 저택 B | [원화](hall/v4/turnaround.png) | [GLB](hall/v4/hall-hd35-detailed.glb) | 4,867,768 | 16,768 |
| 종탑 | [원화](belfry/turnaround.png) | [GLB](belfry/belfry-hd35-detailed.glb) | 4,938,178 | 11,954 |

작은 집 B는 굴뚝 위치를 맞추기 위해 후면 이미지를 좌우 반전했습니다. 실제 입력 파일 이름은 `front.png`, `left.png`, `back.png`, `right.png`입니다. 저택 B는 [최초 디자인](hall/v3/turnaround.png)을 바탕으로 앞쪽을 사선에서 그려 두 박공의 옆 지붕과 본채 사이의 골을 드러냈습니다. 양측면에는 돌출창 위에서 본채까지 수평으로 이어지는 용마루와 지붕을 그렸습니다. 새 생성본의 뒤창 아래 한쪽 계단은 원화와 다르지만 그대로 유지합니다. [첫 번째 원본](hall/hall-hd35-detailed.glb), [두 번째 원본](hall/v2/hall-hd35-detailed.glb), [세 번째 원본](hall/v3/hall-hd35-detailed.glb)은 보관용입니다.
