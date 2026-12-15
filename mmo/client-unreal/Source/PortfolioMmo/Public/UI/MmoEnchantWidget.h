#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"

#include "MmoEnchantWidget.generated.h"

class UMmoButtonWidget;
class UTileView;

/**
 * 강화 창(WBP_Enchant의 기반, 35). 강화 주문서의 상세 창에서 연다(UMmoUiManager::ShowEnchant). 대상 목록, 고른 대상의 글, 결과, 강화하기 버튼의 상태는
 * 뷰모델(UMmoEnchantViewModel)에 묶여 있다. 목록의 항목도 바인딩이 넣는다(대상의 수가 바뀔 때만).
 */
UCLASS(Abstract)
class UMmoEnchantWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeOnInitialized() override;

private:
	UFUNCTION()
	void HandleGoClicked();

	UFUNCTION()
	void HandleCloseClicked();

	void HandleTargetClicked(UObject* Item);

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UTileView> Targets;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UMmoButtonWidget> GoButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMmoButtonWidget> CloseButton;
};
