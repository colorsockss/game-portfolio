#pragma once

#include "CoreMinimal.h"
#include "UI/MmoScreenWidget.h"

#include "MmoEnchantWidget.generated.h"

class UMmoEnchantViewModel;

class UMmoButtonWidget;
class UTileView;

/**
 * 강화 창(WBP_Enchant의 기반, 35). 강화 주문서의 상세 창에서 연다(UMmoUiManager::ShowEnchant). 대상 목록, 고른 대상의 글, 결과, 강화하기 버튼의 상태는
 * 뷰모델(UMmoEnchantViewModel)에 묶여 있다. 목록의 항목도 바인딩이 넣는다(대상의 수가 바뀔 때만).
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
