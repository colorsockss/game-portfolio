#pragma once

#include "CoreMinimal.h"
#include "Components/SlateWrapperTypes.h"
#include "Styling/SlateBrush.h"
#include "UI/ViewModels/MmoViewModel.h"

#include "MmoHudViewModels.generated.h"

class UMmoIcons;
class UTexture2D;

/** HUD의 내 체력·마나 바(지금/최대)와 경험치 바(31. 글은 비율, 최대 레벨이면 MAX). */
UCLASS()
class PORTFOLIOMMO_API UMmoVitalsViewModel : public UMmoViewModel
{
	GENERATED_BODY()

public:
	virtual void Refresh(UMmoSession& InSession) override;

private:
	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	float HpPercent = 1.0f;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	FText HpText;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	float MpPercent = 1.0f;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	FText MpText;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	float ExpPercent = 0.0f;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	FText ExpText;

	/** 마지막으로 보인 (지금 값, 최대값)과 경험치의 천분율. 처음에는 어떤 값과도 다르게 둔다. */
	uint64 ShownHp = MAX_uint64;
	uint64 ShownMp = MAX_uint64;
	uint32 ShownExp = MAX_uint32;
	uint32 ShownLanguage = MAX_uint32;
};

/**
 * HUD의 위 가운데: 내 대상의 칸(이름과 레벨, 체력, 다른 플레이어면 귓속말·파티 초대 버튼)과 시야 안의 보스의 체력 바(43).
 * 무엇을 보일지는 MmoScreen::HudTargets가 정한다(보스 바가 보이는 보스는 대상 칸에 다시 보이지 않음).
 */
UCLASS()
class PORTFOLIOMMO_API UMmoTargetViewModel : public UMmoViewModel
{
	GENERATED_BODY()

public:
	virtual void Refresh(UMmoSession& InSession) override;

	/** 대상 칸의 플레이어를 파티에 초대한다(42). */
	void Invite();

	/** 대상 칸의 개체의 이름(귓속말을 걸 이름. 41). 대상이 사라졌으면 빈 글. */
	FString WhisperName() const;

private:
	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	ESlateVisibility TargetVisibility = ESlateVisibility::Collapsed;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	FText TargetName;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	float TargetHpPercent = 1.0f;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	FText TargetHpText;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	ESlateVisibility WhisperVisibility = ESlateVisibility::Collapsed;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	ESlateVisibility InviteVisibility = ESlateVisibility::Collapsed;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	ESlateVisibility BossVisibility = ESlateVisibility::Collapsed;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	FText BossName;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	float BossHpPercent = 1.0f;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	FText BossHpText;

	uint32 ShownTarget = MAX_uint32;
	uint64 ShownTargetHp = MAX_uint64;
	uint32 ShownBoss = MAX_uint32;
	uint64 ShownBossHp = MAX_uint64;
	uint32 ShownLanguage = MAX_uint32;
};

/** 퀵슬롯 한 칸(36): 스킬이나 물약의 그림, 라벨(그림이 없으면 이름의 첫 글자, 물약은 가진 수), 쿨다운 가림(남은 비율). 값은 UMmoQuickslotsViewModel이 넣는다. */
UCLASS()
class PORTFOLIOMMO_API UMmoQuickslotViewModel : public UMmoViewModel
{
	GENERATED_BODY()

public:
	void Set(UTexture2D* InIcon, const FText& InLabel);
	void SetCooldown(float Remaining);

private:
	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UTexture2D> Icon;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	FText Label;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	float Cooldown = 0.0f;
};

/** HUD의 퀵슬롯 줄: 서버의 퀵슬롯 배치(36)를 칸의 뷰모델에 넣는다. 칸의 수는 packets.proto의 CONSTANT_QUICKSLOT_COUNT. */
UCLASS()
class PORTFOLIOMMO_API UMmoQuickslotsViewModel : public UMmoViewModel
{
	GENERATED_BODY()

public:
	virtual void Refresh(UMmoSession& InSession) override;

	const TArray<TObjectPtr<UMmoQuickslotViewModel>>& GetCells() const { return Cells; }

private:
	UPROPERTY()
	TArray<TObjectPtr<UMmoQuickslotViewModel>> Cells;

	/** 아이콘 표(73). 처음 채울 때 읽는다. */
	UPROPERTY()
	TObjectPtr<UMmoIcons> Icons;

	/** 칸마다 보인 것(종류 << 56 | 번호 << 24 | 물약의 가진 수). 처음에는 어떤 것과도 다르게 둔다. */
	TArray<uint64> Shown;
	uint32 ShownLanguage = MAX_uint32;
};

/** 걸린 효과의 아이콘 칸 하나(100): 그림과 남은 초. 값은 UMmoEffectsViewModel이 넣는다. */
UCLASS()
class PORTFOLIOMMO_API UMmoEffectViewModel : public UMmoViewModel
{
	GENERATED_BODY()

public:
	/** 그림이 없으면 칸을 감춘다. */
	void Set(UTexture2D* Texture, int32 Seconds);

private:
	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	ESlateVisibility Visibility = ESlateVisibility::Collapsed;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	FSlateBrush Icon;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	FText Time;

	UPROPERTY()
	TObjectPtr<UTexture2D> ShownTexture;

	int32 ShownSeconds = -1;
};

/**
 * HUD의 걸린 효과: 그림이 있는 효과는 아이콘 칸에 그림과 남은 초로, 그림이 없거나 칸이 모자란 효과와 전투 상태·내 소환수(95)·선공 표시(44)는
 * 글 줄에 남은 시간과 함께 보인다.
 */
UCLASS()
class PORTFOLIOMMO_API UMmoEffectsViewModel : public UMmoViewModel
{
	GENERATED_BODY()

public:
	/** 아이콘 칸의 수. 생성기가 이만큼 Effect<n>(그림 Effect<n>Icon, 남은 초 Effect<n>Time)을 둔다. 넘치는 효과는 글 줄에 쓴다. */
	static constexpr int32 CellCount = 6;

	virtual void Refresh(UMmoSession& InSession) override;

	const TArray<TObjectPtr<UMmoEffectViewModel>>& GetCells() const { return Cells; }

private:
	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	FText Text;

	UPROPERTY()
	TArray<TObjectPtr<UMmoEffectViewModel>> Cells;

	UPROPERTY()
	TObjectPtr<UMmoIcons> Icons;
};

/** HUD의 내 진행 바: 시전·귀환·채집(47)·제작(48)의 이름과 진행 비율. 진행 중일 때만 보인다. */
UCLASS()
class PORTFOLIOMMO_API UMmoProgressViewModel : public UMmoViewModel
{
	GENERATED_BODY()

public:
	virtual void Refresh(UMmoSession& InSession) override;

private:
	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	ESlateVisibility Visibility = ESlateVisibility::Collapsed;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	float Percent = 0.0f;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	FText Label;

	/** 보인 진행의 천분율과 (종류, 번호). */
	uint32 ShownPermille = MAX_uint32;
	uint64 ShownWork = MAX_uint64;
	uint32 ShownLanguage = MAX_uint32;
};

/**
 * HUD의 나머지 상태: 내 캐릭터가 있는 구역(이름, 권장 레벨, 안전 지대), 켜진 자동 사냥(40)과 강제 공격(44), 상호작용할 것이 곁에 있는지,
 * 시연 표시(프레임, 보이는 캐릭터 수, 지연. 0.5초마다).
 */
UCLASS()
class PORTFOLIOMMO_API UMmoHudViewModel : public UMmoViewModel
{
	GENERATED_BODY()

public:
	virtual void Refresh(UMmoSession& InSession) override;

private:
	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	FText Zone;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	ESlateVisibility SafeZoneVisibility = ESlateVisibility::Collapsed;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	bool bAutoHunt = false;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	bool bForceAttack = false;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	bool bCanInteract = false;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	ESlateVisibility StatsVisibility = ESlateVisibility::Collapsed;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	FText Stats;

	uint32 ShownZone = MAX_uint32;
	uint32 ShownLanguage = MAX_uint32;

	/** 시연 표시: 프레임을 고르게 보이려고 모은 시간과 프레임 수. */
	float StatsSeconds = 0.0f;
	int32 StatsFrames = 0;
};
