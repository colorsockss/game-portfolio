# 다크 판타지 전투 배우 A1

스톰블레이드와 이끼 슬라임은 승인된 대기 그림에서 시작했습니다. 독 슬라임의 보라색 점액과 연두색 독, 정령 늑대의 푸른 몸과 민트색 불꽃 꼬리는 기존 전투 그림을 참고했습니다. 두 배우의 콘셉트를 먼저 그린 다음 32×32 작업 격자를 입력해 목표 크기로 다시 그렸습니다.

Codex 내장 `image_gen`으로 몸동작을 그렸습니다. 사용한 프롬프트와 채택 기록은 [prompts.json](prompts.json)에 있습니다. Sprite Fusion Pixel Snapper(MIT)의 자연 격자로 스냅하고, 자동 탐지가 빗나간 포즈는 원본의 격자 간격을 재서 지정했습니다. 스냅한 포즈의 색, 접지, 테두리와 눈을 픽셀 단위로 다듬었습니다.

| 배우 | 대기 그림 너비×높이 | 정사각 프레임 | 접지선 경계 | 원본 방향 |
| --- | ---: | ---: | ---: | --- |
| `hero` | 31×30 | 40×40 | 31 | 오른쪽 |
| `green_slime` | 17×12 | 33×33 | 31 | 왼쪽 |
| `poison_slime` | 18×13 | 42×42 | 27 | 오른쪽 |
| `spirit_wolf` | 29×19 | 74×74 | 49 | 오른쪽 |

각 `*-poses.png`는 네 칸씩 가로로 놓은 네이티브 포즈 원본입니다. `assemble.py`의 `POSE_NAMES` 순서로 배치합니다. 스트립을 조립할 때 원본 픽셀을 정수 좌표로 옮기고 알파는 0 또는 255를 씁니다. 공격과 영웅 시전은 0부터 세어 2번 프레임에 타격 자세를 넣습니다.

저장소 루트에서 Pillow가 설치된 Python으로 실행합니다.

```sh
python3 idle/art/source/dark-fantasy/A1/assemble.py
python3 idle/art/source/dark-fantasy/A1/assemble.py --check --preview-dir /tmp/idle-actors-a1
```

Unity의 `Tools/Battle/Build Prefabs`에서 영웅의 새 40픽셀 칸을 다시 자릅니다. 전투 아트 빌드 뒤 `Tools/UI/Build Login Screen Prefab`으로 로그인 화면의 영웅 참조를 갱신합니다.
