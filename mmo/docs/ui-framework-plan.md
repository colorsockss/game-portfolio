# Unreal UI를 프레임워크로: 작업 계획

Unreal 클라이언트(`mmo/client-unreal`)의 UI 코드를 "게임을 모르는 프레임워크"와 "이 게임의 화면"으로 가르는 작업의 계획입니다. 백로그 [113](backlog.md)의 작업 문서이고, 이 문서만 읽고 새 세션이 시작할 수 있게 썼습니다.

- 기준 커밋: `e40865bb` (2026-12-17). 아래의 줄 수와 줄 번호는 이 커밋의 값입니다.
- 앞선 일: 108(뷰모델), 109(화면 닫기 목록을 표로), 110(MVVM 플러그인을 빼고 CommonUI), 112(월드 에셋 미리 읽기). 구조의 설명은 [MANUAL.md](../MANUAL.md)의 "화면 관리자", "뷰모델(MVVM)", "CommonUI".
- 작업이 끝나면 구조는 MANUAL에 적고 이 문서는 지웁니다(아래 "끝낸 뒤").

## 1. 목적과 끝의 기준

지금 UI는 층이 잘 나뉜 게임 코드이지만 프레임워크는 아닙니다(2026-12-17 판단). 아래 다섯이 모두 참이면 끝입니다.

1. **경계를 빌드가 지킨다**: 프레임워크 코드는 게임의 타입(`UMmoSession`, `EScreen`의 항목, 패킷, 뷰모델의 자식 클래스)을 모르고, 알게 되면 컴파일이 실패한다(게임 모듈에 기대지 않는 별도 모듈).
2. **화면 등록이 한 곳이다**: 화면 하나를 더할 때 고치는 곳이 표 한 줄, 위젯 클래스, 뷰모델 클래스, 생성기의 배치 함수뿐이다(지금은 여덟 곳. 3절).
3. **규칙이 엔진 없이 테스트된다**: 층, 뒤로 가기, 입력 모드, 한꺼번에 닫기가 게임의 화면 목록 없이(시험용 화면으로) 테스트된다.
4. **쓰는 법이 문서에 있다**: MANUAL에 "화면 더하기" 순서가 있고, 그 순서대로 하면 된다.
5. **동작이 그대로다**: 화면 19개와 입력, 뒤로 가기가 전과 같다(8절의 확인을 통과).

## 2. 지금의 구조

| 부분 | 파일 | 크기 | 게임을 아는가 |
| --- | --- | --- | --- |
| 화면 규칙 표(엔진 없음) | `Public/Screen/ScreenStack.h`, `Private/Screen/ScreenStack.cpp` | 252줄 | 안다: `EScreen`이 이 게임의 화면 19개이고, `Back`과 `ClosedBy`가 `Hud`·`Login`을 이름으로 본다 |
| 팝업 대기열, 터치 소유권·제스처(엔진 없음) | `Public/Screen/PopupQueue.h`, `TouchOwners.h`, `TouchGestures.h` | 작음 | 모른다 |
| 화면의 계산(엔진 없음) | `Screen/`의 `HudViews`, `ItemViews`, `MenuViews`, `TradeViews`, `CombatLabels`, `ScreenTransition` | `Screen/` 합 1,068줄 | 안다(게임의 것이 맞음) |
| 화면 관리자 | `UI/MmoUiManager.{h,cpp}` | 220 + 1,035줄, 함수 47개 | 안다: 일반 기능과 게임 흐름이 한 클래스 |
| 뿌리 위젯(층) | `UI/MmoUiRoot` | 51줄 | 모른다 |
| 화면 위젯 기반 | `UI/MmoScreenWidget` | 72줄 | 관리자만 안다 |
| 뷰모델 기반과 매크로 | `UI/ViewModels/MmoViewModel.{h,cpp}` | 206줄 | 안다: `Refresh(UMmoSession&)`, `Session()`, `Controller()`, 소리, 글 |
| 화면의 뷰모델 | `UI/ViewModels/` | 합 3,850줄 | 안다(게임의 것이 맞음) |
| 화면 위젯 | `UI/Mmo*Widget` 27개 | `UI/` 합 6,215줄 | 안다(게임의 것이 맞음) |
| 위젯 생성기 | `PortfolioMmoEditor/Private/MmoCreateWidgetsCommandlet.cpp` | 2,095줄 | 안다: 빌더(`FWidgetBlueprintBuilder`)와 화면마다의 `Create…` 함수가 한 파일 |
| 에셋 경로 | `UI/MmoUiPaths.h` | 경로 26개 | 안다 |

경로는 모두 `mmo/client-unreal/Source/PortfolioMmo/` 아래입니다(생성기만 `Source/PortfolioMmoEditor/`).

엔진 없는 코드(`Protocol/`, `World/`, `Screen/`, `Data/`)는 `Tests/run.mjs`가 clang으로 빌드해 테스트합니다. UI 쪽 테스트는 `ScreenTest`, `HudViewTest`, `ItemViewTest`, `MenuViewTest`, `TradeViewTest`, `MapViewTest`와 엔진 안의 `Mmo.ViewModel.Inventory`·`Party`·`Trade`입니다.

## 3. 프레임워크가 아닌 까닭 (고칠 것)

1. **화면 관리자에 게임 흐름이 섞여 있다.** `UMmoUiManager`의 함수 47개를 가르면 일반 기능이 약 300줄, 게임 흐름이 약 490줄, 개발용 옵션(`OpenFromCommandLine`)이 115줄입니다(5절의 표). `#include`가 43줄입니다.
2. **화면 하나를 더할 때 여덟 곳을 고친다.** 창고 화면으로 센 값입니다.
   - `Screen/ScreenStack.h`의 `EScreen` 항목
   - `Screen/ScreenStack.cpp`의 `Rules` 줄(열거형과 같은 차례여야 하고, 주석으로만 지킴)
   - `UI/MmoUiPaths.h`의 경로
   - `UI/MmoUiManager.cpp`의 `ClassOf` 분기(60줄)
   - 위젯 클래스
   - 뷰모델 클래스
   - 생성기의 `#include`, `Create…` 함수, 실행 차례와 `-…Only` 옵션
   - 관리자의 여는 함수와 개발용 옵션의 이름 분기
3. **규칙 표가 게임의 화면을 이름으로 안다.** `FScreenStack::Back`이 `EScreen::Hud`를 보고 `ReleaseTarget`·`OpenSettings`를 답하고, `ClosedBy`가 `EScreen::Login`과 이 게임의 `ELeave`(죽음, 캐릭터 선택으로, 끊김)를 봅니다.
4. **여닫는 함수가 화면마다 있다.** `ToggleCharacter`·`ToggleMap`·`ToggleSkills`·`ToggleQuest`·`TogglePartyWindow`·`ToggleInventory`와 `ShowShop`·`ShowCraft`·`ShowQuest`의 아홉이 같은 조건("HUD가 떠 있고 죽지 않았을 때")을 되풀이합니다. 다른 것은 가방을 닫을 때 아이템 상세를 함께 닫는 것 하나입니다.
5. **뷰모델 기반이 세션을 안다.** `Refresh(UMmoSession&)`가 기반의 순수 가상 함수입니다.
6. **생성기가 한 파일이다.** 빌더와 스타일, 화면 30여 개의 배치, 아이콘 가져오기가 함께 있고, 무엇을 만들지는 `Main`의 손으로 쓴 차례와 옵션 분기가 정합니다.
7. **두 번째 사용자가 없다.** 프레임워크만으로 도는 코드(테스트 포함)가 없습니다.

## 4. 목표 구조

```
mmo/client-unreal/
  Plugins/PortfolioUi/                 ← 프레임워크(프로젝트 플러그인). 게임 모듈을 모른다
    Source/PortfolioUi/                ← 런타임 모듈 (UMG, CommonUI, CommonInput, FieldNotification에만 기댐)
      Public/Core/                     ← 엔진 없는 코드, namespace UiCore
        ScreenStack.h                  ·  화면 id와 규칙으로 도는 스택(층, 뒤로 가기, 입력 모드, 묶음 닫기)
        PopupQueue.h, TouchOwners.h, TouchGestures.h
      Public/
        UiScreenManager.h              ·  층에 올리고 내리기, 위젯 캐시, 클래스 비동기 로드, 미리 읽기, 입력 설정, 뷰모델 보관과 Refresh
        UiViewModel.h                  ·  FieldNotify 구현, Refresh(), UI_SET·UI_BIND 매크로
        UiScreenWidget.h, UiRoot.h     ·  CommonUI 활성화 위젯 기반, 층
    Source/PortfolioUiEditor/          ← 에디터 모듈: 위젯 블루프린트 빌더(FWidgetBlueprintBuilder)
  Source/PortfolioMmo/
    Public/Screen/MmoScreens.h         ← 이 게임의 화면 표: 화면 id, 규칙, 에셋 이름을 한 줄에
    Public/UI/MmoUiFlow.h              ← 게임 흐름: 로그인 → 캐릭터 선택 → 월드, 죽음, 끊김, 여닫기, 확인·수량 팝업, 알림
    Public/UI/ViewModels/MmoViewModel.h← UUiViewModel + Session(), Controller(), 소리, 글
    Private/UI/MmoUiDev.cpp            ← 개발용 옵션(-MmoOpen, -MmoShot, -MmoKey). Shipping에서 빠짐
  Source/PortfolioMmoEditor/
    MmoCreateWidgetsCommandlet.cpp     ← 화면마다의 배치 함수와 그 표
```

지키는 것:

- **규칙은 엔진 없는 코드에 둔다.** Unity 클라이언트가 같은 구조를 C#으로 옮깁니다(백로그 7). `Core/`는 표준 C++만 씁니다.
- **CommonUI는 그대로 쓴다**(110에서 정함): 활성화 스택은 쓰지 않고 층은 `UOverlay`, 규칙은 표가 정하고 CommonUI는 그 답을 나릅니다.
- **같은 개념을 두 번 정의하지 않는다**(루트 `AGENTS.md`): 화면의 id·규칙·에셋 이름은 표 한 줄이 원본입니다.
- **프레임워크에서 게임으로 가는 길은 델리게이트나 가상 함수뿐이다**(예: 닫을 화면이 없을 때의 뒤로 가기, 입력 모드가 바뀜).

## 5. 화면 관리자의 함수를 가르기

| 갈 곳 | 함수 (지금의 줄 수) |
| --- | --- |
| 프레임워크의 화면 관리자 | `Initialize`(26)·`Deinitialize`(24)의 일반 부분, `Tick`의 뷰모델 `Refresh`(14), `ViewModelOf`(13), `PlayerControllerChanged`(16), `Open`(42), `Close`(15), `Show`(14), `CloseFor`(17), `PreloadWorldAssets`(20), `Back`(28)의 닫기 부분, `InputConfig`(12), `ApplyInputMode`(21), `ToggleHidden`(8), `RefreshTexts`(19), `TouchOwners`와 터치를 놓는 입력 전처리기 |
| 게임 흐름(`UMmoUiFlow`) | `HandlePacket`(102), `ShowDeath`(9), `HandleClosed`(24), `HandleReconnecting`(9), `BeginLoading`(15)·`TickLoading`(33)·`EndLoading`(10), `ShowEvents`(50), `ShowNotice`(23), `Confirm`(5), `Quantity`(5), `UpdateInvite`(11), 여닫는 함수 9개(`Toggle…` 6개와 `Show…` 3개. 합 97), `ShowItemDetail`(9), `ShowEnchant`(7), `FocusChat`(10), `LogOut`(8), `ReturnToCharacterSelect`(8), `ConfirmCharacterSelect`(5), `QuitGame`(16), `ShowGuide`(30), 시연 표시의 켜짐(`IsStatsShown`) |
| 개발용 파일 | `OpenFromCommandLine`(115) |

관리자 안에 박힌 게임 지식 가운데 훅으로 빼야 하는 것:

- `Close`가 `EScreen::Confirm`이면 확인 뷰모델의 대기열을 비움(379줄) → 닫힘 알림을 흐름이 듣는다.
- `Open`이 `EScreen::Hud`를 만들면 `PendingHud`를 놓음(370줄) → 미리 읽은 핸들은 화면 id로 일반화한다.
- `Show`가 HUD가 아닌 층이면 창 여는 소리를 틈(611줄) → 보임 알림을 흐름이 듣는다.
- `ApplyInputMode`가 컨트롤러의 `SetManualMoveBlocked`를 부름(651줄) → 입력 모드 바뀜 알림.
- `Tick`이 HUD가 떠 있으면 `UpdateInvite`·`ShowEvents`를 부름(187줄) → 흐름의 틱.
- `Back`의 대상 풀기와 설정 열기(431줄) → 닫을 화면이 없을 때의 훅.

밖에서 관리자를 부르는 곳(옮길 때 고칠 곳): `GetSubsystem<UMmoUiManager>` 57곳, 파일 27개.

- `Open`·`Close`·`ViewModel<T>`·`InputConfig`·`Back`·`TouchOwners`: 프레임워크의 관리자에 남으므로 이름만 바뀝니다.
- 컨트롤러(`Game/MmoPlayerController.cpp`)의 여닫기 8곳, `FocusChat`, `ToggleHidden`.
- HUD 위젯의 여닫기 6곳과 `ShowNotice` 2곳.
- 설정 위젯이 멤버 함수 포인터로 묶은 4곳(`ConfirmCharacterSelect`, `LogOut`, `ShowGuide`, `QuitGame`).
- 뷰모델의 `Confirm` 3곳, `Quantity` 3곳, `ShowEnchant` 1곳, `BeginLoading` 2곳, 시연 표시 5곳(`UMmoViewModel::Ui()`를 거침).

## 6. 단계

단계마다 빌드와 8절의 확인을 통과시키고, 사용자가 말할 때만 커밋합니다. 앞 단계는 뒤 단계 없이도 값이 있게 잘랐습니다.

### 0단계. 기준 잡기

- 8절의 확인을 지금 코드로 한 번 돌려 통과하는 것을 봅니다(화면 14개의 그림을 기준으로 남김).
- 3절의 수치를 다시 셉니다(관리자의 줄 수, 화면 하나가 닿는 곳).

### 1단계. 화면 관리자를 일반 기능과 게임 흐름으로 가르기 (같은 모듈 안에서)

- `UMmoUiFlow`(`ULocalPlayerSubsystem`)를 만들어 5절의 "게임 흐름" 함수와 세션의 구독(`HandlePacket`, `HandleClosed`, `HandleReconnecting`)을 옮깁니다.
- 관리자에는 5절의 첫 줄만 남기고, 게임 지식 여섯 곳을 델리게이트로 바꿉니다.
- `OpenFromCommandLine`을 `MmoUiDev.cpp`로 옮깁니다(`MmoDev`로 읽는 그대로).
- 부르는 곳을 옮깁니다(5절의 목록).
- 끝의 기준: 관리자의 `.cpp`가 게임의 헤더(`Net/`, `World/`, `UI/ViewModels/Mmo*`, 패킷)를 include하지 않습니다. 동작은 그대로입니다.

### 2단계. 화면 등록을 한 곳으로

- 이 게임의 화면 표를 한 파일(`Screen/MmoScreens`)에 둡니다. 한 줄이 화면 id, 층, 뒤로 닫힘, 입력 모드, 있는 곳, 에셋 이름, 함께 닫히는 부모 화면(아이템 상세 → 가방)을 가집니다.
- `ClassOf`의 분기, `MmoUiPaths`의 화면 줄 19개, `Rules` 배열의 차례 의존을 없앱니다(화면이 아닌 경로 7개: 조이스틱, 아이템 칸, 퀵슬롯 줄, 버튼, 알림, 이름표, 채팅은 남음).
- 여닫는 함수 9개를 `Toggle(화면)`과 `OpenInWorld(화면)` 둘로 합칩니다. 조건("HUD가 떠 있고 죽지 않았을 때")은 한 곳에 둡니다.
- 개발용 `-MmoOpen=이름`의 이름 분기도 표의 이름을 씁니다.
- 끝의 기준: 화면 하나의 흔적이 표 한 줄, 위젯, 뷰모델, 생성기, 그 화면을 여는 곳에만 있습니다(창고로 다시 셈).

### 3단계. 규칙 표에서 게임 지식 빼기

- `FScreenStack`이 화면을 id(작은 정수)와 등록된 규칙으로만 다루게 합니다. `EScreen`은 게임 쪽의 열거형으로 남고 id로 넘깁니다.
- `Back`은 "이 화면을 닫는다 / 닫을 것이 없다"만 답합니다. 대상 풀기와 설정 열기는 흐름이 정합니다(지금의 `EBack` 네 값 가운데 둘이 게임의 것).
- `ClosedBy(ELeave)`는 "있는 곳"의 묶음으로 닫는 일반 함수가 되고, 죽음·캐릭터 선택으로·끊김이 어느 묶음을 닫는지는 게임의 표가 정합니다.
- `ScreenTest`를 둘로 가릅니다: 시험용 화면으로 보는 프레임워크의 테스트와, 이 게임의 표가 맞는지 보는 테스트(창과 팝업이 빠짐없이 죽을 때 닫히는 것 등은 남김).
- 끝의 기준: 스택의 소스에 이 게임의 화면 이름이 없습니다.

### 4단계. 뷰모델 기반 가르기

- `UUiViewModel`: FieldNotify 구현, `Start()`, 인자 없는 `Refresh()`, 값이 달라질 때만 알리는 매크로와 묶는 매크로.
- `UMmoViewModel : UUiViewModel`: `Session()`, `Controller()`, 소리, 글, 지금의 `Refresh(UMmoSession&)`(기반의 `Refresh()`를 구현해 넘김).
- 화면의 뷰모델과 위젯의 `MMO_BIND` 150줄은 그대로 둡니다(매크로 이름을 바꿀지는 7절).
- 끝의 기준: 프레임워크의 관리자가 `UUiViewModel`만 알고 프레임마다 `Refresh()`를 부릅니다. `Mmo.ViewModel.*` 테스트가 그대로 통과합니다.

### 5단계. 프레임워크를 플러그인으로 옮기기

- `Plugins/PortfolioUi/`를 만들고 4절의 파일을 옮깁니다. 클래스 이름에서 `Mmo`를 뗍니다.
- 고칠 설정: `PortfolioMmo.uproject`(플러그인 켜기), 두 `Build.cs`(의존성), `Tests/run.mjs`의 엔진 없는 폴더 목록(32줄의 `ENGINE_FREE`에 플러그인의 `Core/`를 더함), 클래스 경로를 적은 설정(`Config/DefaultGame.ini`의 `InputData=/Script/PortfolioMmo.MmoUiInputData`).
- 위젯 블루프린트의 부모는 화면마다의 C++ 클래스(`UMmoStorageWidget` 등)라 경로가 바뀌지 않습니다. 그래도 끝에 위젯을 전부 다시 생성해 봅니다.
- 끝의 기준: 플러그인의 모듈이 `PortfolioMmo`에 기대지 않고 빌드됩니다(1절의 기준 1).

### 6단계. 생성기 가르기

- `FWidgetBlueprintBuilder`와 스타일 표를 플러그인의 에디터 모듈로 옮깁니다(스타일의 값은 게임이 줌).
- 화면마다의 `Create…` 함수를 표에 등록하고(이름, 묶음, 필요한 것), `Main`은 표를 돕니다. `-FrontOnly`·`-MenuOnly`·`-HudOnly` 같은 옵션은 표의 묶음 이름이 됩니다.
- 화면마다의 파일로 쪼갤지는 7절(기본값: 쪼개지 않음. 구조가 달라지지 않음).
- 끝의 기준: 생성 결과로 띄운 화면 14개가 0단계의 그림과 같습니다.

### 7단계. 증명과 문서

- 프레임워크만 쓰는 테스트를 더합니다: 엔진 없는 쪽은 시험용 화면으로(3단계), 엔진 쪽은 할 수 있는 만큼(아래 "알아 둘 것"의 로컬 플레이어 제약).
- 화면 하나가 닿는 곳을 다시 세어 전후를 적습니다(여덟 곳 → 넷).
- `mmo/MANUAL.md`에 구조와 "화면 더하기" 순서를 적고, 백로그 113에 한 것·정한 것·확인·확인하지 못한 것을 적습니다(110–112의 양식).
- 이 문서를 지웁니다.

## 7. 정할 것 (기본값으로 진행하고 백로그에 적어 사용자가 바꿀 수 있게 함)

| 정할 것 | 기본값 | 다른 길 |
| --- | --- | --- |
| 프레임워크를 두는 곳 | 프로젝트 플러그인 `Plugins/PortfolioUi/` | 같은 프로젝트의 모듈(`Source/PortfolioUi/`). 플러그인이 막히면 이쪽 |
| 이름 | 모듈 `PortfolioUi`, 클래스 `UUiScreenManager`·`UUiViewModel`·`UUiScreenWidget`·`UUiRoot`, 네임스페이스 `UiCore` | 사용자가 정한 이름 |
| 묶는 매크로의 이름 | 프레임워크가 `UI_SET`·`UI_BIND`를 정하고, `MMO_SET`·`MMO_BIND`는 지움(150줄을 한 번에 바꿈) | 게임 쪽에 옛 이름의 별칭을 둠 |
| 확인·수량 팝업과 알림 | 게임 흐름에 둠(위젯과 뷰모델이 게임의 것) | 프레임워크의 대화 상자 서비스로 올림(팝업 대기열은 이미 엔진 없는 코드) |
| 화면 전환 덮개(`BeginLoading`, `FScreenTransition`) | 게임 흐름에 둠 | 프레임워크의 전환 기능으로 올림 |
| 공용 버튼 `UMmoButtonWidget` | 게임에 둠(키 표, 글, 아이콘 표를 앎) | 터치 소유권 부분만 프레임워크의 버튼 기반으로 |
| 생성기의 화면마다 파일 | 쪼개지 않음 | 화면마다 파일 |
| 성능 측정 | 프레임마다 도는 길(`Tick`의 `Refresh`)이 그대로면 재지 않음. 바뀌면 [performance.md](performance.md)의 "UI를 뷰모델로 바꾼 전후" 방법으로 한 번만 | |

## 8. 확인 방법

저장소 루트에서 돌립니다.

```sh
# 엔진 없는 테스트 (약 15초)
node mmo/client-unreal/Tests/run.mjs
# 에디터 타깃 빌드
"/Users/Shared/Epic Games/UE_5.8/Engine/Build/BatchFiles/Mac/Build.sh" PortfolioMmoEditor Mac Development -Project="$PWD/mmo/client-unreal/PortfolioMmo.uproject"
# 위젯 생성 (옵션은 MANUAL의 명령 표)
"/Users/Shared/Epic Games/UE_5.8/Engine/Binaries/Mac/UnrealEditor-Cmd" "$PWD/mmo/client-unreal/PortfolioMmo.uproject" -run=MmoCreateWidgets -unattended -nosplash -nullrhi
# 엔진 안의 자동 테스트 여섯 (로그의 Test Completed. Result={Success}와 EXIT CODE: 0)
"/Users/Shared/Epic Games/UE_5.8/Engine/Binaries/Mac/UnrealEditor-Cmd" "$PWD/mmo/client-unreal/PortfolioMmo.uproject" -ExecCmds="Automation RunTests Mmo; Quit" -unattended -nosplash -nullrhi -nosound -stdout
# 끝내기 전
npm run check
```

게임으로 화면 보기(서버와 시험용 캐릭터가 필요):

```sh
# 서버: 임시 DB로, 개발 명령을 켜고 (다른 터미널에서 띄워 둠)
dotnet run -c Release --project mmo/server/src -- --port 7806 --database /tmp/ui.sqlite --dev
# 시험용 캐릭터: 봇 하나가 계정 ui_0000과 캐릭터를 만든다 (빈 DB에서는 -MmoEnter가 들어갈 캐릭터가 없음)
dotnet run -c Release --project mmo/server/tools/load-test -- --bots 1 --prefix ui --port 7806 --seconds 5
# 화면 하나를 열고 5초 뒤에 그 화면을 PNG로 찍는다
"/Users/Shared/Epic Games/UE_5.8/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor" "$PWD/mmo/client-unreal/PortfolioMmo.uproject" -game -windowed -ResX=1280 -ResY=720 -unattended -MmoServer=127.0.0.1:7806 -MmoLogin=ui_0000 -MmoEnter -MmoOpen=Inventory -MmoShot=/tmp/ui_Inventory.png -stdout -FullStdOutLogOutput
```

- 화면 14개: `-MmoOpen=`에 `Settings`, `Character`, `Skills`, `Inventory`, `Map`, `Quest`, `Party`, `Shop`, `Craft`, `Storage`, `Enchant`, `ItemDetail`, `Confirm`, `Quantity`를 하나씩 줍니다(창고는 창고 NPC 곁, 강화는 강화 주문서가 있어야 함: `-MmoDevCommand=`로 맞춤. MANUAL의 "시작" 줄).
- 키가 가는 길: `-MmoKey=Escape`(HUD에서 설정이 열림), `-MmoOpen=Settings -MmoKey=Escape`(닫힘), `-MmoKey=I`(가방이 열림).
- 로그에서 볼 것: `Error:`와 `Assertion failed`·`Ensure condition`이 없는 것.
- 로그인·캐릭터 선택·만들기·사망 화면은 `-MmoShot`으로 찍히지 않습니다(월드에 들어간 뒤에만 찍음). 로그와 손으로 봅니다.

## 9. 알아 둘 것

- **메인 체크아웃에서 한 번에 한 세션만.** 에디터 빌드와 위젯 생성이 `Binaries/`·`Intermediate/`와 LFS의 `Content/`를 씁니다. worktree에서는 처음부터 다시 빌드해야 합니다.
- **브랜치를 바꾸지 않습니다.** Unity가 `idle/client/`를 열고 있을 수 있어 `switch`·`checkout`·`merge`·`stash` 대신 ref만 옮깁니다(루트 `AGENTS.md`의 Git). 커밋은 경로를 지정해서 하고(`git add -A` 금지), 사용자가 말할 때만 합니다.
- **조작 안내 창이 손 조작을 막습니다.** 안내는 서버 주소와 캐릭터마다 닫아야 본 것으로 남습니다. 새 포트의 서버에서 `-MmoAttack`이나 공격 키가 듣지 않으면 이것이고, `-MmoShot`을 함께 주면 뜨지 않습니다.
- **Mac의 Unreal 입력은 실제 포인터의 자리를 읽습니다.** 배경으로 보낸 클릭과 `-faketouches`의 터치는 엉뚱한 자리로 들어갑니다. 누르는 확인은 실제 포인터로 합니다.
- **엔진 안의 자동 테스트에는 로컬 플레이어가 없습니다.** 화면 관리자는 `ULocalPlayerSubsystem`이라 자동 테스트에서 만들지 못했습니다(108). 관리자의 판단을 엔진 없는 쪽에 둘수록 테스트가 됩니다.
- **위젯 블루프린트는 생성물입니다.** 배치의 원본은 생성기의 코드이고, 에디터에서 고친 배치는 다시 만들 때 덮입니다. `BindWidget`의 이름이 어긋나면 위젯 블루프린트의 컴파일이 실패합니다.
- **Shipping에는 개발용 옵션이 없습니다**(`MmoDev`. 109). 개발용 코드를 옮길 때 이 가드를 지킵니다.
- **성능 측정은 꼭 필요할 때 한 번만 하고, 걸리는 시간을 먼저 말합니다**(사용자, 2026-12-17).

## 10. 하지 않는 것

- 화면의 모양과 배치, 게임의 규칙을 바꾸지 않습니다.
- CommonUI의 활성화 스택, 게임패드 탐색, 조작 안내 줄을 넣지 않습니다(110에서 정함).
- Unity 클라이언트를 만들지 않습니다(백로그 7. 이 구조를 옮길 대상일 뿐).
- `mmo/README.md`와 백로그의 "현재 있는 것"은 고치지 않습니다(사용자가 미룸).

## 끝낸 뒤

- 구조와 "화면 더하기" 순서는 `mmo/MANUAL.md`에, 한 것과 확인은 백로그 113에 적습니다.
- 이 문서는 지웁니다. 계획은 끝나면 쓸모가 없고, 남기면 MANUAL과 두 벌이 됩니다.
