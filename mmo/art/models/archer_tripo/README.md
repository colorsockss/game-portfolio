# 엘프 궁수

2026-12-16에 [네 방향 원화](Turnaround.png)를 Tripo HD v3.5 Detailed와 2K PBR로 한 번 생성했습니다. 최초 GLB 내보내기가 만료되어 같은 모델을 다시 내보냈습니다. [원본](Archer.glb)은 4,990,202삼각형이고 [게임용 Blender 파일](game/Archer_Game.blend)에는 골격, 본체, 장비, 동작과 베이크한 텍스처가 들어 있습니다.

| 구분 | 식별자 |
| --- | --- |
| 멀티뷰 생성 | `01a27ae8-0c77-7f24-8e7b-7daf1604580c` |
| 생성된 모델 | `01a27aec-76c7-709b-8b57-c4b63e7b78f4` |
| GLB 재내보내기 작업 | `01a27b17-aa2d-7d62-a9b4-aefb50230f82` |
| GLB 내보내기 결과 | `01a27b21-0a3d-761b-8318-a357cfddb9f5` |

## 게임 원본과 동작

- Blender에서 1.8 m로 맞춘 본체는 5,700삼각형입니다. `ArcherGear.blend`의 활과 화살통에 발사 대기 화살을 더한 최종 장비는 620삼각형입니다. 본체에는 2K 기본색, 접선 노멀과 ORM을 연결하고 장비에는 `M_Celestial`을 씁니다.
- 골격은 44개 뼈로 구성합니다. 움직임에 맞춰 머리카락과 옷자락을 따로 움직입니다. 왼손에는 활, 등에는 화살통이 연결되고 시위와 발사 대기 화살에 각각 별도 뼈가 있습니다.
- 초당 30프레임으로 선택 대기, 대기, 걷기, 달리기, 공격, 기술, 시전, 피격, 채집, 사망을 내보냅니다. 궁수의 현재 기술은 시전 대기 시간이 없어 별도 `Cast`는 예비 동작입니다. 공격과 기술은 1프레임을 시작으로 16프레임(0.5초)에 당기기를 끝내고 발사 직후 손의 화살을 숨깁니다. 필드의 비행 화살과 잔상은 서버의 발사 시점과 위치를 따라갑니다.
- 언리얼 LOD 0은 본체 7,993개와 장비 1,210개를 합쳐 렌더 버텍스 9,203개입니다. 장비 포함 삼각형은 LOD 0부터 6,320개, 1,578개, 788개입니다.

## 다시 가져오기

[내보내기 스크립트](../../../client-unreal/Scripts/export_characters.py)에 `-- Archer`를 지정합니다. [제작 절차](../../../MANUAL.md)를 따라 `MMO_CHARACTER=Archer`로 가져오고 `-run=MmoCreateCharacterAssets -PlayerLODs`, `-run=MmoCreateCharacterAssets`, `-run=MmoCreateCharacterAssets -ReportTriangles` 순서로 실행합니다. `Mmo.Look.Paths`로 전용 메시와 동작, 화살, 잔상을 검사합니다.

다시 가져온 동작은 언리얼의 `-run=pythonscript -script="$PWD/mmo/client-unreal/Scripts/check_archer.py"`로 확인합니다. [검사 스크립트](../../../client-unreal/Scripts/check_archer.py)는 공격과 기술에서 당기는 구간의 손가락 뼈와 시위 사이 간격이 15 mm 이내인지, 화살이 당길 때 보이고 대기·발사 후에는 숨겨지는지 확인합니다.
