# 엘프 궁수

2026-12-16에 [네 방향 원화](Turnaround.png)를 Tripo HD v3.5 Detailed와 2K PBR로 한 번 생성했습니다. 최초 GLB 내보내기가 만료되어 같은 모델을 다시 내보냈습니다. 원본(`Archer.glb`)은 4,990,202삼각형이고 게임용 Blender 파일(`game/Archer_Game.blend`)에는 골격, 본체, 장비, 동작과 베이크한 텍스처가 들어 있습니다.

| 구분 | 식별자 |
| --- | --- |
| 멀티뷰 생성 | `01a27ae8-0c77-7f24-8e7b-7daf1604580c` |
| 생성된 모델 | `01a27aec-76c7-709b-8b57-c4b63e7b78f4` |
| GLB 재내보내기 작업 | `01a27b17-aa2d-7d62-a9b4-aefb50230f82` |
| GLB 내보내기 결과 | `01a27b21-0a3d-761b-8318-a357cfddb9f5` |

## 게임 원본과 동작

- Blender에서 1.8 m로 맞춘 본체는 얼굴 윤곽과 관자놀이 양쪽의 머리카락을 다듬고 양손 장갑과 위팔의 단면을 새로 만들어 6,519삼각형입니다. `ArcherGear.blend`의 활과 화살통에 발사 대기 화살을 더하고 활대의 곡선과 금속 잎, 화살 받침, 두 장의 화살깃을 더하고, [quiver.py](quiver.py)로 화살통을 등에 붙이며 어깨에서 허리로 두르는 끈을 만든 최종 장비는 1,482삼각형입니다. 본체에는 2K 기본색, 접선 노멀과 ORM을 연결하고 장비에는 `M_Celestial`을 씁니다.
- 게임의 궁수는 머리가 작아 8등신입니다. 이 파일의 머리는 그대로 두고 내보낼 때 `shrink_head`가 0.87배로 줄입니다.
- 골격은 44개 뼈로 구성합니다. 움직임에 맞춰 머리카락과 옷자락을 따로 움직입니다. 왼손에는 활, 등에는 화살통이 연결되고 시위와 발사 대기 화살에 각각 별도 뼈가 있습니다.
- 초당 30프레임으로 선택 대기, 대기, 걷기, 달리기, 공격, 바람살(`Skill`), 올가미, 매의 눈, 화살비, 고요의 화살, 별빛 관통, 시전, 피격, 채집, 사망을 내보냅니다. 궁수의 현재 기술은 시전 대기 시간이 없어 별도 `Cast`는 예비 동작입니다. 선택 대기는 [selection.py](selection.py)가 굽습니다([기록](../../../docs/animation/archer-selection/README.md)). 스킬 여섯 개는 [skills.py](skills.py)의 표로 굽습니다([기록](../../../docs/animation/archer-skills/README.md)). 공격과 화살비를 뺀 사격은 1프레임을 시작으로 16프레임(0.5초)에 당기기를 끝내고 발사 직후 손의 화살을 숨깁니다. 매의 눈은 손을 눈썹에 댔다가 두 팔을 펼칩니다. 40프레임 모두 장전 화살을 숨깁니다. 화살비는 팔과 활을 함께 올려 12프레임에 발사하고 다음 네 프레임 동안 실제 화살이 위로 날아갑니다. 머리카락과 화살통의 교차, 시위와 오른손의 간격은 1/4프레임마다 검사합니다. 발사 직후에도 크기가 유지되는 활 뼈 `Weapon_L`에 화살촉 소켓 `ArrowPoint`를 둡니다. 필드의 비행 화살은 이 자리에서 출발해 서버의 궤적에 합류합니다. `-ArrowOnly`가 소켓을 갱신하고 `nocked_arrow`에 고정된 112삼각형과 법선, UV, 재질을 그대로 가져와 `SM_ElfArrow`를 만듭니다. 이때 화살촉이 원점, 전방이 +X가 됩니다.
- 언리얼 LOD 0은 본체 8,382개와 장비 1,606개를 합쳐 렌더 버텍스 9,988개입니다. 장비 포함 삼각형은 LOD 0부터 8,001개, 2,000개, 999개입니다.

## 다시 가져오기

[내보내기 스크립트](../../../client-unreal/Scripts/export_characters.py)에 `-- Archer`를 지정합니다. [제작 절차](../../../MANUAL.md)를 따라 `MMO_CHARACTER=Archer`로 가져오고 `-run=MmoCreateCharacterAssets -PlayerLODs`, `-run=MmoCreateCharacterAssets`, `-run=MmoCreateCharacterAssets -ReportTriangles` 순서로 실행합니다. 소켓만 다시 만들 때는 `-run=MmoCreateCharacterAssets -ArrowOnly`를 실행합니다. `Mmo.Look.Paths`로 전용 메시와 동작, 화살, 잔상을 검사합니다.

다시 가져온 동작은 언리얼의 `-run=pythonscript -script="$PWD/mmo/client-unreal/Scripts/check_archer.py"`로 확인합니다. [검사 스크립트](../../../client-unreal/Scripts/check_archer.py)는 공격과 기술에서 당기는 구간의 중지 관절(`middle_tip_r`)과 시위 사이 간격이 15 mm 이내인지, 화살이 당길 때 보이고 대기·발사 후에는 숨겨지는지 확인합니다. 당기기가 끝날 때 Blender에서 잰 화살촉과 언리얼의 발사 소켓 사이에 5 mm를 넘는 차이가 있으면 검사에 실패합니다.
