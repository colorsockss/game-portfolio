#pragma once

#include "CoreMinimal.h"
#include "UI/MmoScreenWidget.h"

#include "MmoEnchantWidget.generated.h"

class UMmoButtonWidget;
class UMmoEnchantViewModel;
class UTileView;

/**
 * 강화 화면(WBP_Enchant의 기반, 35). 강화 주문서의 상세 창에서 연다(UMmoUiManager::ShowEnchant). 오른쪽에서 장비를 고르고 왼쪽에서 목표를 정해 강화하며,
 * 가운데에는 월드가 보인다. 보이는 값은 모두 뷰모델(UMmoEnchantViewModel)에 묶여 있다. 화면을 닫으면 이어서 하던 강화를 멈춘다.
 */
UCLASS(Abstract)
class UMmoEnchantWidget : public UMmoScreenWidget
{
	GENERATED_BODY()

public:
	/** 뷰모델의 필드를 이 화면의 위젯에 묶는다(MMO_BIND: 지금 값을 넣고, 필드가 알릴 때마다 세터가 불림). 다시 부르면 다시 묶는다. */
	void Bind(UMmoEnchantViewModel& Model);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeDestruct() override;

private:
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTileView> Targets;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMmoButtonWidget> GoButton;
};
