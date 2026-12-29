# MMORPG (mmo)

**[포트폴리오 영상 보기 (3분 16초)](https://youtu.be/yu_IEK0LK3k)**

개발 중입니다. 서버와 Unreal 클라이언트(Mac·Android)로 플레이할 수 있고, Unity 클라이언트는 아직 없습니다. 로그인해 캐릭터(기사·마법사·엘프 궁수, 계정마다 4개)를 만들고 마을과 사냥터를 다니며 사냥, 필드 보스, 파티, PK, 장비 강화, 채집, 제작, 퀘스트를 합니다. 직업마다 스킬이 6개입니다. 구조와 규칙은 [MANUAL.md](MANUAL.md)에 있습니다. 월드 안의 [전투 맵 10곳](MANUAL.md#전투-맵)에는 지역마다 전용 몬스터 두 종과 구조물 한 종류를 배치했습니다. 이 중 몬스터 11종은 각자 다른 무기를 들고 공격하며 무기 궤적에 잔상이 남습니다.

틱마다 이동과 전투를 계산해 주변 플레이어에게 보내는 상태 서버 하나에 Unity와 Unreal 클라이언트가 함께 붙는 MMORPG를 만듭니다. 두 클라이언트는 같은 Protobuf 정의에서 생성한 코드(Unity는 C#, Unreal은 C++)로 같은 조건에서 서버에 붙습니다. Unreal 클라이언트를 먼저 다 만들고, Unity 클라이언트는 그것을 C#과 UI Toolkit으로 옮겨(포팅) 만듭니다.

## 계획

리니지 라이크에 생활 콘텐츠(채집, 제작)를 더한 MMORPG입니다. 어떤 게임이고 각 시스템을 어떻게 만드는지는 [docs/design.md](docs/design.md)에, 할 일과 마일스톤은 [docs/backlog.md](docs/backlog.md)에 있습니다.

| 부분 | 기술 |
| --- | --- |
| 서버 | C#(.NET 10). 틱 루프, 시야(AOI), 이동 검증, SQLite 저장 |
| Unity 클라이언트 | C#만(PuerTS 없음), UI Toolkit + [App UI](https://docs.unity3d.com/Packages/com.unity.dt.app-ui@latest) |
| Unreal 클라이언트 | C++, UMG |
| 통신 | TCP 위의 Protobuf(길이 구분 형식). `packets.proto` 하나에서 protoc로 C#(서버·Unity)과 C++(Unreal) 생성 |
| 데이터 | 저장소 루트의 [데이터 툴](../tools/data-tool/README.md)과 [공식 툴](../tools/formula-tool/README.md)에 C#·C++ 출력을 더해 사용 |
