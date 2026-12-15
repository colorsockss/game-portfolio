#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"

#include "MmoShopWidget.generated.h"

class UMmoButtonWidget;
class UTileView;

/**
 * 상점 창(WBP_Shop의 기반, 37). 상점 NPC에게 말하면 열린다. 사기 목록과 내 인벤토리의 칸을 32의 아이템 칸으로 보이고, 고른 것의 이름과 값, 내 골드,
 * 사기·팔기 버튼의 상태는 뷰모델(UMmoShopViewModel)에 묶여 있다. 팔 칸은 가방 창과 같은 칸(UMmoInventoryViewModel)이다.
 */
UCLASS(Abstract)
class UMmoShopWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;

private:
	void HandleBuyClicked(UObject* Item);
	void HandleSellClicked(UObject* Item);

	UFUNCTION()
	void HandleActClicked();

	UFUNCTION()
	void HandleCloseClicked();

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTileView> BuyGrid;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTileView> SellGrid;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UMmoButtonWidget> ActButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMmoButtonWidget> CloseButton;
};
