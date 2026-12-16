#pragma once

#include "CoreMinimal.h"
#include "UI/MmoScreenWidget.h"

#include "MmoShopWidget.generated.h"

class UMmoShopViewModel;

class UMmoButtonWidget;
class UTileView;

/**
 * 상점 창(WBP_Shop의 기반, 37). 상점 NPC에게 말하면 열린다. 사기 목록과 내 인벤토리의 칸을 32의 아이템 칸으로 보이고, 고른 것의 이름과 값, 내 골드,
 * 사기·팔기 버튼의 상태는 뷰모델(UMmoShopViewModel)에 묶여 있다. 팔 칸은 가방 창과 같은 칸(UMmoInventoryViewModel)이다.
 */
UCLASS(Abstract)
class UMmoShopWidget : public UMmoScreenWidget
{
	GENERATED_BODY()

public:
	/** 뷰모델의 필드를 이 화면의 위젯에 묶는다(MMO_BIND: 지금 값을 넣고, 필드가 알릴 때마다 세터가 불림). 다시 부르면 다시 묶는다. */
	void Bind(UMmoShopViewModel& Model);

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
