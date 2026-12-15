#pragma once

#include "CoreMinimal.h"
#include "UI/ViewModels/MmoViewModel.h"

#include "MmoInventoryViewModel.generated.h"

class UMmoItemSlotViewModel;

/**
 * 인벤토리 창(32)의 뷰모델: 칸마다의 뷰모델(인벤토리의 칸 수만큼, 입은 장비 여섯 칸. 34)과 골드의 글.
 * 인벤토리가 바뀌면 모든 칸을 다시 읽지만, 아이템과 수가 그대로인 칸은 알리지 않으므로 바뀐 칸만 다시 그려진다.
 */
UCLASS()
class PORTFOLIOMMO_API UMmoInventoryViewModel : public UMmoViewModel
{
	GENERATED_BODY()

public:
	virtual void Refresh(UMmoSession& Session) override;

	/** 인벤토리의 칸(칸 번호의 차례). 목록 위젯의 항목이다. */
	const TArray<TObjectPtr<UMmoItemSlotViewModel>>& GetSlots() const { return Slots; }

	/** 입은 장비의 칸(장비 칸 번호의 차례). */
	const TArray<TObjectPtr<UMmoItemSlotViewModel>>& GetWorn() const { return Worn; }

private:
	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	FText GoldText;

	UPROPERTY()
	TArray<TObjectPtr<UMmoItemSlotViewModel>> Slots;

	UPROPERTY()
	TArray<TObjectPtr<UMmoItemSlotViewModel>> Worn;

	/** 마지막으로 옮긴 인벤토리의 판과 언어. */
	uint32 ShownVersion = MAX_uint32;
	uint32 ShownLanguage = MAX_uint32;
};
