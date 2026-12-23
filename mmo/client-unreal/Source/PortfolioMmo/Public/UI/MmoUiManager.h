#pragma once

#include "CoreMinimal.h"
#include "Screen/ScreenStack.h"
#include "Screen/ScreenTransition.h"
#include "Screen/TouchOwners.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "Tickable.h"

#include "MmoUiManager.generated.h"

struct FStreamableHandle;
class IInputProcessor;
class UMmoLoadingScreen;
class UMmoNoticeWidget;

enum class EMmoNoticeTone : uint8
{
	Info,
	Reward,
	Warning,
};

class UMmoSession;
class UMmoUiRoot;
class UMmoViewModel;
class UUserWidget;
struct FUIInputConfig;

namespace portfolio::mmo
{
	class Packet;
}

/**
 * 화면 관리자. 뿌리 위젯(UMmoUiRoot)의 층에 화면을 올리고 내리며, 무엇이 열렸는지와 뒤로 가기, 입력 모드는 FScreenStack의 판단을 따른다.
 * 화면은 위젯 블루프린트(MmoUiPaths)를 비동기로 불러와 만들고, 닫아도 지우지 않고 다음에 다시 쓴다.
 * 세션을 들어 로그인하면 캐릭터 선택으로, 월드에 들어가면 HUD로, 연결이 끊기면 로그인 화면으로 바꾼다.
 * 화면의 뷰모델(UMmoViewModel)도 여기서 만들어 가지고, 프레임마다 한 번 모델을 다시 읽게 한다(Tick).
 */
UCLASS()
class PORTFOLIOMMO_API UMmoUiManager : public ULocalPlayerSubsystem, public FTickableGameObject
{
	GENERATED_BODY()

public:
	/** 화면이 보이게 된 뒤에 부른다(이미 만든 화면이면 바로). */
	using FOnShown = TFunction<void(UUserWidget&)>;

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void PlayerControllerChanged(APlayerController* NewPlayerController) override;

	/** 만든 뷰모델을 모두 Refresh한다. 월드의 틱에서 돌아 Slate가 그리기 전에 값이 맞는다(패킷은 앞 프레임의 끝에 반영됨). */
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual ETickableTickType GetTickableTickType() const override { return IsTemplate() ? ETickableTickType::Never : ETickableTickType::Always; }
	virtual UWorld* GetTickableGameObjectWorld() const override { return GetWorld(); }

	/** 그 클래스의 화면 뷰모델. 처음 달라고 할 때 만들어 한 번 채우고, 앱이 끝날 때까지 가진다(화면 위젯을 닫아도 다시 쓰는 것과 같음). */
	template <typename T>
	T* ViewModel()
	{
		return CastChecked<T>(ViewModelOf(T::StaticClass()));
	}

	/** 화면을 연다. 이미 열려 있으면 그 층의 맨 위로 올린다. */
	void Open(MmoScreen::EScreen Screen, FOnShown OnShown = nullptr);

	void Close(MmoScreen::EScreen Screen);
	/** 그때 닫을 화면을 모두 닫는다(내가 죽음, 캐릭터 선택으로, 끊김). 목록은 화면 규칙 표(FScreenStack::ClosedBy)가 낸다. */
	void CloseFor(MmoScreen::ELeave Leave);

	/** 로그인, 캐릭터 선택, 월드 입장에만 전체 화면을 덮는다. */
	void BeginLoading(MmoScreen::EScreen Destination, const TCHAR* MessageKey);
	void TickLoading(float DeltaTime);
	bool IsLoading(MmoScreen::EScreen Destination) const { return Transition.To(Destination); }

	/** 뒤로 가기(Esc, Android 뒤로 버튼). 닫을 창이 없고 게임 중이면 설정을 연다. CommonUI가 맨 위 화면(UMmoScreenWidget)에 준 뒤로 가기가 여기로 온다. */
	void Back();

	/** 지금의 입력 설정: 화면 규칙 표의 입력 모드(불러오는 중이면 Ui)를 CommonUI의 설정으로 옮긴 것. 화면 위젯도 이것을 답한다. */
	FUIInputConfig InputConfig() const;

	/** 인벤토리 창을 열고 닫는다(HUD의 가방 버튼과 I 키. 32). 닫을 때 상세 창도 닫는다. */
	void ToggleInventory();

	/** 인벤토리 칸(bEquipment면 입은 장비의 칸. 34)의 아이템 상세 창을 연다(32). */
	void ShowItemDetail(uint32 Slot, bool bEquipment = false);

	/** 강화 주문서(그 아이템 번호)로 강화 창을 연다(35). */
	void ShowEnchant(uint32 ScrollItemId);

	/** 캐릭터 창을 열고 닫는다(HUD의 캐릭터 버튼과 C 키. 31). 게임 중이고 죽어 있지 않을 때만 연다. */
	void ToggleCharacter();

	/** 전체 지도를 열고 닫는다(미니맵 누르기와 M 키. 76). 여는 조건은 캐릭터 창과 같다. */
	void ToggleMap();

	/** HUD의 채팅창 입력에 초점을 준다(PC의 Enter. 41). 죽은 동안에도 준다(서버가 받음). HUD가 없으면 아무것도 하지 않는다. */
	void FocusChat();

	/** 상점 창을 연다(상점 NPC에게 말하면. 37). */
	void ShowShop();

	/** 제작 창을 연다(제작 NPC에게 말함. 48). HUD가 떠 있고 죽지 않았을 때만. */
	void ShowCraft();

	/** 퀘스트 창을 연다(퀘스트 NPC에게 말함. 50). HUD가 떠 있고 죽지 않았을 때만. */
	void ShowQuest();

	/** 퀘스트 창을 열거나 닫는다(HUD의 퀘스트 버튼과 L 키. 50). */
	void ToggleQuest();

	/** 스킬 창을 열고 닫는다(HUD의 스킬 버튼과 K 키. 36). 여는 조건은 캐릭터 창과 같다. */
	void ToggleSkills();

	/** 언어가 바뀌면 키로 채운 버튼과 글 상자(이 월드의 것)를 다시 채운다(74). */
	void RefreshTexts();

	/** 개발 빌드의 UI 숨기기(68): 뿌리 위젯의 층(이름표, HUD, 창, 팝업, 알림)을 모두 감추거나 다시 보인다. */
	void ToggleHidden();

	/** 시연 표시(프레임, 보이는 캐릭터 수, 지연. 30)를 켰다. 설정 창의 줄로 바꾸고, 기기에 남기지 않는다(앱을 다시 켜면 꺼짐). */
	bool IsStatsShown() const { return bShowStats; }
	void SetStatsShown(bool bShown) { bShowStats = bShown; }

	/** 알림 층에 잠깐 글을 띄운다. */
	void ShowNotice(const FText& Message, EMmoNoticeTone Tone = EMmoNoticeTone::Info);

	/** 예·아니요를 묻는 팝업. 예를 누르면 OnYes를, 아니요를 누르면 OnNo(있으면)를 부른다. 버튼 글은 Strings의 키로 바꿀 수 있다(파티 초대의 수락·거절. 42). */
	int32 Confirm(const FText& Message, TFunction<void()> OnYes, TFunction<void()> OnNo = nullptr, const TCHAR* YesKey = TEXT("common.yes"), const TCHAR* NoKey = TEXT("common.no"));

	/** 받은 파티 초대의 만료를 보고, 만료됐으면 초대 팝업을 닫는다(HUD가 프레임마다 부름. 42). */
	void UpdateInvite();

	/** 파티 창을 열고 닫는다(HUD의 파티 버튼. 42). 여는 조건은 캐릭터 창과 같다. */
	void TogglePartyWindow();

	/** 1부터 Max까지의 수를 고르는 팝업(떨어뜨리기, 상점, 창고). 확인을 누르면 고른 수로 OnChosen을 부른다. */
	void Quantity(const FText& Title, int32 Max, TFunction<void(int32)> OnChosen, uint32 UnitPrice = 0);

	/** 손가락마다의 주인(조이스틱, 버튼, 카메라). 위젯과 컨트롤러가 누를 때 가지고, 뗄 때는 입력 전처리기가 놓는다. */
	MmoScreen::FTouchOwners& TouchOwners() { return Touches; }

	/** 확인을 받은 뒤 로그아웃한다(설정 창의 버튼). */
	void LogOut();

	/** 월드를 떠나 캐릭터 선택으로 돌아간다(설정 창의 버튼). 연결은 그대로다. */
	void ReturnToCharacterSelect();

	/** 확인 팝업을 거쳐 캐릭터 선택으로 돌아간다(설정 창. 77). */
	void ConfirmCharacterSelect();

	/** 확인 팝업을 거쳐 게임을 끝낸다(설정 창의 게임 종료. 77). 월드 안이면 로그아웃을 마친 뒤 끝낸다. */
	void QuitGame();

	/** 조작 안내(94)를 띄운다: PC는 키 표에서 채운 키, 터치 기기는 조이스틱과 버튼의 설명. 닫으면 이 캐릭터를 본 것으로 기기에 남긴다. */
	void ShowGuide();

private:
	void EndLoading();
	UMmoViewModel* ViewModelOf(UClass* Class);

	/** 모델에 쌓인 알릴 일(실패한 요청의 이유, 얻은 것, 보스의 등장, 배운 스킬 등)을 꺼내 알림 층에 띄운다. HUD가 떠 있는 동안 프레임마다 부른다. */
	void ShowEvents();

	/** 뷰모델의 클래스 → 만든 뷰모델. */
	UPROPERTY()
	TMap<TObjectPtr<UClass>, TObjectPtr<UMmoViewModel>> ViewModels;

	UPROPERTY()
	TObjectPtr<UMmoLoadingScreen> Loading;
	MmoScreen::FScreenTransition Transition;

	/** 월드에 들어가는 로딩에서 화면에 필요한 텍스처가 다 올라왔는가. */
	bool bFieldStreamed = false;

	/** 로그인 중 시작한 HUD 요청은 첫 화면을 만들 때까지만 유지한다. */
	TSharedPtr<FStreamableHandle> PendingHud;

	/**
	 * 월드의 창과 팝업의 위젯 클래스, 아이콘 그림을 입장할 때 미리 불러온 핸들(112). 월드에 있는 동안 잡아 둔다.
	 * 미리 불러오지 않으면 창을 처음 여는 프레임에 그 패키지를 읽고(게임 스레드 +2.9 ms) 칸의 아이콘을 동기로 읽는다(+0.6 ms).
	 */
	TSharedPtr<FStreamableHandle> WorldAssets;
	void PreloadWorldAssets();

	void Show(MmoScreen::EScreen Screen, UUserWidget& Widget, const FOnShown& OnShown);
	void RefreshViewModels();
	void ApplyInputMode();
	void OpenFromCommandLine();

	/** 개발용: -MmoOpen과 -MmoTour가 적은 이름의 화면을 연다. */
	void OpenNamed(const FString& Screen);

	/** 개발용: 명령줄의 -MmoShot이 있으면 Delay초 뒤 화면을 한 번 찍는다. */
	void ShootFromCommandLine(float Delay);
	void HandlePacket(const portfolio::mmo::Packet& Packet);

	/** 내가 죽었다(Died, 또는 죽은 채 넘겨받음. 46): 열린 창을 닫고 사망 화면을 띄운다. */
	void ShowDeath();
	void HandleClosed(const FString& Reason);

	/** 다시 붙는 동안 알림 층에 "다시 연결 중"을, 다시 붙으면 "다시 연결되었습니다"를 띄운다(64). 월드와 HUD는 그대로 둔다. */
	void HandleReconnecting(bool bReconnecting);
	APlayerController* PlayerController() const;
	UMmoSession& Session() const;

	UPROPERTY()
	TObjectPtr<UMmoUiRoot> Root;

	/** 화면(EScreen) → 만든 위젯. */
	UPROPERTY()
	TMap<uint8, TObjectPtr<UUserWidget>> Widgets;

	UPROPERTY()
	TObjectPtr<UMmoNoticeWidget> Notice;

	MmoScreen::FScreenStack Stack;
	MmoScreen::FTouchOwners Touches;
	/** 모든 터치의 뗌을 위젯보다 먼저 보는 Slate 입력 전처리기(손가락의 주인을 놓음). */
	TSharedPtr<IInputProcessor> TouchReleaser;

	bool bShowStats = false;

	/** 글자·숫자 키를 키 코드로 다시 읽는다(Mac의 입력기, 89). */
	TSharedPtr<IInputProcessor> KeyCodeInput;
	FDelegateHandle PacketHandle;
	FDelegateHandle ClosedHandle;
	FDelegateHandle ReconnectHandle;
	FDelegateHandle LanguageHandle;

	/** 게임 종료로 로그아웃하는 중이다(닫히면 앱을 끝냄). */
	bool bQuitting = false;

	/** 열린 확인 팝업이 파티 초대의 것이다(만료되면 닫음. 42). */
	int32 InviteConfirm = 0;
};
