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

public:
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	float HpPercent = 1.0f;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText HpText;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	float MpPercent = 1.0f;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText MpText;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	float ExpPercent = 0.0f;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText ExpText;

	/** 내 레벨. */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText Level;

	/** 내 직업의 초상. */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FSlateBrush Portrait;

private:

	uint32 ShownClass = 0;
	/** 마지막으로 보인 (지금 값, 최대값)과 경험치의 천분율. 처음에는 어떤 값과도 다르게 둔다. */
	uint64 ShownHp = MAX_uint64;
	uint64 ShownMp = MAX_uint64;
	uint32 ShownExp = MAX_uint32;
	uint32 ShownLevel = MAX_uint32;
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
	uint32 VisibleTarget() const { return TargetVisibility == ESlateVisibility::SelfHitTestInvisible ? ShownTarget : 0; }
	uint32 VisibleBoss() const { return BossVisibility == ESlateVisibility::HitTestInvisible ? ShownBoss : 0; }

public:
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	ESlateVisibility TargetVisibility = ESlateVisibility::Collapsed;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText TargetName;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	float TargetHpPercent = 1.0f;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText TargetHpText;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	ESlateVisibility WhisperVisibility = ESlateVisibility::Collapsed;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	ESlateVisibility InviteVisibility = ESlateVisibility::Collapsed;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	ESlateVisibility BossVisibility = ESlateVisibility::Collapsed;

	/** 골드. 대상이나 보스의 바가 그 자리를 쓰는 동안 감춘다. */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	ESlateVisibility PurseVisibility = ESlateVisibility::HitTestInvisible;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText BossName;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	float BossHpPercent = 1.0f;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText BossHpText;

private:

	uint32 ShownTarget = MAX_uint32;
	uint32 ShownTargetLevel = 0;
	uint64 ShownTargetHp = MAX_uint64;
	uint32 ShownBoss = MAX_uint32;
	uint64 ShownBossHp = MAX_uint64;
	uint32 ShownLanguage = MAX_uint32;
};

/** 퀵슬롯 한 칸(36): 스킬이나 물약의 그림, 라벨(그림이 없으면 이름의 첫 글자, 물약은 가진 수), 쿨다운 가림(남은 비율)과 남은 초, 마나 모자람. 값은 UMmoQuickslotsViewModel이 넣는다. */
UCLASS()
class PORTFOLIOMMO_API UMmoQuickslotViewModel : public UMmoViewModel
{
	GENERATED_BODY()

public:
	void Set(UTexture2D* InIcon, const FText& InLabel);
	void SetCooldown(float Remaining, uint32 CooldownMs);
	void SetShortOfMana(bool bShort);

public:
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	TObjectPtr<UTexture2D> Icon;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText Label;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	float Cooldown = 0.0f;

	/** 쿨다운의 남은 초(올림). 끝났으면 빈 글이다. */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText CooldownText;

	/** 마나가 모자라 쓸 수 없는 스킬의 푸른 가림. */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	ESlateVisibility ShortVisibility = ESlateVisibility::Collapsed;

private:
	int32 ShownSeconds = 0;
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

public:
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	ESlateVisibility Visibility = ESlateVisibility::Collapsed;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FSlateBrush Icon;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText Time;

private:

	UPROPERTY()
	TObjectPtr<UTexture2D> ShownTexture;

	int32 ShownSeconds = -1;
};

/**
 * HUD의 걸린 효과: 그림이 있는 효과는 아이콘 칸에 그림과 남은 초로, 그림이 없거나 칸이 모자란 효과와 전투 상태·선공 표시(44)는
 * 글 줄에 남은 시간과 함께 보인다. 내 소환수(95)는 이름과 체력, 남은 초를 체력 바로 따로 보인다.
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

public:
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText Text;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	ESlateVisibility SummonVisibility = ESlateVisibility::Collapsed;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	float SummonHpPercent = 0.0f;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText SummonText;

private:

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

public:
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	ESlateVisibility Visibility = ESlateVisibility::Collapsed;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	float Percent = 0.0f;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText Label;

private:

	/** 보인 진행의 천분율과 (종류, 번호). */
	uint32 ShownPermille = MAX_uint32;
	uint64 ShownWork = MAX_uint64;
	uint32 ShownLanguage = MAX_uint32;
};

/**
 * HUD의 나머지 상태: 내 캐릭터가 있는 구역(이름, 권장 레벨, 안전 지대), 켜진 자동 사냥(40)과 강제 공격(44), 상호작용할 것이 곁에 있는지,
 * 구석의 프레임(0.5초마다. 시연 표시를 켜면 보이는 캐릭터 수와 지연도).
 */
UCLASS()
class PORTFOLIOMMO_API UMmoHudViewModel : public UMmoViewModel
{
	GENERATED_BODY()

public:
	virtual void Refresh(UMmoSession& InSession) override;

public:
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText Zone;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	ESlateVisibility SafeZoneVisibility = ESlateVisibility::Collapsed;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	bool bAutoHunt = false;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	bool bForceAttack = false;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	bool bCanInteract = false;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText Stats;

	/** 가진 골드. */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText Gold;

	/** 가방이 찬 비율(%). 거의 차면 붉다. */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText BagFill;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FSlateColor BagFillColor;

private:

	uint32 ShownBag = MAX_uint32;
	uint32 ShownZone = MAX_uint32;
	uint32 ShownLanguage = MAX_uint32;

	/** 프레임을 고르게 보이려고 모은 시간과 프레임 수. */
	float StatsSeconds = 0.0f;
	int32 StatsFrames = 0;
};
