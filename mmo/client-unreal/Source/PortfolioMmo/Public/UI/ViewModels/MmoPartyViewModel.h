#pragma once

#include "CoreMinimal.h"
#include "Components/SlateWrapperTypes.h"
#include "Styling/SlateBrush.h"
#include "UI/ViewModels/MmoViewModel.h"

#include "MmoPartyViewModel.generated.h"

/** 파티원 칸 하나(42): 이름과 체력 비율. 파티원이 없는 칸은 감춘다. 값은 UMmoPartyViewModel이 넣는다. */
UCLASS()
class PORTFOLIOMMO_API UMmoPartyMemberViewModel : public UMmoViewModel
{
	GENERATED_BODY()

public:
	/** Id가 0이면 빈 칸이다. */
	void Set(uint32 Id, const FText& InName, float Hp, UTexture2D* Face);

	/** 이 파티원을 대상으로 삼는다. 시야 안일 때만 된다(회복과 강화를 쓰기 쉽게). */
	void Target();

public:
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	ESlateVisibility Visibility = ESlateVisibility::Collapsed;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText Name;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	float HpPercent = 1.0f;

	/** 직업의 초상. */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FSlateBrush Portrait;

private:

	uint32 EntityId = 0;
};

/** 파티 창의 줄 하나(42): 이름(파티장 표시), 레벨과 직업, 체력과, 파티장에게만 보이는 내보내기 버튼(나 말고). 값은 UMmoPartyViewModel이 넣는다. */
UCLASS()
class PORTFOLIOMMO_API UMmoPartyRowViewModel : public UMmoViewModel
{
	GENERATED_BODY()

public:
	/** Id가 0이면 빈 줄이다. */
	void Set(uint32 Id, const FText& InName, const FText& InDetail, float Hp, const FText& InHpText, ESlateVisibility InKick);

	/** 이 파티원을 내보낸다. */
	void Kick();

public:
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	ESlateVisibility Visibility = ESlateVisibility::Collapsed;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText Name;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	ESlateVisibility KickVisibility = ESlateVisibility::Collapsed;

	/** "Lv 12 · 기사". 레벨은 1초마다 오는 PartyMemberVitals의 것이라 받기 전에는 직업만이다. */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText Detail;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	float HpPercent = 1.0f;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText HpText;

private:

	uint32 EntityId = 0;
};

/**
 * 내 파티(42). HUD의 칸: 나를 뺀 파티원을 들어온 차례로(MmoScreen::OtherMembers. 칸의 수는 packets.proto의 CONSTANT_MAX_PARTY_SIZE - 1).
 * 파티 창의 줄: 나를 포함한 모든 파티원(줄의 수는 CONSTANT_MAX_PARTY_SIZE), 파티가 없다는 글, 떠나기 버튼.
 */
UCLASS()
class PORTFOLIOMMO_API UMmoPartyViewModel : public UMmoViewModel
{
	GENERATED_BODY()

public:
	virtual void Refresh(UMmoSession& InSession) override;

	const TArray<TObjectPtr<UMmoPartyMemberViewModel>>& GetCells() const { return Cells; }
	const TArray<TObjectPtr<UMmoPartyRowViewModel>>& GetRows() const { return Rows; }

	void Leave();

public:
	/** 파티가 없으면 "파티가 없습니다"를 보인다. */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	ESlateVisibility EmptyVisibility = ESlateVisibility::Collapsed;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	ESlateVisibility LeaveVisibility = ESlateVisibility::Collapsed;

private:

	UPROPERTY()
	TArray<TObjectPtr<UMmoPartyMemberViewModel>> Cells;

	UPROPERTY()
	TArray<TObjectPtr<UMmoPartyRowViewModel>> Rows;

	uint64 ShownRevision = MAX_uint64;
	uint32 ShownLanguage = MAX_uint32;
};
