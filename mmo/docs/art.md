# 그림 목록

MMORPG(`mmo/`)에 들어간 그림과 그 출처입니다. 받은 팩의 원본은 저장소에 두지 않고 받는 곳과 가져오는 스크립트만 적으며, 두 엔진이 함께 읽을 원본(맵의 것과 움직이지 않는 개체의 FBX, 캐릭터의 FBX와 텍스처, 아이콘, 이펙트 그림, 소리, UI 그림)은 `mmo/art/`에 둡니다(LFS). 가져온 에셋(`client-unreal/Content/`)은 LFS로 커밋합니다. 엔진의 마네킹 등 Epic 콘텐츠는 공개 저장소에 올릴 수 없어 쓰지 않습니다.

## 필요한 것

게임에 들어갈 그림과 소리의 목록입니다(2026-11-14, backlog 73). 직접 만든 것, CC0, 생성 도구로 만든 것(99부터. 도구와 약관은 아래 "UI 그림")만 넣습니다. 그림이 없는 것은 자리 표시로 두고 기능 항목은 자리 표시로 끝낼 수 있으며, 실제 것으로 바꾸는 것은 backlog 91입니다. "정하지 않음"은 91이 고르고 그때 받는 곳, 라이선스, 가져오는 스크립트를 이 문서의 표에 적습니다.

| 무엇 | 수 | 지금 | 넣을 것 |
|---|---|---|---|
| 캐릭터 메시 | 3(기사, 마법사, 엘프 궁수) | 타이틀 기사와 새 로브의 마법사, 은발의 엘프 궁수. 아래 "게임용 캐릭터 베이크" 참조 | - |
| 몬스터 메시 | 9종과 필드 보스 1 | 있음(골격은 아래 "몬스터·소환수·NPC", 본체는 "게임용 캐릭터 베이크") | - |
| NPC 메시 | 5종(상점, 창고, 제작, 퀘스트, 경비병) | 있음(아래 "몬스터·소환수·NPC") | - |
| 채집물 메시 | 6종(나무·광석·약초 × 2단계) | 있음(아래 "맵의 것과 움직이지 않는 개체") | - |
| 무기 메시 | 2(검, 지팡이) | `celestial.blend`에서 직업별 장비를 `Weapon_R` 뼈에 붙이고 장착 상태에 따라 표시 | 장비 등급별 메시 구분은 없음 |
| 바닥 아이템 메시 | 2 | 있음(주머니와 금화) | - |
| 환경 메시 | 기본 필드 58종(배치 21종과 변형, 장식 식생 등), Tripo 소품 3종과 건물 5종, 선택 회랑 1종 | 있음(아래 "맵의 것과 움직이지 않는 개체") | - |
| 땅 텍스처 | 5(풀, 숲 바닥, 흙, 돌길, 그을린 땅)와 노멀 2, 노이즈 1 | 있음(아래 "땅 텍스처". Codex image_gen, 103) | - |
| 캐릭터 애니메이션 | 대기, 달리기, 공격, 피격, 죽음, 시전 | 기사는 CMU 모션 캡처와 기존 리그에 맞춘 동작 10종, 마법사는 전용 골격과 동작 16종, 엘프 궁수는 전용 골격과 동작 11종 | - |
| 채집·제작·귀환 동작 | 3 | 채집과 제작은 기사가 CMU 02_06을 옮긴 `Gather`, 마법사가 `Gather`. 귀환은 없음 | - |
| 몬스터 애니메이션 | 종마다 대기, 걷기, 공격, 피격, 죽음 | 있음(슬라임과 해골은 피격 동작이 없음) | - |
| 소환수 메시와 애니메이션(95) | 1(정령): 대기, 걷기, 공격, 피격, 죽음과 나타나고 사라지는 이펙트 | 메시와 동작은 있음(Ghost). 나타나고 사라지는 이펙트는 아래 "이펙트와 소리" | 이펙트는 정하지 않음 |
| 펫 메시와 애니메이션(96) | 2(고양이, 부엉이): 걷기, 줍기 | 있음(아래 "몬스터·소환수·NPC"). 줍기 동작은 없음 | - |
| 아이템 아이콘 | 장비 21종, 소모품 18(물약 4, 귀환·강화 주문서 2, 스킬북 10, 펫 2), 재료 15(채집 6, 몬스터 부산물 9) | 있음(아래 "아이콘". Codex image_gen, 100. 스킬북은 직업마다 한 그림) | - |
| 스킬 아이콘 | 12(소환 95 포함) | 있음(아래 "아이콘". 100) | - |
| 효과 아이콘 | 4와 전투 상태, 선공 표시 | 효과 4는 있음(HUD의 아이콘 칸. 100). 전투 상태와 선공 표시는 HUD의 글 한 줄 | - |
| UI 그림(바의 광택 채움, 조이스틱, 로딩 배경, 로그인과 캐릭터 선택) | 8 | 있음(아래 "UI 그림". Codex image_gen, 99). 공용 창 판·버튼·바의 바탕·칸은 101에서 그림 대신 선으로 그림 | - |
| 메뉴와 버튼 아이콘 | 메뉴 5(가방, 캐릭터, 스킬, 퀘스트, 설정)와 터치 버튼 | 메뉴 5는 있음(100). 터치 버튼은 글을 쓴 버튼 | 터치 버튼은 정하지 않음 |
| 글꼴 | 한글과 영문이 함께 나오는 것 1 | 엔진 기본 글꼴(한글도 그려짐) | 정하지 않음. CC0 글꼴이 없으면 엔진 기본 글꼴로 둠 |
| 이펙트와 소리 | 아래 "이펙트와 소리"와 보스 등장(소리는 있음, 이펙트는 자리 표시) | 아래 표의 자리 표시(레벨 업은 31, 줍기는 33, 강화의 소리는 35가 더함). 보스 등장은 43이 연출 표에 줄을 더함 | 정하지 않음 |

- 개체의 자리 표시: 표현 표(`/Game/Characters/DA_EntityVisuals`)에 줄이 없는 템플릿은 개체 종류마다의 도형과 색(`Placeholders`)으로 그립니다. 플레이어 파란 원기둥, 몬스터 빨간 원기둥, NPC 초록 원기둥, 채집물 갈색 원뿔, 바닥 아이템 노란 상자, 소환수 보라색 구(95)이고, 재질은 `M_Placeholder`(색은 커스텀 프리미티브 데이터)입니다. 그림이 생기면 표에 줄을 더할 뿐 자리 표시는 그대로 둡니다.
- 아이콘 표: `/Game/UI/DA_Icons`(아이템, 스킬, 효과의 번호 → 그림의 소프트 참조. 아래 "아이콘")입니다. 줄이 없는 것은 이름의 첫 글자를 크게 쓴 글자 아이콘이라, 한 직업의 스킬은 두 언어 모두 첫 글자가 다르게 짓습니다(엔진 없는 테스트가 봄).

## 만든 에셋

`client-unreal/Content/`에서 바깥의 원본 없이 코드로 만든 것입니다. 모두 직접 만든 것이고 손으로 고치지 않으며, 만드는 것을 고쳐 다시 만듭니다.

| 에셋 | 만드는 것 |
|---|---|
| `Maps/Field`, `Materials/M_Ground`, `M_Foliage`, `M_Sky`, `M_Placeholder`, `Environment/Ground/`(`mmo/art/ground/`에서) | `Scripts/create_content.py`(땅, 해, 하늘, 안개, 포스트 프로세스, 머티리얼, 땅 텍스처) |
| `Environment/T_GroundMask`, `Environment/T_GroundOcclusion`, `Environment/MI_Ground`, `Maps/Field_BuiltData`, `Field`의 맵 액터와 `Foliage` | 에디터 모듈의 `MmoBuildMap`(맵에 놓인 것, 변형, 땅의 마스크와 AO, 흩은 풀, 반사 캡처와 국소 안개) |
| `Characters/Rotunda` | `Scripts/create_gallery.py`가 `mmo/art/environment/Rotunda.fbx`를 가져와 `M_Frontier`를 연결 |
| `Characters/M_Character`, `Characters/M_CharacterPBR`, `Characters/M_Celestial`, `Characters/M_EntityColor`, `Materials/M_EntityProp` | `Scripts/create_entity_materials.py`(가져온 텍스처나 원본의 색을 받는 머티리얼) |
| `Environment/Tripo/` | `Scripts/import_props.py`가 `art/field_props/`에서 우물, 쓰러진 나무, 층진 바위, 마을 건물 5종과 개별 PBR 맵을 가져옴 |
| `Environment/`의 필드 소품, `Environment/Foliage/`, `Environment/Frontier/`, `Props/` | `Scripts/import_props.py`가 자체 제작한 FBX와 공용 아틀라스에서 생성 |
| `Characters/<직업>/MI_*` | `Scripts/import_characters.py` |
| `Characters/Cast/<이름>/` | [게임용 캐릭터](../art/characters/cast/)와 `Scripts/import_cast.py` |
| 초기 주민 `Creatures/Townsfolk/`, `Characters/M_Townsfolk` | [주민 조형](../art/models/townsfolk/build.py), `Scripts/create_entity_materials.py`, `Scripts/import_townsfolk.py` |
| `Creatures/<이름>/` 원본 팩(메시, 스켈레톤, 애니메이션, 머티리얼 인스턴스) | `Scripts/import_creatures.py`(아래 "몬스터·소환수·NPC"의 원본에서) |
| `Characters/<직업>/ABP_*`, `BS_*_Locomotion`, `Creatures/<이름>/ABP_*`, `BS_*_Locomotion`, `Characters/DA_EntityVisuals` | 에디터 모듈의 `MmoCreateCharacterAssets` |
| `UI/WBP_*`, `UI/DA_Icons`, `UI/Art/`(`mmo/art/ui/`에서) | 에디터 모듈의 `MmoCreateWidgets` |
| `Effects/` 전부 | 에디터 모듈의 `MmoCreateEffectAssets`(아래 "이펙트와 소리") |

## 캐릭터

### 세 직업의 동작과 재질

2026-12-19. [ROM 공식 전투 시연](https://rom.redlabgames.net/en/game_03.html)에서 준비, 발동, 회수 시점을 비교했습니다. 검과 지팡이, 활의 기본 시연에 직업별 기술 시연 두 편씩을 더해 살폈습니다. 본체와 장비는 자체 블렌더 파일과 기존 골격을 씁니다. [의상 베이크](../client-unreal/Scripts/wardrobe.py)는 기본 자세의 위치와 원단 색을 함께 사용합니다. 직물에 문장을 놓고 자수 높이를 노멀에, 실의 광택을 ORM에 반영합니다.

- [기사의 검](https://rom.redlabgames.net/common/pc/video/UI_Lobby_Knight_Sword.mp4#t=2.1)에서 베기 전후 자세를 살폈습니다. `Attack`과 `Skill`의 검이 내려올 때 상체에 무게를 싣고, 망토 네 마디가 순서대로 멈춥니다. 망토의 태양 아래에 날개와 검을 새겼습니다.
- [마법사의 지팡이](https://rom.redlabgames.net/common/pc/video/UI_Lobby_Magician_Staff.mp4#t=1.6)에서 지팡이 끝의 빛과 목표의 폭발을 나누어 봤습니다. `Attack`, `Skill`, `Bolt`, `Frost`에서 상체가 주문을 밀어내면 남청색 외투가 뒤따릅니다. 수정의 청색이 프레임 안쪽에 반사되고 시전 중 빛이 중앙으로 모입니다.
- [궁수의 활](https://rom.redlabgames.net/common/pc/video/UI_Lobby_Ranger_Bow.mp4#t=0.4)에서 놓은 뒤 팔을 내리는 시점을 비교했습니다. `Attack`과 `Skill` 모두 발사 프레임은 0.5초입니다. 활을 든 팔은 잠시 유지하고 머리카락과 옷자락은 시차를 두고 멈춥니다. 비취색 활대와 직선 기술의 잎맥 모양 빛을 금색 중심과 분리했습니다.

세 직업의 선택 대기와 필드 대기는 호흡에 따른 몸통 회전과 시선 이동이 같은 프레임에 멈추지 않게 했습니다. 블렌더에서 시작과 마지막 자세를 비교하고 언리얼에서 저장된 동작의 반복 경계를 검사합니다. 단상은 넓은 전면광과 양옆의 좁은 반사광을 씁니다. 마법사와 궁수는 기본색과 ORM의 알파 채널에 눈 영역과 눈꺼풀의 상대 높이를 담고, 선택 화면에서만 이 영역에 눈꺼풀과 속눈썹을 그립니다. 본체의 색, 노멀, 가림, 거칠기, 금속성 채널은 그대로 사용합니다.

[직업별 플레이 영상](https://www.youtube.com/watch?v=Vq5deI2ncY0&t=10s)에서 검이 닿은 곳에 모이는 짧은 섬광과 31초 무렵 부채꼴로 갈라지는 가는 선을 봤습니다. [마법사 사냥 영상](https://www.youtube.com/watch?v=Fsx9oKn-r9w&t=276s)의 던전에서는 적이 겹칠 때 피격 글자가 보이는 높이와 인물의 간격을 확인했습니다.

블렌더에서 걷기와 달리기의 발 미끄러짐을 측정했습니다. 연속한 두 프레임에 바닥 1cm 안에 있는 같은 정점의 전후 속도 오차를 거리로 계산하고 프레임별 중앙값을 평균했습니다. 게임에서 가속하거나 방향을 바꾸는 동안의 측정값은 아닙니다.

| 직업 | 걷기 2m/s | 달리기 6m/s | 변경한 부분 |
| --- | ---: | ---: | --- |
| 기사 | 0.93mm | 1.49mm | 하체 유지, 상체의 기울기와 망토의 시차 |
| 마법사 | 1.09mm | 0.31mm | 골반 높이, 발 구름과 지팡이를 든 팔 |
| 엘프 궁수 | 0.45mm | 0.13mm | 보폭, 무릎의 굽힘 방향, 활과 화살통 주위의 간격 |

게임용 블렌더 원본에서 지팡이 수정은 굴곡이 구분되도록 면마다 법선을 나눴고 양쪽 받침에 금색 호를 둘렀습니다. 활대의 중간 단면을 곡선을 따라 추가하고 수정 주위와 활 끝에 금속 잎을 만들었습니다. 시위와 화살촉은 기존 뼈를 유지합니다. 왼손 장갑은 활에 감기고 오른손 장갑은 검지와 중지 사이에 화살깃이 들어가도록 조형했습니다. 12개 동작 모두 왼손에 대한 활의 상대 변환을 고정했습니다. 오른손과 시위를 함께 들어 화살이 황동 받침 위에 놓이게 했습니다. 활을 놓을 때 오른손은 귀 옆을 따라 뒤로 빠진 뒤 손가락을 폅니다. 위팔에는 단면을 하나씩 추가해 어깨부터 팔꿈치까지 매끄럽게 굽힙니다. 시위가 돌아올 때는 장전된 화살을 작게 줄이는 동안 화살촉도 앞으로 보내 받침에 걸리지 않게 합니다. 화살통은 등판에 두 줄의 가죽끈으로 연결했습니다. 추가된 장식은 각각 기존 무기 재질을 함께 씁니다.

2026-12-17. 기존 Tripo 원본을 유지하고 게임용 메시에서 어깨와 옷자락의 윤곽, 장비의 면 경계를 다듬었습니다. 얼굴과 의상 색은 유지합니다. 본체의 노멀에 기본색의 미세한 명암을 반영하고 UV에서 피부와 금속 장식을 구분해 ORM의 거칠기와 금속성을 조정했습니다. [블렌더의 AO](https://docs.blender.org/manual/en/latest/render/shader_nodes/input/ao.html)를 사용하는 지역 몬스터 20종은 [본체 UV에 맞춘 2K 베이크](../art/models/field/reserve/rig/occlusion.py)로 갑옷 안쪽과 옷 주름에 가림을 더했습니다. R에 가림을 쓰고 원래의 거칠기(G)와 금속성(B)은 보존합니다. 독립된 장비 슬롯은 베이크에서 뺍니다. 서로 다른 채널이 색 블록 경계를 공유하는 오류를 줄이기 위해 언리얼에서는 본체 ORM을 BC7로 읽습니다.

에픽의 [텍스처 스트리밍 정확도](https://dev.epicgames.com/documentation/unreal-engine/building-texture-streaming-data-in-unreal-engine) 안내를 기준으로 마을의 의상 해상도를 점검했습니다. 캐릭터에 가까이 갔을 때만 스트리밍 배율을 올립니다. 1920×1080 높은 품질에서 상인 옆을 측정하면 다섯 NPC의 기본색·노멀·ORM 합계가 기본 시점 2.18 MiB, 확대 시점 8.18 MiB였습니다. 같은 조건에서 모든 주민에 이 배율을 쓰면 5.75 MiB, 20.75 MiB까지 올라갔습니다. 에디터의 Mac 게임 실행 중 관찰치이며 다른 장비와 스트리밍 상황에서는 달라집니다.

세 주인공과 마을 NPC 다섯 역할의 기본색·ORM은 BC7이며 노멀은 BC5입니다. [언리얼의 합성 텍스처](https://dev.epicgames.com/documentation/unreal-engine/composite-texture?application_version=4.27)로 노멀과 ORM의 거칠기(G)를 연결합니다. 합성 강도는 0.26으로 두고 미세한 금속 장식이 멀리서 지나치게 반짝이지 않게 합니다. 장비는 [머티리얼 생성 스크립트](../client-unreal/Scripts/create_entity_materials.py)의 UV 팔레트에서 금속성·거칠기·가림·발광을 계산합니다.

- 걷기와 달리기는 30 fps에서 기사 24·16프레임, 궁수 26·18프레임 간격으로 반복합니다. 마법사는 50 fps에서 44·30프레임 간격으로 반복합니다. 양 끝에 같은 자세를 두고 몸통과 팔다리가 교대로 움직일 때 망토·옷자락·머리카락은 뒤따라 움직입니다.
- 마법사는 주문을 모을 때와 놓을 때의 손 움직임을 나누고 지팡이에 맞춰 손가락을 굽혔습니다. 궁수는 기본 공격과 스킬의 무릎 굽힘, 상체 기울기, 발사 후 동작이 다릅니다.
- [세 직업 검사](../client-unreal/Scripts/check_player_assets.py)는 기사의 방패 치기, 수호, 회전 베기, 분노와 마법사 전용 주문 6종, 궁수의 매의 눈과 화살비를 포함한 41개 동작과 세 단계 LOD를 확인합니다. 장비 포함 LOD 0의 렌더 정점은 10,000개를 넘을 수 없습니다. 동작을 직업별 원본 프레임 속도로 읽고 골반·머리·양손·양발의 위치를 확인합니다. 사망을 제외하고 처음과 끝에서 각 관절의 위치 차이는 3 mm 이하여야 합니다. [궁수 검사](../client-unreal/Scripts/check_archer.py)는 시위와 손, 발사 전후 화살의 표시를 확인합니다.

### 타이틀 기사

2026-12-16. [로그인 타이틀 왼쪽의 기사](../art/ui/login_knight.png)를 바탕으로 Codex image_gen에서 [전신 시트](../art/models/knight_tripo/Turnaround.png)를 새로 그렸습니다. [시트 생성 프롬프트](../art/models/knight_tripo/prompt.txt)에 원화에서 보이지 않는 하체의 판금과 장화, 바람 없이 늘어뜨린 망토를 지정했습니다.

- Tripo에는 시트에서 잘라 낸 480×818 이미지 네 장만 보냈습니다. 원점은 왼쪽 위이며 각 이미지의 시작 x 좌표는 정면 24, 왼쪽을 보는 측면 1440, 후면 960, 오른쪽을 보는 측면 485입니다. y는 모두 0입니다.
- [하이폴 원본](../art/models/knight_tripo/SolarKnight.glb)은 Tripo HD v3.5 Detailed 멀티뷰로 생성했습니다. 모델 ID는 `01a27a97-5221-77b4-87ac-a2f0ed6e2f38`입니다. 공개 배포 시 [기존 Tripo 출력과 같은 플랜 확인 기준](../art/models/prompts.md#시작-전에-유료-플랜)을 따릅니다.
- Blender 5.3에서 메시 1개, 버텍스 2,592,133개, 삼각형 4,994,418개, UV 1세트를 확인했습니다. 2048×2048 기본색, 노멀, 거칠기(G)·금속도(B) 통합 맵이 GLB에 들어 있습니다.

[리타기팅용 원본](../art/models/knight_tripo/game/SolarKnight_Game.blend)은 위 하이폴에서 UV 경계의 중복 정점을 합친 뒤 두 단계로 단순화한 메시입니다. 손가락·투구·무릎·망토의 정점을 더 보존했습니다. 게임용 기사만 키 180cm를 유지하며 투구 꼭대기부터 턱 끝까지를 22.5cm로 맞춰 8등신으로 조정했습니다. 장화 위에서 골반까지 다리와 뼈를 함께 늘리고, 투구 턱은 목을 따라 휘지 않도록 머리뼈에 고정했습니다. 본체는 정점 3,045개, 삼각형 6,386개입니다. 새 UV에 원본 기본색과 노멀, 거칠기·금속도를 다시 굽고 주변광 차폐를 ORM의 R 채널에 담았습니다. 세 장 모두 2K이며 블렌더 파일에 내장했습니다.

[초기 리그 제작](../client-unreal/Scripts/export_knight.py) 때 원본의 뼈 56개에 장비용 뼈를 추가하고 UAL 동작 7개를 옮겼습니다. [최종 원본](../art/models/knight_tripo/game/SolarKnight_Animated.blend)은 이 리그를 단위 높이로 저장하며 걷기와 선택 대기, 수호, 방패 치기, 분노와 회전 베기를 포함한 13개 동작을 담습니다. 장갑은 손가락별로 세 마디에 연결하고 망토는 등부터 아래까지 네 마디로 나눠 동작에 맞춰 움직입니다. 한 정점에 영향을 주는 뼈는 최대 4개입니다. [게임용 FBX](../art/characters/knight.fbx)는 장비 620삼각형을 더해 총 7,006삼각형, 뼈 57개입니다. 언리얼 LOD 0에서는 UV와 법선 경계에서 나뉜 정점까지 본체 8,102개, 장비 1,458개로 총 9,560개입니다. 손등과 손가락의 강철판, 안쪽 가죽, 황동 테는 별도 UV에 굽습니다. 검신의 길이 방향 홈과 가드의 깃은 기본 자세의 단면에 맞춰 `Celestial.ush`에서 새깁니다. 투구의 굴곡은 원본 표면에 맞춰 정점을 재배치하고, 면갑의 세로 홈은 색과 접선 노멀로 표현했습니다.

필드 기사 동작은 [CMU Graphics Lab](https://mocap.cs.cmu.edu/)의 공개 모션 캡처를 기존 골격에 맞춰 옮겼습니다. 원본 ASF·AMC 파일은 포함하지 않습니다. 최종 원본에 30 fps로 키를 구워 두었으므로 위의 초기 리그 제작 단계를 반복할 필요가 없습니다.

| 동작 | 바탕이 된 동작 | 조정한 부분 |
| --- | --- | --- |
| 걷기·달리기 | CMU `02_01`, `09_01` | 루트 이동을 제거하고 2·6 m/s에서 발이 닿는 동안 다리 관절을 역운동학으로 보정 |
| 기본 공격·스킬 | CMU `02_07`의 서로 다른 두 구간 | 게임의 판정 시각에 맞춰 속도 조정, 오른손에 검을 고정하고 베는 궤적에 따라 아래팔 회전 |
| 분노 | 기사 전용 키프레임 | 무릎을 굽히며 검을 모았다가 가슴을 열고 양팔을 뻗습니다. 30 fps로 46개 자세이며, 19번째 자세에 맞춰 검이 올라가고 불이 솟습니다. |
| 방패 치기 | 기사 전용 키프레임 | 골반과 어깨를 이동시키고 0.28초 타격 때 왼쪽 팔뚝을 앞세웁니다. `hand_l`에 매달린 방패의 방향은 타격 대상을 따릅니다. |
| 수호 | 기사 전용 키프레임 | 태양검을 세우고 왼팔을 내밉니다. 망토는 어깨의 움직임을 따라 흔들린 뒤 대기 자세로 돌아옵니다. |
| 회전 베기 | 기본 공격·스킬의 동작과 전용 키프레임 | 디딤발을 안으로 옮기고 발 앞쪽을 중심으로 한 바퀴 회전합니다. 감속할 때 오른발을 딛고 망토가 뒤따릅니다. |
| 채집 | CMU `02_06` | 왼손으로 집도록 상체를 좌우 반전하고 망토와 골반 높이 보정 |
| 피격·사망 | 기존 Universal Animation Library 동작 | 필드 대기 자세에서 연결하고 손가락과 장비가 함께 움직이도록 수정 |
| 필드 대기 | 기사 전용 키프레임 | 3초간의 호흡과 체중 이동을 반복 |

[내보내기 검사](../client-unreal/Scripts/export_characters.py)는 기사 동작 13개를 ¼프레임마다 검사합니다. 오른손과 무기 뼈의 상대 변환을 확인합니다. 정수 프레임에서 본체 모서리가 원래보다 11 cm 넘게 늘어나면 실패합니다. 기본 공격 13~15, 스킬 9~11, 회전 베기 9~21프레임에서 검끝의 앞뒤 위치 차를 검의 길이에 수직인 평면 위로 투영합니다. 이 진행 방향과 날의 각도 차가 5도를 넘으면 내보내기를 중단합니다. 본체와 장비가 교차하거나 평지 아래로 2 mm 넘게 내려가면 실패합니다. 걷기와 달리기는 연속한 두 정수 프레임에서 지면 1 cm 이내에 머문 정점의 전후 이동량에 캐릭터 이동량을 반영합니다. 프레임별 절댓값 중앙값을 평균한 값이 10 mm를 넘거나 접지 표본이 없으면 실패합니다. 경사면이나 중간 속도의 혼합 자세는 이 수치에 포함되지 않습니다.

> The data used in this project was obtained from mocap.cs.cmu.edu. The database was created with funding from NSF EIA-0196217.

선택 단상의 기사는 발을 고정하고 곧게 서서 천천히 숨을 쉽니다. `export_knight.py`의 `selection_idle`으로 만든 `SelectionIdle`에 호흡과 시선 이동을 더했습니다. 30 fps에서 4초마다 반복합니다. 등과 투구, 망토 네 마디가 시차를 두고 움직입니다. 선택 동작에서는 몸을 비스듬히 돌리고 오른팔을 내립니다. 장비 뼈 `Weapon_R`과 오른손의 손가락 15마디에 각각 다른 회전값을 줍니다. 내보내기 전에 `check_selection_pose`가 121프레임 모두에서 양팔의 굽힘 방향, 오른손목 각도, 본체와 검의 교차를 검사합니다. 골반의 회전을 제거한 옆모습에서 팔꿈치가 어깨와 손목을 잇는 선 뒤에 있어야 합니다. 오른팔의 팔꿈치에서 손목까지의 방향과 손목에서 중지 첫 마디까지의 방향이 8도 넘게 벌어지면 이 선택 동작의 내보내기를 중단합니다. 손가락과 손잡이를 포함해 두 메시가 교차해도 중단합니다. 필드 동작 7개는 이 뼈의 기본 위치와 회전을 첫 프레임에 기록해 FBX를 내보낼 때 선택 자세가 섞이지 않게 합니다. 선택 화면은 표현 표의 이 동작을 재생하고 필드는 기존 `Idle`과 `Run`을 블렌딩합니다. [장비 모델](../art/models/celestial.blend)의 `Weapon_Sword`는 금빛 날개가 둘러싼 태양과 푸른 수정으로 갑옷 문양을 이어갑니다. 마법사의 `Weapon_Staff`는 그대로입니다.

이전 기사 V3의 원본과 게임용 모델은 [knight_v3](../art/models/knight_v3/)에 보관합니다. 당시 게임용 본체도 6,386삼각형이었습니다.

이전 기사(107)의 Tripo 원본은 `mmo/art/models/knight/`에 보관합니다. 제작 기록은 `mmo/art/models/prompts.md`에 있습니다.

| 무엇 | 원본 | 받는 곳 | 라이선스 |
|---|---|---|---|
| 타이틀 기사 메시와 텍스처 | Tripo HD v3.5 Detailed에서 생성하고 Blender에서 경량화·리깅·베이크 | 위 게임용 원본 | [Tripo 출력 확인 기준](../art/models/prompts.md#시작-전에-유료-플랜) |
| 이전 기사(보관용) | Tripo(삼각형 5,451) | 사용자가 Tripo에서 만듦 | 유료 플랜으로 만든 출력은 사용자의 것입니다([Tripo 도움말](https://www.tripo3d.ai/help/privacy-policy/how-to-use-tripo-models-commercially), 약관 5.2.2. 무료 플랜의 출력은 Tripo의 것이라 넣지 않음) |
| 어라운드 시트 | Codex image_gen | 아래 "UI 그림"과 같음 | 아래 "UI 그림"과 같음 |
| 동작 `Sword_Idle`(대기), `Jog_Fwd_Loop`(달리기), `Sword_Attack`(공격), `Hit_Chest`(피격), `Death01`(죽음) | Universal Animation Library(Standard, `UAL1_Standard.fbx`의 제자리 판) | [itch.io: Universal Animation Library](https://quaternius.itch.io/universal-animation-library) (`Universal Animation Library[Standard].zip`, 15.9 MB) | CC0 1.0(팩의 License.txt) |
| 동작 `Sword_Regular_A`·`_A_Rec`(스킬), `Farm_Harvest`(채집) | Universal Animation Library 2(Standard, `UAL2_Standard.fbx`의 제자리 판) | [itch.io: Universal Animation Library 2](https://quaternius.itch.io/universal-animation-library-2) (`Universal Animation Library 2[Standard].zip`, 18.7 MB) | CC0 1.0(팩의 License.txt) |
| 기사 검과 이전 지팡이 | `mmo/art/models/celestial.blend`(각각 삼각형 620개, 624개) | 현재 마법사의 지팡이는 마법사 게임용 원본에 포함 | 자체 제작 |

- UAL의 zip은 `MMO_ART_SOURCE`의 `ual1/`, `ual2/`에 받은 대로 풉니다. 두 팩에 함께 받았지만 쓰지 않은 동작이 많습니다(마법사, NPC, 고블린·오크, 해골에 쓸 것은 `prompts.md`의 "동작").
- 세 직업의 장비는 `M_Celestial`로 금속성, 거칠기, 발광을 구분합니다. [Celestial.ush](../client-unreal/Scripts/Celestial.ush)에서 변형 전 좌표로 무늬와 표면 기울기를 구합니다. 지팡이의 수정은 일곱 면에서 시선에 따라 달라지는 빛을 근사합니다.

### 별의 마법사

[네 방향 원화](../art/models/mage_tripo/Turnaround.png)와 [Tripo HD v3.5 Detailed 원본](../art/models/mage_tripo/Mage.glb)을 보관합니다. 처음 전송한 정면 칸에 다른 방향의 일부가 들어가 Blender에서 실제 생성된 얼굴·가슴·로브·양팔을 확인했습니다. 생성한 4,958,392삼각형 원본에서 본체 6,100삼각형으로 줄이고 노멀과 색, 표면 정보를 새 UV에 구웠습니다. 33개 뼈에 로브 양쪽, 손가락과 별 모양 지팡이가 포함됩니다. 오른손은 자루를 감싸도록 손바닥과 다섯 손가락을 다시 조형하고 손목에 소매 장식을 연결했습니다. 지팡이는 모든 동작에서 오른손을 기준으로 같은 위치와 방향을 유지합니다. 언리얼 LOD 0은 본체 8,154버텍스와 장비 1,704버텍스입니다. 합계 9,858버텍스이며 LOD별 삼각형은 8,988개, 2,246개, 1,122개입니다. 본체는 원본에 맞춰 얼굴 윤곽을 다듬고 머리뼈를 따라 움직이는 머리카락 다섯 가닥을 더해 최종 6,698삼각형입니다. `Mage_Game.blend`는 50fps입니다. `Bolt`와 `Frost`의 발동은 시작에서 28프레임 뒤, `Meteor`와 `Pyro`는 각각 75프레임과 100프레임 뒤입니다. 기본 공격은 20프레임, 치유(`Heal`)는 50프레임, 정령 소환(`Spirit`)은 100프레임 뒤에 발동합니다.

[Staff Magic Kit 시연 영상](https://www.youtube.com/watch?v=MtB8G5f8OQc)의 이동, 전투 준비, 대기와 주문 자세를 참고해 블렌더에서 직접 키를 만들었습니다. 걷기와 달리기는 제자리에서 각각 44프레임과 30프레임을 반복하며 블렌드 스페이스의 속도는 초당 2m와 6m입니다. 선택 화면에서는 몸을 세우고 왼팔을 내리며 필드에서는 보폭을 벌리고 왼손을 들어 주문을 준비합니다. 마법사의 로브는 앞자락이 무릎 바깥으로 벌어지고 뒷부분은 두 옷자락 관절이 함께 받칩니다. 달릴 때는 보폭에 맞춰 자락이 뒤로 들리고, 쓰러질 때는 골반이 내려오면서 바닥을 따라 접힙니다. 지팡이를 잡은 손과 장비 사이의 상대 자세를 유지한 채 위팔을 움직여 자락을 비켜 갑니다. 쓰러지면 마지막 자세를 유지합니다.

`Characters/Mage`가 본체와 동작을 함께 소유합니다. 예전 `Cast/Mage` 데이터는 재수입에서 제외합니다.

### 이전 마법사(98) 제작 기록

2026-11-17(backlog 98). 사람 체형(약 7.4등신, 2천~3천 삼각형)의 System G6 팩입니다. Quaternius의 Modular Character Outfits는 판금 기사와 마법사 의상이 유료판에만 있어 쓰지 않았습니다(사용자가 Quaternius 밖에서 찾기로 정함). 원본은 Blender 2.79의 .blend라 Blender 5.3.0(`blender-5.3.0-macos-arm64.dmg`, 360 MB, download.blender.org, GPL. 배포처의 SHA-256을 확인하고 `~/.cache/blender/`에 둠)으로 열어 `client-unreal/Scripts/export_characters.py`가 `mmo/art/characters/`의 FBX와 텍스처로 냅니다(저장소에 둠). 원본 압축 파일은 `MMO_ART_SOURCE`의 `system-g6/`에 풉니다.

| 직업 | 원본(System G6의 `human_male.blend`) | 받는 곳 | 라이선스 | 가져오기 |
|---|---|---|---|---|
| 마법사 | 조각 `head_default`, `hair_2`, `light_armor`, `light_boots`, `light_gloves`, `light_helmet`(챙 넓은 모자). 동작 `idle_combat_two_handed_staff`(대기), `run`, `cast_two_handed_staff`(공격), `cast_unarmed_magic`(스킬), `channel_two_handed_staff`(시전), `gathering`, `death` | [OpenGameArt: Modular RPG Characters](https://opengameart.org/content/modular-rpg-characters) (`modular_rpg_characters.7z`, 16.6 MB) | [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) | `client-unreal/Scripts/export_characters.py` → `import_characters.py` |

- 갑옷 조각은 뼈의 버텍스 그룹만 있고 아마추어에 붙어 있지 않아 내보낼 때 붙입니다.
- 동작은 24 fps의 10–20프레임이고 피격 동작이 없습니다. 같은 팩의 여자 캐릭터(`human_female.blend`), 레인저(`medium_*`), 상인·대장장이·여관 주인 옷(`light_armor_2–4`), 활·석궁·방패·완드 동작은 아직 쓰지 않습니다.
- 앞의 캐릭터(2등신, Quaternius "RPG Characters - Nov 2020"의 `Warrior`와 `Wizard`)는 98에서 지웠습니다. 98의 기사(조각 `heavy_*`와 그 텍스처 넷)는 107에서 지웠습니다.

## 게임용 캐릭터 베이크

2026-12-14. [롬의 클래스 소개](https://rom.redlabgames.net/episode_amos/kr/)와 [인게임 화면](https://m.gamechosun.co.kr/news/view.php?no=202459)을 참고해 실루엣, 옷의 겹과 금속 테두리, 생물의 피부와 갈기 색을 정했습니다. [어라운드 시트와 정면 보충 시트](../art/models/cast/sheets/)은 Codex 내장 image_gen으로 제작했습니다. [생성 문구](../art/models/cast/sheets/prompt.txt)는 시트 이름 순으로 나눴습니다. 시트는 콘셉트용이며 관절 위치는 실제 골격에 맞습니다.

- 타이틀 기사는 본체 6,386삼각형과 장비 620삼각형을 유지합니다. `Direction.png`의 기사는 비교용으로만 그렸습니다. 마법사 1종, 주민 5종, 몬스터 10종, 정령 1종과 펫 2종이 이번 베이크 대상입니다.
- 상인 보리는 [상인 시트](../art/models/cast/merchant_sculpt/Turnaround.png)에서 만든 [Tripo GLB](../art/models/cast/merchant_tripo/Merchant.glb)를 사용합니다. 원본 119,640삼각형을 [게임용 상인](../art/models/cast/Merchant.blend) 6,386삼각형으로 줄이고 Quaternius OldClassy_Male의 골격과 동작을 연결했습니다. 원본의 이용 조건은 애니메이션 팩과 별개입니다. [변환 및 검수](../art/models/cast/merchant_tripo/README.md)를 참고합니다.
- [나머지 NPC 4종과 몬스터 10종](../art/models/cast/tripo/README.md)은 캐릭터마다 시트에서 네 방향을 추출해 Tripo Studio에서 원본 GLB를 만들었습니다. 각 캐릭터의 블렌더 파일에는 게임용 메시와 기존 동작용 골격, 2K PBR 맵을 보관합니다. 경비병 네 명은 같은 메시를 공유합니다.
- [전용 골격이 있는 동행 모델](../art/models/cast/familiars.py)은 블렌더의 cm 단위로 고밀도 조형과 저해상도 메시, 동작을 만듭니다. 동작마다 실제 변형된 메시를 평가해서 움직임이 없는 클립과 처음·끝 정점 간 거리가 0.02cm를 넘는 반복 클립을 거부합니다. 언리얼에서 골격과 재질, 정점 수를 확인하고 클립을 다시 열어 압축 후 관절의 처음과 끝을 대조합니다.
- [forms.py](../art/models/cast/forms.py)와 동행 모델 모듈에서 부위별 단면을 정의합니다. `bake.py`는 단면 사이를 보간하고 시트의 재질별 명암 무늬와 주름, 부식, 돌결을 더합니다. 고해상도 격자의 기준선을 추려 게임 메시를 만들고 작은 부품의 둘레를 줄여 기사 삼각형 수 안에 맞춥니다. 작은 동물은 더 적은 면을 씁니다. 각 .blend 안에서 숨긴 `High_<이름>`을 켜면 고해상도 조형이 보입니다. 원본 색은 점의 `Pigment` 속성에 있습니다.
- 마법사·소환수·펫은 각 부품에서 공유하는 UV로 하이폴리의 표면색과 접선 공간 법선을 옮깁니다. 가림은 로우폴리의 주변 형상에 광선을 쏜 값과 조각의 홈을 합칩니다. `BaseColor`만 sRGB이고 `Normal`은 Unreal에서 녹색 채널을 반전합니다. `ORM`에는 가림, 거칠기, 금속성을 순서대로 담습니다. 마법사·주민·몬스터는 2048², 소환수·펫은 1024²입니다.
- [모델별 삼각형 수](../art/models/cast/triangles.json)의 `low`는 본체, `equipment`는 별도 슬롯인 장비입니다. 둘을 더한 수가 언리얼의 LOD 0에 해당합니다. 각 캐릭터에 게임용 메시 한 단계만 있습니다. [실행 명령](../MANUAL.md)의 `-ReportTriangles`로 저장된 표현 표를 읽어 대조합니다. 몬스터는 UV와 법선 경계에서 나뉜 정점이 포함된 언리얼 LOD 0의 렌더 정점을 기준으로 검사합니다. 본체는 7,000개를 참고하되 형태와 움직임이 충분하면 더 적게 유지합니다. 장비를 합쳐 최대 10,000개까지 허용합니다. [모델별 측정값](../art/models/cast/tripo/README.md#몬스터-정점-수)은 삼각형 수와 별도로 관리합니다.
- 고블린의 곡도, 오크의 룬 망치, 해골의 장검, 트롤의 나무 몽둥이와 바위 거인의 수정 건틀릿은 [장비별 모델](../art/models/cast/tripo/relics.py)을 손과 함께 바인딩했습니다. 장비마다 256² 색상, 노멀, ORM을 별도 재질에 연결합니다.
- 슬라임, 버섯, 멧돼지, 고블린, 늑대, 고블린 궁수, 오크, 해골은 [게임용 이동과 일반 공격](../art/models/cast/tripo/monster_motion.py)을 사용합니다. 트롤과 바위 거인은 [확장 골격과 전용 동작](../art/models/cast/tripo/README.md)을 사용합니다. 두 모델의 대기, 걷기, 공격, 피격, 사망 동작은 블렌더에서 생성합니다. 아래 원본 팩 목록은 기본 골격과 원본 동작의 출처입니다.

## 몬스터·소환수·NPC

2026-11-17(backlog 91의 첫 단계). 주민과 기본 몬스터의 원본 골격과 동작은 Quaternius의 CC0 팩이고, 원본은 저장소 밖 `MMO_ART_SOURCE`(기본 `~/.cache/mmo-art-sources`)의 폴더에 두고 `Scripts/import_creatures.py`가 가져옵니다. 캐릭터와 같은 화풍의 몬스터가 모자라 CC0로 없는 것은 비슷한 모델로 대신했습니다(사용자가 정함). 크기는 표현 표의 줄마다 원하는 키로 맞춥니다.

| 무엇(데이터 id) | 원본 모델(팩) | 대체와 고침 |
|---|---|---|
| 슬라임(몬스터 1) | `Slime`(Animated Monster Pack) | 애니메이션에서 루트 트랙을 지움(바인드 포즈와 크기가 달라 보이지 않았음). 피격 동작 없음 |
| 버섯(2) | `Mushnub`(Ultimate Monsters) | Cute Monsters의 `Mushroom`은 대기 동작뿐이라 바꿈 |
| 멧돼지(3) | `Bull`(Ultimate Animated Animals) | 황소의 골격에 새 갈기와 엄니를 가진 멧돼지 |
| 고블린(4), 고블린 궁수(6) | `Goblin_Male`, `Goblin_Female`(Ultimate Animated Character Pack) | 고블린의 곡도 동작은 `Punch`에 저장. [초승달 활과 양팔 동작](../art/models/cast/tripo/archer.py)을 제작하고 궁수의 발사 동작을 기존 `Shoot_OneHanded` 경로에 저장 |
| 늑대(5) | `Wolf`(Ultimate Animated Animals) | Animal Pack Vol.2의 늑대는 공격·죽음이 없어 바꿈 |
| 오크(7) | `Orc`(Ultimate Monsters의 Big) | 룬 망치 동작은 `Punch`에 저장 |
| 해골(8) | `Skeleton`(Animated Monster Pack) | 장검 동작은 `Skeleton_Attack`에 저장. 피격 동작 없음 |
| 트롤(9) | `Cyclops`(Cute Animated Monsters) | 외눈 거인 골격 확장, 오른팔 휘두르기 |
| 돌거인(10, 필드 보스) | `Yeti`(Cute Animated Monsters) | 예티 골격 확장, 양손 내려찍기, 키 4.5 m |
| 정령(12, 소환수) | [전용 조형과 25본](../art/models/cast/wisp.py) | 세 겹 어깨 망토와 해진 천, 발광 보석, 대기·이동·공격·피격·사망 |
| 고양이(펫 1) | [전용 조형과 32본](../art/models/cast/tabby.py) | 목걸이 방울과 귀, 7마디 꼬리, 앞발과 뒷발을 엇갈리게 딛는 질주 |
| 부엉이(펫 2) | [전용 조형과 66본](../art/models/cast/horned.py) | 접힌 날개, 52장의 날개깃과 덮깃, 고개를 돌리는 대기와 주인을 따르는 비행 |
| 상인, 창고지기, 제작, 퀘스트, 경비병(NPC 1, 2, 7, 8, 3–6) | `OldClassy_Male`, `Worker_Male`, `Viking_Male`, `Wizard`, `Knight_Male`(Ultimate Animated Character Pack) | 이 팩에서는 뼈대와 동작을 사용. 게임용 메시는 아래의 주민 5종 |

[주민 5종의 초기 조형](../art/models/townsfolk/build.py)은 이전 제작 기록입니다. 상인은 깃털 모자와 망토, 창고지기는 두건과 문서통, 장인은 가죽 앞치마와 고글, 퀘스트 안내인은 보라색 모자와 긴 수염, 경비병은 견갑과 붉은 투구 장식으로 구분합니다. 현재 주민의 골격과 애니메이션은 원본 캐릭터 팩에서 읽습니다. 게임은 `/Game/Characters/Cast`의 본체와 PBR 인스턴스를 씁니다.

| 팩(`MMO_ART_SOURCE` 안의 폴더) | 받는 곳 | 라이선스 |
|---|---|---|
| Animated Monster Pack(`monster-pack/`) | [OpenGameArt: LowPoly Animated Monsters](https://opengameart.org/content/lowpoly-animated-monsters) (`Animated Monster Pack by @Quaternius.zip`, 1.3 MB) | CC0 1.0(팩의 License.txt) |
| Cute Animated Monsters(`cute-monsters/`) | [OpenGameArt: Textured Cute Monster Pack](https://opengameart.org/content/textured-cute-monster-pack) (`cute_animated_monsters_-_aug_2020.zip`, 9.7 MB) | CC0 1.0(페이지) |
| Ultimate Animated Character Pack(`character-pack/`) | [OpenGameArt: Animated Characters Pack](https://opengameart.org/content/animated-characters-pack) (`ultimate_animated_character_pack_by_quaternius.zip`, 46.2 MB) | CC0 1.0(페이지) |
| Ultimate Monsters(`ultimate-monsters/`) | [quaternius.com: Ultimate Monsters](https://quaternius.com/packs/ultimatemonsters.html)의 Google Drive에서 낱개로: `Mushnub.fbx`, `Orc.fbx`(Big), `Cat.fbx`·`Birb.fbx`(이전 펫), `Atlas_Monsters.png`, `License.txt` | CC0 1.0(License.txt) |
| Ultimate Animated Animals(`ultimate-animals/`) | [quaternius.com: Ultimate Animated Animals](https://quaternius.com/packs/ultimateanimatedanimals.html)의 Google Drive에서 낱개로: `Wolf.fbx`, `Bull.fbx`, `License.txt` | CC0 1.0(License.txt) |

- OpenGameArt의 zip은 받은 대로 각 폴더에 풀고(그 안의 `FBX/`, `Textures/`를 씀), Drive의 낱개 파일은 폴더 바로 아래에 둡니다.
- 함께 받았지만 쓰지 않은 것: Animal Pack Vol.2(OpenGameArt `Animal Pack Vol.2 by @Quaternius.zip`, 2.0 MB, CC0. 고양이·독수리·늑대가 대기와 걷기뿐).
- 버린 후보: Quaternius의 Bestiary·Fantasy Races는 CC0가 아니라 자체 라이선스(QAL)이고, OpenGameArt의 "496 pixel art icons"는 CC0로 적혀 있지만 CC-BY 3.0인 그림이 섞여 있습니다(91의 조사, 2026-11-17).

## 맵의 것과 움직이지 않는 개체

2026-12-14. 마을의 석조 건물·종탑·시장, 바위와 산, 활엽수·자작나무·침엽수·고사목과 작은 식생을 새로 모델링했습니다. 이전에 쓴 Quaternius의 Ultimate Nature Pack과 Medieval Village Pack(CC0)은 현재 배경 제작에 쓰지 않습니다. `M_Foliage`와 `M_EntityProp`은 이전 버전용입니다.

- 초기 수작업 모델의 주택에는 돌출창과 처마 받침, 저택에는 황동 난간과 발코니를 추가했습니다. 종탑 양면에 시계가 있고 두 종류의 가판대에는 철제 등과 문장이 달립니다. 우물에는 도르래 손잡이와 물동이 고리를 달았습니다.
- [Blender 원본](../art/models/field/)의 `surfaces.py`가 기와, 석재, 나뭇결, 금속, 잎 등 64가지 부조(각 241×241점)를 `Reliefs.blend`에 저장합니다. `forms.py`에 모델별 형태가 있고 `build.py`가 부조의 높이와 잎의 윤곽을 반영한 `High.blend`를 조립합니다.
- 표면의 기울기와 색·재질 속성을 [2048² 텍스처 세 장](../art/environment/textures/)에 굽습니다. `T_Frontier_BaseColor`의 알파는 불투명도, `T_Frontier_Normal`은 OpenGL 접선 공간 노멀(Unreal에서 녹색 반전), `T_Frontier_ORME`의 RGBA는 차례로 가림·거칠기·금속성·발광입니다. 조립본에서 각 면의 모서리를 추려 게임 메시를 만들고, 하이폴리와의 교차를 광선으로 검사해 부품이 맞닿는 곳의 가림을 정점 색에 기록합니다.
- `Low.blend`와 같은 형태를 `environment/`(필드 58종, 선택 회랑 1종)와 `entities/`(채집물 6종과 공용 주머니·금화)에 FBX로 내보냅니다. [모델별 삼각형 수](../art/models/field/triangles.json)는 한 벌 합계 4,937,102개에서 65,025개로 줄었습니다. 반복 배치와 지형은 이 수치에서 제외합니다. `build.py`는 FBX를 내보내기 전에 같은 평면의 면을 투영해 0.8 cm²보다 크게 겹치는지 검사합니다.
- [재생성 명령](../MANUAL.md)은 저장소 루트에서 실행합니다. 필드는 `MmoBuildMap -AllowCommandletRendering`으로 다시 만들고 `check_environment.py`와 `MmoExportMap -Check -CheckReflections`로 메시, 배치, 조명과 반사 데이터를 검사합니다.

[절리 바위 7종](../art/models/field/outcrops.py)은 고해상도 조형의 틈과 모서리를 따라 정점을 나눕니다. 윗면의 방향과 사각형을 양쪽으로 분할한 결과를 검사하고, 얕게 꺾이는 부분에만 이웃 면의 법선을 섞습니다. 소형 5종은 725 → 391~392 → 160삼각형, 대형 2종은 1,224 → 660~661 → 269~270삼각형입니다. `M_FracturedRock`은 Poly Haven의 [Rock Face 03](https://polyhaven.com/a/rock_face_03) [CC0](https://polyhaven.com/license) 1K JPG 세 장을 월드 좌표에서 2.7 m 간격으로 투영합니다. 각 축의 표면 기울기를 월드 공간에서 합치고, 지면 가림 지도의 G·B를 읽어 광산의 산화색과 숲의 이끼, 해안과 늪의 젖은 밑동, 설원의 윗면을 구분합니다. 금속성은 0입니다.

우물, 쓰러진 나무, 층진 큰 바위에는 [Tripo HD v3.5의 압축을 푼 GLB](../art/models/field/tripo/source/)를 사용합니다. [작업 기록](../art/models/field/tripo/props.json)의 `sha256`은 받은 파일, `sourceSha256`은 보관 파일의 해시입니다. 나무는 게임용 사본에서만 복셀로 겉면을 다시 만들고 나무껍질을 원본으로부터 굽습니다. 마을 건물 5종은 [건물별 원화 네 장](../art/models/field/tripo/multiview/)을 Tripo HD v3.5 Detailed에 입력해 4K PBR과 함께 생성했습니다. 아래 수치는 배치 횟수를 곱하기 전 모델 한 벌 기준입니다.

| 모델 | 원본 삼각형 | 게임용 삼각형 | 게임용 텍스처 |
| --- | ---: | ---: | --- |
| [광장 우물](../art/field_props/SM_FieldWell/) | 210,200 | 4,932 | 2,048² |
| [쓰러진 나무](../art/field_props/SM_FieldLog/) | 213,938 | 760 | 1,024² |
| [층진 바위](../art/field_props/SM_FieldCrag/) | 218,772 | 1,250 | 1,024² |
| [작은 집 A](../art/field_props/SM_TownCottage/) | 4,991,780 | 10,468 | 2,048² |
| [작은 집 B](../art/field_props/SM_TownLodge/) | 4,973,896 | 10,468 | 2,048² |
| [저택 A](../art/field_props/SM_TownManor/) | 4,966,394 | 16,768 | 2,048² |
| [저택 B](../art/field_props/SM_TownHall/) | 4,867,768 | 16,768 | 2,048² |
| [종탑](../art/field_props/SM_TownBelfry/) | 4,938,178 | 11,954 | 2,048² |

마을은 작은 집 A와 B를 3채씩, 저택 A와 B를 2채씩 사용합니다. [건물 규격](../art/models/field/tripo/buildings.json)에 맞춰 처마와 계단을 점유 칸 안에 둡니다. 원본의 사본에서 UV 경계의 중복 정점을 병합해 삼각형을 줄입니다. 새 UV에 기본색과 접선 공간 노멀, 거칠기와 금속성을 투영하고 게임용 표면에서 AO를 구워 ORM에 담습니다. 현관과 기둥, 계단, 후면은 생성된 형태를 유지합니다. 작은 집 B 후면의 차양 달린 기둥은 원본에 포함된 부분입니다. 저택 B는 [돌출 박공의 깊이를 보여 주는 멀티뷰 원화](../art/models/field/tripo/multiview/hall/v4/turnaround.png)로 생성했습니다. 두 박공의 수직 앞면과 본채 방향으로 뻗는 지붕은 정면과 단면에서 확인합니다. 전체 폭의 27%만큼 중앙에서 왼쪽과 오른쪽으로 이동한 곳에서 같은 높이의 중앙 지붕과 깊이를 비교합니다. 원화에 없는 뒤창 아래 한쪽 계단도 생성된 형태를 유지했습니다. 게임용으로 감축한 뒤 세 축에 같은 배율을 적용하고 최종 치수를 검사합니다. 이전 P2용 보수와 장식 스크립트는 HD 건물에 적용하지 않습니다.

[계단 검사](../art/models/field/tripo/steps.py)는 첫 단부터 문턱까지 좌측, 중앙, 우측에서 각 81곳을 검사해 디딤면이 끊기거나 높이 차가 허용 범위를 벗어나면 내보내기를 중단합니다. 두 단이 높은 종탑은 같은 위치에서 원본과 게임용의 높이를 비교합니다. 19.2cm를 넘는 단차의 위치가 원본과 같아야 하며 각 표본의 오차는 2cm 미만, 각 줄의 평균 오차는 5mm 미만이어야 합니다. 이는 외형 검사이며 서버의 이동 가능 영역은 바뀌지 않습니다. 언리얼에서 현관은 로컬 -X 방향이고 건물에 가려진 캐릭터가 보이도록 머티리얼이 3번 커스텀 프리미티브 데이터를 읽습니다.

저장소 루트에서 아래 명령의 `well`을 `log`, `rock`, `cottage`, `lodge`, `manor`, `hall`, `belfry` 중 하나로 바꾸면 해당 모델만 다시 만듭니다. 로컬 GLB를 쓰므로 추가 생성은 없습니다. 검토용 렌더는 출력 경로를 임시 폴더로 바꾸고 끝에 `--review`를 붙입니다.

```sh
blender -b --factory-startup --disable-autoexec --python-exit-code 1 -P mmo/art/models/field/tripo/prepare.py -- well mmo/art/field_props
```

[Blender 스크립트](../art/models/field/tripo/prepare.py)가 필드 소품은 새 UV에 색과 접선 공간 노멀을 굽고, 소품과 건물 모두 AO, 거칠기, 금속성을 ORM의 R, G, B에 담습니다. 우물은 수면 32면을 포함합니다. 최종 크기에서 탄젠트를 검사하고 FBX에 내보냅니다. 언리얼은 노멀과 탄젠트를 함께 읽고 노멀 맵의 녹색 채널을 뒤집습니다. 건물은 고밀도 GLB를 별도 보관하고 게임용 메시와 텍스처만 `.blend`에 넣습니다. 소품은 원본과 게임용 메시를 함께 넣습니다.

땅의 높낮이(106)의 메시(`/Game/Environment/Terrain/SM_Terrain_*`)는 `MmoBuildMap`이 맵 데이터에서 코드로 만들고 `MI_Ground`를 입혀 새 그림이 없습니다.

## 땅 텍스처

2026-11-18(backlog 103). 땅 머티리얼이 섞는 타일 텍스처 다섯을 아이콘(100)과 같은 방법으로 생성했습니다. 프롬프트는 `mmo/art/ground/source/prompts.md`, 뽑은 원본(1254 px)은 `source/`, 최종본은 `mmo/art/ground/`입니다.

| 파일 | 무엇 | 크기 | 만든 이 | 도구 |
|---|---|---|---|---|
| `grass.png`, `forest.png`, `dirt.png`, `cobble.png`, `scorched.png` | 풀밭, 숲 바닥, 흙길, 돌길, 그을린 땅(보스 자리) | 1024×1024 | colorsocks | Codex image_gen(codex-cli 0.159.3, 기본 `image_gen`) |
| `*_surface.png` | 위 다섯 지면의 선형 RGBA 데이터(거칠기, 노멀 Y, 가림, 노멀 X) | 1024×1024 | colorsocks | `source/process.py`(Pillow) |
| `noise.png` | 큰 얼룩, 구름 그림자, 마스크 가장자리의 노이즈(R·G·B가 다른 씨앗) | 256×256 | colorsocks | `source/process.py`(Pillow) |

- `source/process.py`는 색상 타일의 가장자리를 이어 붙이고 밝기에서 두 크기의 기울기와 주변보다 파인 정도를 추정합니다. 이 값으로 지면별 거칠기와 가림, 노멀의 두 성분을 만듭니다. 기존 `cobble_n.png`와 `scorched_n.png`는 현재 머티리얼에서 읽지 않습니다.
- `Scripts/create_content.py`는 색과 표면을 같은 좌표에서 읽습니다. 회전한 풀·흙 노멀은 회전을 되돌리고, 지형의 접선 U가 월드 Y인 점을 반영해 마지막에 XY를 교환합니다. 지면 5종에 10장, 구역 마스크와 노이즈, 지면 AO까지 총 13장을 씁니다.
- 초지의 색을 정할 때 97 m 범위의 노이즈로 18.7 m 범위의 두 채널을 혼합합니다. 여기에 3.7 m와 약 0.73 m 범위의 결을 보탭니다. 기존에 읽은 노이즈를 재사용해 텍스처 샘플 수를 유지합니다.
- `MmoBuildMap`은 통행을 막는 물체의 LOD 0 삼각형에서 지면 가까이의 높이를 2 m까지 기록하고 여덟 방향의 가림을 계산합니다. 600 m 필드에 2048×2048 크기의 선형 텍스처 `T_GroundOcclusion`을 만들어 `MI_Ground`에 연결합니다. 흙길은 폭을 완만하게 바꾸고 길의 중심에서 양옆으로 83 cm 떨어진 두 바퀴 자국을 같은 텍스처에 굽습니다. 물체 배치나 형태가 바뀌면 지면 AO와 반사 환경을 다시 굽습니다.
- 같은 텍스처의 알파에 광장 중심 80 m 구간을 약 3.91 cm 간격으로 따로 담습니다. 지면 위 78 cm까지의 삼각형을 투영하고 12칸까지 거리를 따라 약해지는 그늘을 계산합니다. 알파 1은 가림이 없습니다. 중심에서 36~39 m 구간에서 필드의 가림으로 자연스럽게 돌아갑니다. Mac에서 전체 밉맵을 포함한 BC7 용량은 약 5.33 MiB입니다.
- 녹색 채널에 전투 지역 번호를 22 간격으로, 파란 채널에 경계까지의 거리를 중심값 0.5, 범위 ±12 m로 굽습니다. `M_Ground`는 이 값으로 석탄재·눈·모래 등 지역의 흙을 바깥쪽까지 이어 줍니다. `M_BattleGround`는 월드 좌표의 흙과 자갈 크기 노이즈로 지역별 바닥이 드러나는 가장자리를 깎습니다. 공용 지면과 전투 지면이 같은 흙색 표인 `ZoneSoil.ush`를 씁니다. 공용 지면의 자갈은 큰 흙 무늬를 따라 방향과 폭이 다른 결을 섞습니다.
- 보스 구역 중심은 구역 데이터에서 읽어 `ArenaCenter`로 보냅니다. 안팎의 석재 고리는 지면 재질에 새기고, 바깥 둘레의 낮은 파편은 충돌이 없는 인스턴스로 배치합니다. 이동 격자와 공격 범위에는 영향을 주지 않습니다.
- 광장과 길 안쪽에는 1.37 × 1.18 m 판석을 반 칸씩 엇갈려 깝니다. 줄눈과 모서리의 경사는 노멀, 가림, 거칠기에 반영합니다. 광장과 보스 구역의 황동 문양에 금속성을 줍니다. 우물 주변의 젖은 돌과 가판대 앞의 마모는 색과 거칠기를 함께 바꿉니다. 광장 둘레에 폭 42 cm의 방사형 경계석 두 줄을 두고 가장자리의 작은 돌은 12 m마다 반복합니다. 진입로와 수풀은 같은 마스크를 써서 길에 큰 수풀이 생기는 것을 줄입니다.
- [게임조선의 롬 플레이 화면](https://m.gamechosun.co.kr/news/view.php?no=202459)에서 석판의 크기 차이, 길과 주변의 명암, 전투 중 머리 위 정보의 배치를 참고했습니다. 지면의 얼룩은 기존 노이즈와 표면 맵을 섞어 만들고, 기사 갑옷의 반사광은 시선 각도와 ORM 맵의 금속성·거칠기·가림값을 사용합니다.
- 필드 구도는 [게임조선의 롬 체험기](https://m.gamechosun.co.kr/news/view.php?no=202459)와 [Malavida의 미궁 플레이 화면](https://imag.malavida.com/mvimgbig/download-fs/rom-remember-of-majesty-38728-8.jpg)에서 보이는 인물의 높이와 바닥 비율을 참고했습니다. 게임에 쓰는 텍스처는 위 표의 자체 제작 자료입니다.
- 약관과 소유는 위 "UI 그림"과 같습니다.

## 아이콘

2026-11-17(backlog 100). 아이템 47(장비 종 21, 소모품 11, 재료 15), 스킬 12, 효과 4, 메뉴 5의 68장을 UI 그림(99)과 같은 어두운 판타지 MMO풍으로 생성했습니다(사용자가 Codex image_gen으로 정함). 91의 Quaternius 아이콘(28장)과 글자 아이콘을 바꿨습니다. 프롬프트(`mmo/art/icons/source/prompts.md`)의 "시험" 묶음 5장(기사의 검, 체력 물약, 베기, 기절, 가방)을 먼저 뽑아 화풍을 정하고, 나머지 네 묶음(장비, 소모품과 재료, 스킬, 효과와 메뉴)은 그 5장을 화풍의 기준으로 붙여(`codex exec -i`) 함께 뽑았습니다. 실제로 쓴 명세는 `source/prompts-used-<묶음>.md`입니다. 원본(1254 px)은 `mmo/art/icons/source/`, 최종본은 `mmo/art/icons/<파일>`(256×256. `source/process.py`가 투명한 것은 여백을 잘라 가운데에 두고, 스킬은 정사각형으로 줄임)이고, 위젯 생성기가 `/Game/UI/Icons/`로 가져와(압축 없음, 밉맵 없음) 아이콘 표에 줄을 둡니다(MANUAL의 명령 표).

| 종류 | 파일 | 쓰는 곳 | 만든 사람 | 도구 |
|---|---|---|---|---|
| 장비 | `family_1`–`family_21`(종. 등급 1–4는 같은 그림이고 칸의 등급 색이 가름) | 가방·창고·상점·장비 칸 | colorsocks | Codex image_gen |
| 소모품 | `item_potion_*`(4), `item_scroll_recall`, `item_scroll_enchant`, `item_skillbook_knight`·`_mage`(2102–2106, 2202–2206), `item_pet_cat_bell`, `item_pet_owl_feather`, `item_gold` | 같음, 물약은 퀵슬롯 | colorsocks | Codex image_gen |
| 재료 | 몬스터 부산물 9(`item_jelly` 등, 3101–3109), 채집물 6(`item_pine_log` 등, 3201–3206) | 가방·창고 | colorsocks | Codex image_gen |
| 스킬 | `skill_101`–`skill_106`(기사), `skill_201`–`skill_206`(마법사) | 퀵슬롯, 스킬 창 | colorsocks | Codex image_gen |
| 효과 | `effect_1`–`effect_4`(기절, 감속, 방어력 올림, 공격력 올림) | HUD의 효과 아이콘 칸 | colorsocks | Codex image_gen |
| 메뉴 | `menu_bag`, `menu_character`, `menu_skills`, `menu_quest`, `menu_settings` | HUD 오른쪽 위의 메뉴 버튼(라벨 대신) | colorsocks | Codex image_gen |
| 행동(101) | `action_attack`, `action_auto`, `action_target`, `action_interact`, `action_force` | HUD 오른쪽 아래의 원형 버튼 | colorsocks | Codex image_gen |

- 약관은 위 "UI 그림"의 표(Codex image_gen, OpenAI Terms of Use)와 같습니다.
- 가방 칸은 [가죽 안감 생성기](../client-unreal/Source/PortfolioMmoEditor/Private/MmoItemRecess.cpp)로 가장자리와 네 귀를 128×128 한 장에 굽습니다. [위젯 생성기](../client-unreal/Source/PortfolioMmoEditor/Private/MmoCreateWidgetsCommandlet.cpp)는 장비 24종과 나머지 아이템 27장의 256픽셀 원본에서 128픽셀부터 1픽셀까지 8단계를 만듭니다. 1080p 장비 칸의 아이콘 폭 55픽셀과 비교해 여유를 둡니다. 이 51장만 놓고 무압축 RGBA8 화소 합계를 계산하면 종전 약 13.08 MiB에서 약 4.25 MiB가 됩니다. 기기별 메모리 정렬과 추가 사본은 계산에서 뺐습니다.
- 아이템은 투명 배경에 물건 하나(궁수 활 3종과 전용 스킬북은 녹색 바탕 포함), 스킬은 꽉 찬 정사각형(기사는 강철·진홍·금, 마법사는 비전의 파랑·보라·불꽃 주황), 효과와 메뉴는 앤틱 금속의 문장입니다.
- 앞의 Quaternius Ultimate RPG Items Pack(CC0) 아이콘은 100에서 지웠습니다.

- 함께 받았지만 아직 쓰지 않은 것(모두 OpenGameArt, CC0 1.0): Kenney Game Icons(`Kenney_gameIcons.zip`, 1.0 MB. 톱니바퀴·나가기 같은 UI 기호뿐이라 스킬 아이콘으로 맞지 않음), Medieval Weapons Pack(`Medieval Weapons Pack - Sept 2018.zip`, 3.6 MB. 무기 메시), Kenney Particle Pack(`kenney_particlePack.zip`, 9.3 MB. 이펙트).

## UI 그림

[지도 생성기](../client-unreal/Source/PortfolioMmoEditor/Private/MmoMapChart.cpp)는 필드와 같은 점유 사각형을 사용합니다. 미니맵의 전나무와 활엽수는 위에서 본 형태로, 지붕과 성문은 긴 변이 실제 배치와 맞게 그립니다. 동적으로 움직이는 캐릭터의 표식은 따로 그립니다.

로그인과 캐릭터 선택은 [원화·로고·버튼 프롬프트](../art/ui/source/front-prompts.md)로 생성한 그림 네 장을 씁니다. `MmoCreateWidgets -FrontOnly`가 `UI/Art/`에 텍스처와 회랑 머티리얼을 만들고 두 위젯을 갱신합니다. 회랑은 배경 그림이며 장비를 포함한 캐릭터는 게임에서 실시간으로 그립니다.

`MmoCreateWidgets -GalleryOnly`는 저장한 회랑 텍스처와 `DA_EntityVisuals`를 읽어 발밑 가림과 회랑 머티리얼만 다시 만듭니다. 세 직업이 두 발을 고정한 선택 동작의 첫 자세에서 LOD 0 메시를 변형하고, 밑창과 간접광·노을에 의한 그늘을 서로 다른 폭으로 굽습니다. 카메라 광선과 단상 바닥이 만나는 위치에서 192 cm 구간을 읽습니다. 512 × 512 선형 BC7 한 장의 R은 기사, G는 엘프 궁수, B는 마법사입니다. 발이 움직이는 동작으로 교체하면 고정 그림자도 다시 검토해야 합니다.

선택 전용 카메라가 화면 너비와 무기별 여백을 비교합니다. 가로가 좁으면 인물과 단상 문양이 함께 움직입니다. [직사각형 광원](https://dev.epicgames.com/documentation/en-us/unreal-engine/rect-lights?application_version=4.27)을 쓰는 SM5에서는 왼쪽의 넓은 주광과 노을, 오른쪽의 세로로 긴 차가운 반사광을 구분합니다. 낮은 기능 수준에서는 점광원을 유지합니다.

로딩 배경은 석조 다리와 마을을 바라보는 기사를 그린 전용 원화입니다. 원본은 `mmo/art/ui/loading_village.png`에 두고 `MmoCreateWidgets -LoadingOnly`로 가져옵니다. 화면 비율에 맞춰 가장자리를 자르고 문구와 금빛 장식은 게임에서 그립니다.

2026-11-17(backlog 99). 창 판, 버튼, 바의 바탕과 채움, 아이템 칸, 조이스틱의 바탕과 손잡이 7장을 판타지 MMO풍 한 화풍(어두운 가죽, 앤틱 금·청동 테두리)으로 생성했습니다(사용자가 Codex image_gen으로 정함). Codex(codex-cli 0.159.3)를 `codex exec`로 저장소 루트에서 돌려 `mmo/art/ui/source/prompts.md`의 규칙·공통 스타일·표대로 `imagegen` 스킬의 기본 `image_gen`(투명 배경)으로 한 장씩 뽑았고, 9-slice의 가운데가 평평하지 않거나 비율이 다른 것은 뽑은 그림을 편집해 한 가지씩 고쳤습니다(실제로 쓴 명세는 `source/prompts-used.md`). 원본(1024–2172 px)은 `mmo/art/ui/source/`, 최종본은 `mmo/art/ui/`(`source/process.py`가 저장소 밖 가상환경의 Pillow로 투명 여백을 잘라 줄이고 9-slice 가운데의 밝기 흩어짐을 잼. 0.5–0.8/255)입니다. 위젯 생성기가 `/Game/UI/Art/`로 가져와(UI 압축, 밉맵 없음) 브러시로 씁니다(MANUAL의 위젯 블루프린트).

| 파일 | 쓰는 곳 | 최종 크기 | 만든 사람 | 도구 |
|---|---|---|---|---|
| `login_knight.png`, `select_gallery.png` | 로그인 배경과 캐릭터 선택 회랑 | 각 1672×941 | Codex | Codex image_gen |
| `front_title.png`, `front_action.png` | 로그인 로고와 로그인·시작 버튼 | 각 2172×724 | Codex | Codex image_gen |
| `loading_village.png` | 로그인·캐릭터 선택·월드 전환 배경 | 1860×846 | Codex | Codex image_gen |
| `bar_fill.png` | 체력·마나·경험치·시전·보스 바의 채움(밝기만이라 색을 곱함) | 512×64 | colorsocks | Codex image_gen |
| `joystick_base.png`, `joystick_thumb.png` | 터치의 가상 조이스틱(엔진의 모바일 HUD 텍스처를 바꿈) | 512×512, 256×256 | colorsocks | Codex image_gen |

| 도구 | 약관 | 출력의 권리 |
|---|---|---|
| Codex image_gen(OpenAI) | [OpenAI Terms of Use](https://openai.com/policies/terms-of-use) | 약관상 출력은 사용자의 것입니다 |

- 2026-11-18(101): 사용자가 UI가 깔끔하지 않다고 해 리니지 라이크 UI로 바꾸면서, 창 판(`panel.png`), 버튼(`button.png`), 바의 바탕(`bar_frame.png`), 칸(`slot.png`)의 장식 그림은 지우고 둥근 상자 브러시의 1.5 px 금빛 선으로 바꿨습니다(장식이 많아 어지러웠음). 남은 그림은 위 표의 세 장입니다.
- 채팅·알림·말풍선의 반투명 바탕은 그림 없이 둡니다. 이름표의 체력·마나와 선택 표시는 이름표 층이 모아서 Slate 정점으로 그립니다. 개별 이름표에는 틱이 없고 진행 바가 감춰진 동안에는 높이도 차지하지 않습니다. 아이콘(메뉴, 스킬, 효과, 아이템)은 100입니다.

## 이펙트와 소리

연출 표(`/Game/Effects/DA_Cues`)의 줄이 가리키는 것입니다. 에디터 모듈의 `MmoCreateEffectAssets`가 표와 소리를 만들고, 그림과 소리 파일은 backlog 91이 바꿉니다(2026-11-14, backlog 27).

| 무엇 | 지금 | 출처 |
|---|---|---|
| 스킬마다의 연출(104) | 모양 겹의 가산 머티리얼 `M_Fx`와 인스턴스 `Fx/MI_Fx_<그림>`(판이나 구에 입힘), 색을 입힌 파티클 `M_ParticleTint`와 `NS_Steel`·`NS_Gold`·`NS_Shield`·`NS_Blood`·`NS_Embers`·`NS_Arcane`·`NS_Fire`·`NS_Heal`·`NS_Frost`·`NS_Spirit`·`NS_Dust`(템플릿 `RadialBurst`, `DirectionalBurst`의 복사본). 스킬마다의 모양과 색은 `MmoCreateEffectAssets`의 `AddSkillCues` | 그림은 Kenney Particle Pack(CC0, 91에 받은 `kenney_particlePack.zip`)의 `slash_02`, `slash_03`, `circle_02`, `circle_03`, `circle_05`, `light_01`, `magic_02`, `flame_01`, `smoke_01`, `star_06`, `twirl_02`를 256 px 회색으로 줄여 `mmo/art/effects/`에 더함(새로 받은 것은 없음) |
| 연출의 질(105) | `M_Fx`의 노이즈는 땅의 `noise.png`(아래 "땅 텍스처")를 `/Game/Effects/Textures/noise`로 다시 가져와 같이 씀. 휘두름의 궤적 `SM_FxArc`(반원의 띠, 삼각형 48개)는 `MmoCreateEffectAssets`가 코드로 만듦 | 새 그림 없음 |
| 스킬 섬광 | `SM_FxImpact`는 길이가 다른 광선 28개와 파편 18개를 합친 92삼각형 메시. `MmoCreateEffectAssets`가 고정 시드로 생성하며 기존 `light_01`과 `star_06`을 사용합니다. | 새 그림 없음 |
| 분노·화염 | `SM_Fury`는 기사 둘레에, `SM_Pyro`는 적의 중심에 불길 12줄과 불티 36개를 뿌립니다. 각각 408삼각형이고 `M_Forge` 재질을 공유합니다. | `MmoCreateEffectAssets -PlayerFlaresOnly` |
| 별빛 관통 | `SM_Starlens`는 46삼각형입니다. 로컬 X축의 0 cm, 100 cm에 있는 고리 중심을 `MmoArrowFlight::Line`에서 계산한 화살의 두 위치에 맞춥니다. | `MmoCreateEffectAssets -PlayerFlaresOnly` |
| 감속·기절 | `SM_Binding`은 덩굴 세 줄과 잎 18장으로 216삼각형입니다. `SM_Daze`는 별 세 개와 꼬리를 포함해 12삼각형입니다. 직선 발사체 종료 신호만으로는 상태를 표시하지 않습니다. | `MmoCreateEffectAssets -ConditionsOnly` |
| 수호·치유·매의 눈 | `SM_Aegis`는 여섯 방패로 12삼각형입니다. `SM_Bash`는 이 중 한 개를 손 앞에 펼칩니다. `SM_Wellspring`은 나선 세 줄과 빛 31개로 254삼각형, `SM_Hawk`는 양옆의 깃 14장으로 28삼각형입니다. 바닥과 공중의 두 겹이 같은 진행도를 씁니다. | `MmoCreateEffectAssets -PlayerBoonsOnly` |
| 세 직업 광역기 | `SM_SunSweep`은 불티 34개로 68삼각형입니다. `SM_Hoarfrost`는 결정 36개와 균열 12개로 384삼각형입니다. `SM_WindRain`은 화살 23개와 깃 뒤의 빛, 착지점을 묶어 598삼각형입니다. 비취색 바깥 잔상과 금빛 중심선을 나누고 범위 테두리에는 물가에서도 보이는 그늘을 더했습니다. 한 번에 메시 하나씩 그리며 각 메시와 바닥은 같은 재질을 공유합니다. 정점 이동과 잔상은 같은 진행도와 낙하 시간을 씁니다. | `MmoCreateEffectAssets -PlayerAreasOnly` |
| 운석 | `SM_MeteorRock`은 기울인 절단면 37개로 빚습니다. `SM_MeteorPlume`은 화염 11가닥과 불티 22개로 구성했습니다. 낙하는 시전 중에 보이고 섬광은 타격 시점에 나옵니다. `SM_MeteorShards`는 468삼각형으로 파편 78개를 그리며, `M_MeteorWash`는 `noise.png`를 두 축척으로 읽어 가장자리와 잔불을 흩습니다. | `MmoCreateEffectAssets -MeteorOnly` |
| 긴 주문 | 운석, 치유, 화염, 정령 소환은 `SM_SpellFocus`를 지팡이 보석에 달고 주문별 색과 크기를 적용합니다. 바닥 마법진과 보석의 빛은 완료나 취소 때 함께 사라집니다. | `MmoCreateEffectAssets -CastingOnly` |
| 발사 준비 | `SM_SpellFocus`에는 빛이 모이는 열두 갈래와 교차면 세 장이 있습니다. `M_SpellFocus`가 같은 계열의 마법탄 색을 받고 보석의 앞면에서 짧게 반짝입니다. | 새 그림 없음 |
| 금빛 화살 | 고블린 궁수의 `MoonleafArrow`와 깃 뒤에 놓인 `MoonleafTrail`은 두 궁수가 공유합니다. `M_ArrowWake`가 비행 거리로 금빛 중심과 가장자리의 빛을 움직입니다. | 기존 장비 그림 |
| 원거리 마법탄 | `SM_ArcFlight`의 면 102개에 `M_ArcFlight`를 씁니다. 세 방향의 중심광과 유선형 잔상 세 줄을 한 번에 그립니다. 발사 거리에 맞춰 회전하고 꼬리가 길어집니다. `SpellFocus`는 마법사의 가로 UV 8칸 중 뒤 2칸, 두 원거리 몬스터의 세로 UV 6칸 중 세 번째에서 얻은 경계 중심입니다. 각 메시에서 장비를 움직이는 본을 따릅니다. | 새 그림 없음 |
| 타격용 원본(`NS_Hit`), 스킬과 부활(`NS_Skill`) | Niagara 플러그인의 템플릿 시스템(`RadialBurst`, `DirectionalBurst`)을 `MmoCreateEffectAssets`가 복사해 스프라이트 렌더러의 머티리얼을 `M_Particle_<그림>`(가산, 흰 그림 × 파티클 색)으로 바꾼 것(2026-11-17, 91) | 그림은 Kenney Particle Pack(CC0, [OpenGameArt: Particle Pack (80+ sprites)](https://opengameart.org/content/particle-pack-80-sprites), `kenney_particlePack.zip` 9.3 MB)의 `spark_01`, `star_01`, `magic_01`을 128 px로 줄여 `mmo/art/effects/`에 둠. 움직임은 엔진 템플릿 그대로(쿠킹에 들어감) |
| 효과음 `S_Hit`, `S_Skill`, `S_Revive`, `S_Footstep`, `S_UiClick`, `S_UiWindow`, `S_UiLevelUp`, `S_UiPickUp`, `S_UiEnchantSuccess`, `S_UiEnchantFailure`, `S_UiBossAppeared` | `mmo/art/sounds/<이름>.ogg`(2026-11-17, 91): 타격 `blade_01`, 스킬 `spell_01`, 부활 `spell_02`, 보스 등장 `creature_roar_01`(rubberduck의 80 CC0 RPG SFX), 발소리 `footstep00`, 줍기 `handleCoins`(Kenney RPG Audio), 클릭 `click_001`, 창 `open_001`, 강화 실패 `error_001`(Kenney Interface Sounds), 레벨 업 `jingles_NES00`, 강화 성공 `jingles_STEEL00`(Kenney 85 Short music jingles) | [80 CC0 RPG SFX](https://opengameart.org/content/80-cc0-rpg-sfx), [50 RPG sound effects](https://opengameart.org/content/50-rpg-sound-effects), [Interface Sounds](https://opengameart.org/content/interface-sounds), [85 Short music jingles](https://opengameart.org/content/85-short-music-jingles). 모두 CC0 1.0(페이지). 원본이 없는 이름은 커맨드렛이 합성한다 |
| 배경음 `M_Town`, `M_Hunting`, `M_Gathering`, `M_Boss` | `mmo/art/sounds/<이름>.flac`(2026-11-17, 91): cynicmusic의 Town Theme RPG, Happy Lullaby(song17), Another August, Battle Theme A를 `afconvert`로 모노 22.05 kHz 16비트 FLAC으로 바꿈(합 11.5 MB) | [Town Theme RPG](https://opengameart.org/content/town-theme-rpg), [Happy Lullaby](https://opengameart.org/content/happy-lullaby-song17), [Another August](https://opengameart.org/content/another-august), [Battle Theme A](https://opengameart.org/content/battle-theme-a). 모두 CC0 1.0(페이지) |

## 엘프 궁수

[4방향 원화](../art/models/archer_tripo/Turnaround.png)와 [생성 지시문](../art/models/archer_tripo/prompt.txt)을 보관합니다. [활과 화살통](../art/models/archer_tripo/ArcherGear.blend)은 별도로 만든 게임용 소품입니다. 초안은 564삼각형이며 [최종 게임 원본](../art/models/archer_tripo/README.md)에는 발사 대기 화살까지 포함한 1,458삼각형의 장비가 들어 있습니다. 아이콘 10개의 원화와 지시문은 `art/icons/source/archer_sheet.png`, `archer_prompt.txt`입니다.

## 전투 맵

- [지면 세부 질감](../art/ground/detail/)은 Poly Haven의 [Rocky Terrain 02](https://polyhaven.com/a/rocky_terrain_02), [Forest Floor](https://polyhaven.com/a/forest_floor), [Gravelly Sand](https://polyhaven.com/a/gravelly_sand)입니다. [CC0](https://polyhaven.com/license)로 제공하는 1K JPG의 색, OpenGL 노멀, 가림·거칠기·금속 마스크를 그대로 보관합니다. 첫 지역에는 풀밭과 돌, 2·5·6번에는 낙엽, 나머지에는 자갈을 사용합니다.
- `Scripts/import_props.py`에서 지역별 색과 빛을 유지하며 세부 명암·거칠기·노멀을 섞습니다. 물결, 금속 상감과 발광 문양 위에서는 세기를 줄입니다. 화면 한 픽셀이 덮는 지면이 넓어지면 잔결을 줄여 원거리 반짝임을 억제합니다.
- 작은 장식은 지역당 105,000삼각형 이하입니다. 풀잎은 휘는 지점에서 나누고 줄기 밑은 고정합니다. 바람의 세기에 따라 꽃잎과 줄기 끝을 함께 움직입니다. 자갈은 밑동과 절단면의 밝기, 모서리 각도를 다르게 만들고 지면과 같은 자갈 결을 씁니다.
- 전투 표식은 조명 영향을 받지 않는 반투명 평면을 씁니다. 캐릭터는 `M_CharacterPBR`에서 거칠기와 표면 가림에 따라 천과 털의 가장자리 빛을 조절합니다. 일반·치명타 피해 숫자는 짧게 커진 뒤 떠오르고 흰 바닥에서도 보이도록 어두운 외곽선을 씁니다.

- [지역별 몬스터와 구조물](../art/models/field/reserve/README.md)에는 Tripo 원본 30종과 Blender에서 경량화하고 리깅하는 절차가 있습니다. 각 전투 지역에 몬스터 두 종과 구조물 한 종류를 배치했습니다. 몬스터마다 독립된 골격과 대기·이동·공격·피격·사망 동작을 사용합니다.
- `art/models/field/battle/source`에 Tripo HD v3.5로 생성한 26종의 원본 GLB를 보관합니다. `models.json`에는 소재별 프롬프트, 작업과 모델 ID, 배치 상한(폭·깊이·높이 m)과 회전각을 기록했습니다. 채석장 철로는 Tripo 원본의 두 레일 사이가 광차의 바퀴 안쪽보다 좁아 게임용 단면과 침목을 [railway.py](../art/models/field/battle/railway.py)에서 재구성합니다. `textures.py`에 `source/Rails.glb`를 넘기면 철과 나무를 위한 1K 기본색·노멀·ORM을 만들고 `prepare.py`에 `Rails`를 넘기면 블렌더가 재질 구간에 맞춘 FBX를 내보냅니다. 원본 GLB는 유지합니다. 철로의 본선 12개 구간은 각각 길이 4m, 폭 1.97m 이내, 높이 19cm이며 레일 중심 간격은 1.42m입니다. 차륜 아래 1cm에서 잰 바깥쪽과 안쪽의 중간에 맞췄습니다. 각 구간의 삼각형은 1,844/1,144/480/110개입니다.
- [고목림 식생](../art/models/field/battle/grove.py)은 지도에 있는 고목과 다른 물체의 위치에서 군락 143곳을 고릅니다. 길과 공터를 피해 고사리와 넓은 잎, 꽃대와 풀 475포기를 놓고 같은 위치의 지면에 이끼와 그늘을 굽습니다. 별도의 낙엽 2,219장은 지면 텍스처에만 있습니다. 지면과 장식은 아래 채석장과 같은 방식으로 구역 번호 2를 지정해 함께 갱신합니다. `SM_Detail02`는 입자를 합쳐 100,928삼각형입니다. 블렌더에서 계산한 잎 법선을 그대로 들여오며 길이와 폭은 UV에 보관합니다. `M_FieldDetails`가 그 값으로 바람과 잎맥을 만듭니다.
- [철로와 자갈](../art/models/field/battle/railway.py)은 `Map.tsv`에서 선로, 광차, 채석장 입구를 읽습니다. `surfaces.py <출력> --zone 3`으로 지면을 굽고 블렌더의 `details.py`에 `-- <메시 출력> --zone 3`을 넘겨 장식을 만듭니다. `import_props.py`는 `MMO_BATTLE_DETAIL=3`을 지정하고 `MMO_TRIPO_PROPS_ONLY=soil`과 `MMO_BATTLE_GROUND=<출력>`으로 지면을 갱신한 뒤 `MMO_TRIPO_PROPS_ONLY=details`와 `MMO_BATTLE_DETAILS=<메시 출력>`으로 장식을 불러옵니다. `MmoBuildMap -ChartOnly`로 지도 색을 갱신합니다. `--zone`으로 4·6·9의 흐름 텍스처를 누락하지 않도록 물과 용광로는 기존 전용 옵션을 씁니다.
- `SM_Detail03`은 정점 색으로 목재와 광석을 구분하고, 가열한 철(태그 4)과 다른 일반 철(태그 5)에는 자발광을 더하지 않습니다. 곡선의 단면과 쐐기는 태그 주변의 좁은 UV 구간에 주축을 기준으로 펼칩니다. 장식 전체 85,684삼각형에는 선로와 같은 간격으로 놓은 자갈, 기둥을 비켜가는 곡선부, 광차 10대의 받침도 포함합니다.
- 원본을 임시 디렉터리에 복사하고 `decode.mjs`도 복사합니다. 그곳에서 `@gltf-transform/core`와 `@gltf-transform/extensions` 4.5.1, `meshoptimizer` 1.3.0을 설치하고 `node decode.mjs Windmill`처럼 확장자 없는 이름들을 넘겨 압축을 풉니다. 프로젝트의 `textures.py`에 원본 GLB 경로들을 넘기면 Pillow로 기본색, 노멀, ORM을 분리합니다.
- Blender 5.3에서 `--disable-autoexec -b --factory-startup --python-exit-code 1 --python <prepare.py 경로> -- <임시 디렉터리> Windmill`처럼 실행합니다. 게임용 FBX는 `art/field_props/SM_Battle*`에, 정면과 측면 검토용 렌더는 임시 디렉터리에 저장합니다. 언리얼 임포트 시 화면 점유율에 따라 원본과 62%, 26%, 6% 목표의 네 단계로 나눕니다. 화면 크기 경계는 0.32, 0.125, 0.045입니다.
- [표면 보정](../art/models/field/relief.py)은 마을과 전투 지역의 Tripo 소품에서 UV 경계 양쪽이 함께 움직이게 하고 기초와 문턱을 고정합니다. 지역 구조물 10종은 원본을 압축 해제한 `standard`에서 만듭니다. 벚나무는 Tripo의 가지와 꽃을 그대로 경량화합니다. `lod0Triangles`가 있는 배경은 UV를 보존하며 면 수를 줄입니다. 게임용 텍스처는 4K 원본을 2K로 줄여 분리합니다.
- [장비 11종](../art/models/field/reserve/README.md#무기와-잔상)은 몬스터 리깅 단계에서 함께 만듭니다. 무기와 본체의 색·노멀·ORM은 서로 다른 재질 슬롯에서 읽습니다.
- [물가용 밑면을 추출](../MANUAL.md#전투-맵)하고 Python 3, NumPy, Pillow로 `python3 mmo/art/models/field/battle/surfaces.py <지표면 출력 디렉터리>`를 실행합니다. 기존 지면의 결에 지역별 높이·문양·재질 마스크를 합쳐 한 변 60 m당 2,048픽셀로 굽습니다. 열 지역 모두 ORM은 선형 BC7로 압축합니다. 물가 거리와 표면 정보가 섞이지 않도록 지면과 발자국 물결에서 선형 색상 샘플러로 읽습니다. 일반 지역에서 ORM의 알파는 발광량입니다. 여울과 늪지에서는 B에 해안선까지의 거리, A에 구조물까지의 거리를 넣고 금속성은 0으로 고정합니다. 바깥쪽 물가도 같은 채널에 기록합니다. 모서리에 만이 생기도록 안으로 파고들게 하고 가장 바깥 3 m는 마른 상태로 유지합니다. 물이 빠진 모래와 진흙은 좀 더 어둡고 매끄럽게 굽습니다. `MmoBuildMap -Waterline`은 각 메시의 첫 LOD에서 월드 높이 13 cm 아래에 걸친 면을 잘라 `04/water.bin`, `06/water.bin`에 미터 단위 2차원 삼각형을 씁니다. 전투 지면의 중심이 원점이고 오른쪽·아래쪽이 양수입니다. `surfaces.py`가 1,024칸에서 28칸 거리까지 계산하여 지면의 2,048픽셀 마스크에 합칩니다. 시각에 따라 해안 포말, 굴절광, 수면 노멀, 쇳물, 별빛과 나뭇잎 사이 빛이 움직입니다. 얕은 물과 용암은 통행할 수 있는 지표면입니다.
- `M_BattleGround`는 세부 색상 지도를 다른 방향과 크기로 한 번 더 읽어 얼룩의 위치와 거칠기를 함께 바꿉니다. 젖은 바닥과 금속 문양에는 별도 반사 범위를 씁니다. `M_TownBuilding`, `M_FieldProp`, `M_BattleProp`은 각 모델 밑면을 기준으로 때가 낀 부분의 색과 거칠기를 바꿉니다. 입자 크기 차이는 같은 자갈 표면의 녹색 채널에서 얻습니다.
- `blender --disable-autoexec -b --factory-startup --python-exit-code 1 --python mmo/art/models/field/battle/details.py -- <장식 출력 디렉터리> --ground <지표면 출력 디렉터리>`로 꽃·잎·불티·자갈·얼음 등을 구역별 메시 하나로 묶습니다. 불투명한 풀과 돌, 접힌 꽃잎은 `M_FieldDetails`를 씁니다. 첫 UV에 바람에 움직이는 정도나 입자 종류와 시간차를 담습니다. 반딧불이·불티·화로 불꽃이 있는 지역만 같은 메시의 두 번째 슬롯에 `M_FieldFire`를 씁니다. 이 슬롯은 UV 첫 성분의 정수부로 종류, 소수부로 폭을 표현하며 정점 색 알파에 높이를 넣습니다. 불꽃은 화로 한 곳마다 휜 곡면 12장을 더하고 밑동은 숯 안에 고정합니다.
- `surfaces.py`가 함께 만드는 `T_SurfaceWaves`는 여울과 늪에서 공유합니다. 높이를 주기 함수로 합성하고 R·G에 기울기, B에 굴절광 밀도, A에 포말을 담습니다. 선형 BC7의 512×512 텍스처로 Mac에서 밉 10단계를 합쳐 341 KiB입니다. 한 픽셀이 덮는 거리에 맞춰 밉을 고릅니다. 지형에는 각기 다른 방향의 물결을 섞고 해변에 부서지는 파도와 늪에 간헐적으로 생기는 기포를 구분합니다.
- [용광로의 바퀴](../client-unreal/Scripts/SmelterDrive.ush)는 플라이휠과 보조 기어를 서로 다른 축으로 돌립니다. 마모와 산화 자국에는 회전 전 좌표를 쓰고, 노멀과 하단 반사에는 회전한 위치와 방향을 씁니다. 고정 받침대에는 회전부 무늬가 생기지 않습니다.
- [왕릉의 왕상](../client-unreal/Scripts/Pharaoh.ush)은 이마 띠에 맞춰 청금석과 황금을 분리합니다. 두건의 결은 물체 좌표에 고정되고 작은 금속 입자는 원거리에서 사라집니다. 실루엣을 바꾸지 않고 원본의 노멀 위에 이음매와 상감 깊이를 더합니다.
- [왕릉의 원기둥](../client-unreal/Scripts/SunPillar.ush)은 원본의 기본색·노멀·ORM 위에 금속 테와 안료를 얹습니다. 머리의 갈라진 곳은 원래 노멀과 음영을 살리고 각 기둥의 배치 좌표로 꽃잎 수와 풍화를 바꿉니다. 독립 기둥의 가림 분류 13번은 그대로 사용합니다.
- [성문의 연결벽](../art/models/field/battle/rampart.py)은 동쪽으로 옮겨 갈수록 남쪽으로 기울어져 방벽 안에서 끝납니다. 사각형 두 개가 만나는 지점에서 정점의 범위를 검사합니다. 성문 53,908삼각형 중 3,450개가 연결벽·눈·고드름입니다. [석벽 재질](../client-unreal/Scripts/RimeWall.ush)은 UV0 첫 값으로 기존 원본과 돌(2), 눈(4), 고드름(6)을 나누고 월드 좌표로 화강암 결을 입힙니다. `M_RimeWall`의 `Gatehouse`는 성문에서만 1입니다. 모델의 FBX와 재질을 함께 갱신합니다.
- [설원 전나무](../art/models/field/battle/fir.py)는 가로 세 칸에 원본 UV를 넣고 오른쪽 열에 [눈이 쌓인 정도가 다른 네 갈래 침엽](../art/models/field/battle/fir_atlas.py)을 굽습니다. 잎과 눈이 있는 면에서 잔가지의 시작점을 골라 위로 갈수록 짧게 만듭니다. 배포용 FBX는 잔가지 1,184개를 포함해 50,990삼각형입니다. `check_environment.py`는 51,000삼각형 상한과 양면 식생, 투명도, 바람, 줄기의 UV 밀도를 검사합니다.
- [늪지 버드나무](../art/models/field/battle/willow.py)는 기존 텍스처를 가로로 75%까지 줄이고 남는 두 열에 [네 가지 잎자루](../art/models/field/battle/willow_atlas.py)를 넣습니다. 기본색의 알파가 실루엣이며 법선·거칠기는 잎맥을 따릅니다. 꼭대기와 줄기의 위치, 등불 두 개를 유지합니다. 배포용 FBX는 53,992삼각형이며 1,038개의 잎자루를 포함합니다. 반사 지도는 잎의 빈 곳을 지나 뒤쪽 면까지 탐색합니다.
- [늪지의 수면 반사](../art/models/field/battle/marsh_mirror.py)는 지면 전체를 가져오기 전에 [제작 명령](../MANUAL.md#전투-맵)으로 굽습니다. 게임용 FBX와 기본색, `Map.tsv`의 위치·회전을 따라 기본 시점(내려다보는 각도 41.5도, 방위 45도)에서 수면 위로 광선을 쏩니다. 높이 1m, 2.3m, 4.48m를 경계로 네 장을 나눠 1,024×1,024 선형 BC7 한 장(전체 밉 약 1.33 MiB)에 저장합니다. `MarshMirror.ush`에서 물결 기울기와 픽셀마다 다른 시선에 맞춰 네 높이의 반사를 움직입니다. 동적 물체는 반사하지 않습니다. `Mmo.Art.MarshReflection`은 각 높이에 빈 곳과 불투명한 부분, 부드러운 경계가 있는지 검사합니다.
- `marsh.py`는 6번 늪의 물가와 구조물 밑면을 기준으로 수련과 갈대를 배치합니다. `surfaces.py`가 만든 `06/marsh.json`에 수련 잎의 중심·반지름·개화 여부와 갈대 뿌리의 위치·높이를 기록합니다. 이 좌표로 기본색과 가림을 굽고 블렌더가 같은 배치를 읽습니다. 장식 UV의 U 1.51~1.81은 수련 잎맥용 원판 좌표이고 1.87은 꽃잎과 수술입니다. 꽃과 잎은 함께 물 위에서 약 4.5 mm씩 움직입니다.
- `UMmoWaterSteps`는 새로 디딘 발의 위치에 물살을 남깁니다. 발목 본이 없을 때는 몸통이 움직인 거리로 간격을 정합니다. 보행 물결 최대 48개와 발목에 걸린 물막 최대 48개를 같은 평면 메시로 그리고, 지면과 같은 마스크로 모래와 돌길에서 잘라냅니다. 물막은 현재 포즈에서 발을 들면 사라집니다. 깊이 차이로 발목 경계를 잡고 물속에 잠긴 부분에만 물색을 입힙니다. 이 효과는 지형의 높이와 서버의 이동 판정에 영향을 주지 않습니다. `Zones.xlsx`와 `Map.tsv`에 의존하므로 배치가 바뀌면 지표면과 장식을 함께 갱신합니다.
- 검은쇠 용광로의 [수로](../art/models/field/battle/foundry.py)는 네 줄입니다. 지표와 블렌더 장식이 중심선과 끝점을 공유합니다. `09/ORM`의 알파는 수로 안의 쇳물과 바깥으로 번지는 반사광의 범위를 정합니다. `T_FurnaceFlow`는 주기적으로 이어지는 512² 선형 BC7입니다. R은 식은 껍질 사이 틈, G는 내부 온도 무늬, B·A는 표면 기울기입니다. [쇳물 셰이더](../client-unreal/Scripts/FurnaceFlow.ush)가 두 겹을 서로 다른 속도로 움직입니다. 격자·황동 리벳은 `SM_Detail09` 안에서 UV의 첫 성분 4로 구분해 석판보다 반사가 강합니다.
- 가마 8기의 [쇳물과 화구](../client-unreal/Scripts/Crucible.ush)는 `M_Crucible`에서 처리합니다. 로컬 좌표의 높이, 입구의 반경, 기존 텍스처의 발광색으로 영역을 나눕니다. 쇳물은 수로의 무늬를 서로 다르게 회전시켜 겹치고, 옆 가마와 동시에 밝아지지 않도록 배치 좌표로 시차를 둡니다. 불티를 포함한 9번 전체 장식은 64,132삼각형입니다.
- 새로 생성한 전투 배경 16종은 건초 수레·헛간, 사슴뿔 제단, 폐광 입구, 난파선·산호·등대, 벚나무·장미창, 오두막·버드나무, 설원 성문·전나무, 왕의 석상·태양신 문, 용광로입니다. 일부만 다시 임포트하면 이미 있는 공용 재질 그래프를 유지합니다. 하나의 면 섹션을 쓰는 메시의 옛 재질 슬롯은 제거합니다. 일부만 다시 임포트할 때는 `MMO_TRIPO_PROPS_ONLY=battle`에 더해 `MMO_BATTLE_MODELS`에 `models.json` 키를 공백으로 구분해 설정합니다.
- [전투 맵](../MANUAL.md#전투-맵)의 명령으로 임포트하고 레벨을 저장합니다.
