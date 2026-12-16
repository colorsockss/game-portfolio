#pragma once

#include "CoreMinimal.h"
#include "UI/MmoScreenWidget.h"

#include "MmoInventoryWidget.generated.h"

class UMmoInventoryViewModel;

class UMmoButtonWidget;
class UTileView;

/**
 * 인벤토리 창(WBP_Inventory의 기반, 32). 칸들은 보이는 줄만 만드는 목록 위젯(UTileView)이 WBP_ItemSlot으로 그리고, 항목은 뷰모델
 * (UMmoInventoryViewModel)의 칸 뷰모델이다. 골드의 글은 바인딩이 채운다. 칸을 누르면 아이템 상세 창을 연다.
 * HUD의 가방 버튼과 I 키로 열고 닫는다. 칸을 옮기거나 정렬하는 조작은 없다(범위 밖). 장비 쪽은 34가 더한다.
 */
UCLASS(Abstract)
class UMmoInventoryWidget : public UMmoScreenWidget
{
	GENERATED_BODY()

public:
	/** 뷰모델의 필드를 이 화면의 위젯에 묶는다(MMO_BIND: 지금 값을 넣고, 필드가 알릴 때마다 세터가 불림). 다시 부르면 다시 묶는다. */
	void Bind(UMmoInventoryViewModel& Model);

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
