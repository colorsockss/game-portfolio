#pragma once

#include "CoreMinimal.h"
#include "UiScreenWidget.h"
#include "Screen/OverheadVitals.h"

#include "MmoHudWidget.generated.h"

class UMmoEffectViewModel;
class UMmoEffectsViewModel;
class UMmoHudViewModel;
class UMmoPartyMemberViewModel;
class UMmoProgressViewModel;
class UMmoQuestViewModel;
class UMmoQuickslotViewModel;
class UMmoTargetViewModel;
class UMmoVitalsViewModel;

class UTexture2D;

class UBorder;

class UCanvasPanel;

class UImage;

class UButton;

class UMmoButtonWidget;
class UMmoChatWidget;
class UMmoIcons;
class UMmoJoystickWidget;
class UProgressBar;
class UMmoHudTrim;
class UTextBlock;

namespace MmoWorld
{
	struct FGrowthEvent;
}

/**
 * 게임 중의 HUD(WBP_Hud의 기반). 그리는 값(체력·마나·경험치, 대상과 보스, 퀵슬롯, 걸린 효과, 진행 바, 파티원 칸, 퀘스트 줄, 구역, 시연 표시)은
 * 뷰모델(UI/ViewModels/의 MmoHudViewModels, MmoPartyViewModel, MmoQuestViewModel)의 필드에 묶여 있고(생성기의 바인딩), 이 클래스는 뷰모델을
 * 자리에 넣고 버튼을 명령에 잇는다. 미니맵(76)과 피격 후 체력 잔상을 갱신한다. 터치 기기의 가상 조이스틱과 채팅창(41)도 여기 있다.
 */
UCLASS(Abstract)
class UMmoHudWidget : public UUiScreenWidget
{
	GENERATED_BODY()

public:
	/** 뷰모델의 필드를 이 화면의 위젯에 묶는다(UI_BIND: 지금 값을 넣고, 필드가 알릴 때마다 세터가 불림). 다시 부르면 다시 묶는다. */
	void Bind(UMmoVitalsViewModel& Model);
	void Bind(UMmoTargetViewModel& Model);
	uint32 DisplayedTarget() const;
	uint32 DisplayedBoss() const;
	void Bind(UMmoEffectsViewModel& Model);
	void Bind(UMmoEffectViewModel& Model, int32 Index);
	void Bind(UMmoProgressViewModel& Model);
	void Bind(UMmoPartyMemberViewModel& Model, int32 Index);
	void Bind(UMmoQuickslotViewModel& Model, int32 Index);
	void Bind(UMmoQuestViewModel& Model);
	void Bind(UMmoHudViewModel& Model);

	/** 퀵슬롯의 칸 수(packets.proto의 CONSTANT_QUICKSLOT_COUNT). 위젯 생성기가 칸을 이만큼 만든다. */
	static PORTFOLIOMMO_API int32 QuickslotCount();

	/** 파티원 칸의 수(나를 뺀 최대 인원). 위젯 생성기가 칸을 이만큼 만든다. */
	static PORTFOLIOMMO_API int32 PartySlotCount();

	/** 미니맵 그림의 한 변(픽셀)과 보이는 둘레(m). */
	static constexpr float MinimapSize = 180.0f;
	static constexpr double MinimapMeters = 60.0;

	/** 터치 기기에서 위 가운데 칸(대상, 보스)의 양옆 여백. 1.5배로 키운 메뉴 줄의 폭을 비운다. */
	static constexpr float TouchGuard = 570.0f;

	/** 채팅창(41). PC의 Enter가 화면 흐름(UMmoUiFlow)을 거쳐 초점을 준다. */
	UMmoChatWidget* Chat() const { return ChatBox; }

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	TWeakObjectPtr<UMmoTargetViewModel> Targets;
	TWeakObjectPtr<UProgressBar> BossWound;
	MmoScreen::FOverheadVitals BossBars;
	uint32 PreviousBoss = 0;

	UFUNCTION()
	void HandleInteractClicked();

	UFUNCTION()
	void HandleSettingsClicked();

	UFUNCTION()
	void HandleAttackClicked();

	UFUNCTION()
	void HandleTargetClicked();

	UFUNCTION()
	void HandleMinimapClicked();

	UFUNCTION()
	void HandleQuestLineClicked();

	/** 얻은 경험치와 내 레벨 업을 알림 층에 띄운다(31). */
	void HandleGrowthEvent(const MmoWorld::FGrowthEvent& Event);

	/** 미니맵을 0.2초마다 옮긴다. */
	void ShowMinimap(double Now);

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMmoJoystickWidget> Joystick;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMmoChatWidget> ChatBox;

	/** 대상이 다른 플레이어면 보이는 귓속말 버튼(41). 누르면 채팅창을 그 이름의 귓속말로 연다. */
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UMmoButtonWidget> WhisperButton;

	/** 대상이 다른 플레이어이고 내가 초대할 수 있으면 보이는 파티 초대 버튼(42). */
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UMmoButtonWidget> PartyInviteButton;

	/** 파티 창을 여는 버튼(42). 파티가 없어도 보인다. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMmoButtonWidget> PartyButton;

	/** 미니맵(76): 내 자리를 가운데에 둔 둘레 60 m. 화면과 같은 방향으로 돌고 내 방향은 화살표가 돈다. 누르면 전체 지도를 연다. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> MinimapButton;

	/** 받은 퀘스트의 진행(50). 누르면 목표나 퀘스트 NPC에게 걸어간다. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> QuestLineButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> MinimapImage;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UCanvasPanel> MinimapDots;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMmoHudTrim> MinimapArrow;

	UPROPERTY()
	TObjectPtr<UTextBlock> MinimapNorth;

	UPROPERTY()
	TObjectPtr<UTexture2D> MinimapTexture;

	UPROPERTY()
	TArray<TObjectPtr<UBorder>> MinimapDotPool;

	double NextMinimap = 0;

	/** 자동 사냥(40). PC와 터치 기기 모두 보이고 켜져 있으면 고른 상태다. */
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UMmoButtonWidget> AutoButton;

	/** 터치 기기에서만 보이는 버튼(공용 버튼의 bTouchOnly). */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMmoButtonWidget> AttackButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMmoButtonWidget> TargetButton;

	/** 강제 공격을 켜고 끈다(44). 켜져 있으면 고른 상태다. */
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UMmoButtonWidget> ForceButton;

	/** 상호작용할 것(줍기, 채집, 말하기)이 곁에 있을 때만 누를 수 있다. */
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UMmoButtonWidget> InteractButton;

	/** 메뉴 버튼(PC와 터치 기기 모두 보임). */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMmoButtonWidget> BagButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMmoButtonWidget> CharacterButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMmoButtonWidget> SkillsButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMmoButtonWidget> QuestButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMmoButtonWidget> SettingsButton;

	FDelegateHandle GrowthHandle;
};
