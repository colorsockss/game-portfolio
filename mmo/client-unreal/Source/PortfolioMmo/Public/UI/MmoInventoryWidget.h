#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"

#include "MmoInventoryWidget.generated.h"

class UMmoButtonWidget;
class UTileView;

/**
 * 인벤토리 창(WBP_Inventory의 기반, 32). 칸들은 보이는 줄만 만드는 목록 위젯(UTileView)이 WBP_ItemSlot으로 그리고, 항목은 뷰모델
 * (UMmoInventoryViewModel)의 칸 뷰모델이다. 골드의 글은 바인딩이 채운다. 칸을 누르면 아이템 상세 창을 연다.
 * HUD의 가방 버튼과 I 키로 열고 닫는다. 칸을 옮기거나 정렬하는 조작은 없다(범위 밖). 장비 쪽은 34가 더한다.
 */
UCLASS(Abstract)
class UMmoInventoryWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeOnInitialized() override;

private:
	UFUNCTION()
	void HandleCloseClicked();

	void HandleItemClicked(UObject* Item);

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTileView> Grid;

	/** 입은 장비 여섯 칸(34). */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTileView> EquipGrid;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMmoButtonWidget> CloseButton;
};
