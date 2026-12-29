#pragma once

#include "CoreMinimal.h"
#include <optional>

#include "Screen/MmoScreens.h"
#include "Screen/ScreenTransition.h"
#include "Subsystems/LocalPlayerSubsystem.h"

#include "MmoUiFlow.generated.h"

struct FStreamableHandle;
class IInputProcessor;
class UMmoLoadingScreen;
class UMmoNameTagLayer;
class UMmoNoticeWidget;

enum class EMmoNoticeTone : uint8
{
	Info,
	Reward,
	Warning,
};

class UMmoSession;
class UUiScreenManager;

namespace portfolio::mmo
{
	class Packet;
}

/**
 * 이 게임의 화면 흐름. 화면 관리자(UUiScreenManager)는 화면을 올리고 내리는 법만 알고, 언제 무엇을 여는지는 여기서 정한다.
 * 세션을 들어 로그인하면 캐릭터 선택으로, 월드에 들어가면 HUD로, 내가 죽으면 사망 화면으로, 연결이 끊기면 로그인 화면으로 바꾼다.
 * 화면 표(MmoScreen::Screens)를 화면 관리자에 주고, 창을 여닫는 조건(HUD가 떠 있고 죽지 않았을 때), 확인·수량 팝업, 알림 층의 글, 화면 전환 덮개(불러오는 중)도 여기 있다.
 * 화면 관리자의 델리게이트(뿌리가 생김, 프레임의 끝, 화면이 뜨고 닫힘, 뒤로 가기, 입력 모드)를 들어 게임의 일을 한다.
 */
UCLASS()
class PORTFOLIOMMO_API UMmoUiFlow : public ULocalPlayerSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** 로그인, 캐릭터 선택, 월드 입장에만 전체 화면을 덮는다. */
	void BeginLoading(MmoScreen::EScreen Destination, const TCHAR* MessageKey);
	void TickLoading(float DeltaTime);
	bool IsLoading(MmoScreen::EScreen Destination) const { return Transition.To(Destination); }

	/**
	 * 월드의 창을 열고 닫는다(HUD의 버튼과 단축키: 가방, 캐릭터, 스킬, 지도, 퀘스트, 파티). 열려 있으면 닫고, 아니면 OpenInWorld와 같다.
	 * 가방을 닫을 때는 아이템 상세 창도 닫는다.
	 */
	void Toggle(MmoScreen::EScreen Screen);

	/** 월드의 창을 연다(NPC에게 말해 여는 상점, 제작, 퀘스트). 게임 중이고(HUD가 떠 있음) 죽어 있지 않을 때만 연다. */
	void OpenInWorld(MmoScreen::EScreen Screen);

	/** 인벤토리 칸(bEquipment면 입은 장비의 칸. 34)의 아이템 상세 창을 연다(32). */
	void ShowItemDetail(uint32 Slot, bool bEquipment = false);

	/** 강화 주문서(그 아이템 번호)로 강화 창을 연다(35). */
	void ShowEnchant(uint32 ScrollItemId);

	/** HUD의 채팅창 입력에 초점을 준다(PC의 Enter. 41). 죽은 동안에도 준다(서버가 받음). HUD가 없으면 아무것도 하지 않는다. */
	void FocusChat();

	/** 언어가 바뀌면 키로 채운 버튼과 글 상자(이 월드의 것)를 다시 채운다(74). */
	void RefreshTexts();

	/** 시연 표시(프레임, 보이는 캐릭터 수, 지연. 30)를 켰다. 설정 창의 줄로 바꾸고, 기기에 남기지 않는다(앱을 다시 켜면 꺼짐). */
	bool IsStatsShown() const { return bShowStats; }
	void SetStatsShown(bool bShown) { bShowStats = bShown; }

	/** 알림 층에 잠깐 글을 띄운다. */
	void ShowNotice(const FText& Message, EMmoNoticeTone Tone = EMmoNoticeTone::Info);

	/** 얻은 아이템·골드·경험치(ItemId 0)를 그림과 함께 한 줄로 띄운다(UMmoNoticeWidget::ShowGain). */
	void ShowGain(uint32 ItemId, int64 Amount);

	/** 개발용: -MmoOpen, -MmoTour, 콘솔의 Mmo.Open이 적은 이름의 화면을 연다. */
	void OpenNamed(const FString& Screen);

	/** 화면 가운데 위에 큰 글을 잠깐 띄운다. */
	void ShowBanner(const FText& Title, const FText& Detail, EMmoNoticeTone Tone = EMmoNoticeTone::Info);

	/** 예·아니요를 묻는 팝업. 예를 누르면 OnYes를, 아니요를 누르면 OnNo(있으면)를 부른다. 버튼 글은 Strings의 키로 바꿀 수 있다(파티 초대의 수락·거절. 42). */
	int32 Confirm(const FText& Message, TFunction<void()> OnYes, TFunction<void()> OnNo = nullptr, const TCHAR* YesKey = TEXT("common.yes"), const TCHAR* NoKey = TEXT("common.no"));

	/** 1부터 Max까지의 수를 고르는 팝업(떨어뜨리기, 상점, 창고). 확인을 누르면 고른 수로 OnChosen을 부른다. */
	void Quantity(const FText& Title, int32 Max, TFunction<void(int32)> OnChosen, uint32 UnitPrice = 0);

	/** 확인을 받은 뒤 로그아웃한다(설정 창의 버튼). */
	void LogOut();

	/** 월드를 떠나 캐릭터 선택으로 돌아간다(설정 창의 버튼). 연결은 그대로다. */
	void ReturnToCharacterSelect();

	/** 확인 팝업을 거쳐 캐릭터 선택으로 돌아간다(설정 창. 77). */
	void ConfirmCharacterSelect();

	/**
	 * 화면에 필요한 텍스처와 메시가 다 올라왔는지 5ms까지 기다려 본다. 화면을 가린 동안 매 프레임 부른다.
	 * IStreamingManager의 StreamAllResources는 읽던 소리까지 취소한다. 취소된 소리는 끝까지 나지 않고, 에디터 빌드는 종료하다 죽는다.
	 */
	static bool TexturesStreamed();

	/** 확인 팝업을 거쳐 게임을 끝낸다(설정 창의 게임 종료. 77). 월드 안이면 로그아웃을 마친 뒤 끝낸다. */
	void QuitGame();

	/** 조작 안내(94)를 띄운다: PC는 키 표에서 채운 키, 터치 기기는 조이스틱과 버튼의 설명. 닫으면 이 캐릭터를 본 것으로 기기에 남긴다. */
	void ShowGuide();

private:
	/** 화면 관리자가 뿌리 위젯을 만들었다: 로그인 화면을 연다. */
	void HandleRootCreated();

	/** 프레임의 뷰모델 갱신이 끝났다: HUD가 떠 있으면 초대의 만료를 보고 알릴 일을 띄운다. */
	void HandleRefreshed();
	void HandleInputMode();
	/** 화면의 위젯을 처음 만들었다: HUD면 이름표 층에 피할 자리를 알린다. */
	void HandleScreenCreated(UiCore::FScreenId Screen, UUserWidget& Widget);
	void HandleScreenShown(UiCore::FScreenId Screen);
	void HandleScreenClosed(UiCore::FScreenId Screen);
	void HandleScreenMissing(UiCore::FScreenId Screen);

	/** 뒤로 가기: 확인 창은 답 없이 내리고, 닫을 창이 없으면 대상을 풀거나 설정을 연다. 그 밖의 창은 화면 관리자가 닫는다(false). */
	bool HandleBack(std::optional<UiCore::FScreenId> Target);

	/** 그때 닫을 화면을 모두 닫는다(내가 죽음, 캐릭터 선택으로, 끊김). 월드를 떠나면 미리 불러온 것도 놓고, 뒤에 선 물음도 버린다. */
	void CloseFor(MmoScreen::ELeave Leave);

	void EndLoading();

	/** 모델에 쌓인 알릴 일(실패한 요청의 이유, 얻은 것, 보스의 등장, 배운 스킬 등)을 꺼내 알림 층에 띄운다. HUD가 떠 있는 동안 프레임마다 부른다. */
	void ShowEvents();

	/** 받은 파티 초대의 만료를 보고, 만료됐으면 초대 팝업을 닫는다(42). */
	void UpdateInvite();

	void PreloadWorldAssets();

	/** 개발용 명령줄 옵션으로 화면을 열고 찍는다(MmoUiDev.cpp). */
	void OpenFromCommandLine();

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
	TObjectPtr<UUiScreenManager> Ui;

	UPROPERTY()
	TObjectPtr<UMmoLoadingScreen> Loading;
	MmoScreen::FScreenTransition Transition;

	/** 월드에 들어가는 로딩에서 화면에 필요한 텍스처가 다 올라왔는가. */
	bool bFieldStreamed = false;

	UPROPERTY()
	TObjectPtr<UMmoNoticeWidget> Notice;

	/** 알림 위젯을 (처음이면 불러와) 넘겨준다. */
	void WithNotice(TFunction<void(UMmoNoticeWidget&)> Use);

	/** 이름표와 피해 숫자의 층. HUD와 알림이 생기면 그 자리를 피하도록 알린다. */
	UPROPERTY()
	TObjectPtr<UMmoNameTagLayer> NameTags;

	/**
	 * 월드의 창과 팝업의 위젯 클래스, 아이콘 그림을 입장할 때 미리 불러온 핸들(112). 월드에 있는 동안 잡아 둔다.
	 * 미리 불러오지 않으면 창을 처음 여는 프레임에 그 패키지를 읽고(게임 스레드 +2.9 ms) 칸의 아이콘을 동기로 읽는다(+0.6 ms).
	 */
	TSharedPtr<FStreamableHandle> WorldAssets;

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
