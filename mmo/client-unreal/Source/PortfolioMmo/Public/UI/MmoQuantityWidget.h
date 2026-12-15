#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "MmoQuantityWidget.generated.h"

class UMmoButtonWidget;
class UTextBlock;

/**
 * 1부터 받은 최대까지의 수를 고르는 공용 팝업(WBP_Quantity의 기반). −10, −1, +1, +10, 최대 버튼으로 고르고 확인을 누르면 고른 수를 넘긴다.
 * 글과 버튼의 상태는 UMmoQuantityViewModel의 바인딩이 채우고, 버튼은 그 뷰모델의 명령에 잇는다.
 */
UCLASS(Abstract)
class UMmoQuantityWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeOnInitialized() override;

private:
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UTextBlock> TitleText;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UTextBlock> ValueText;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UMmoButtonWidget> MinusTenButton;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UMmoButtonWidget> MinusOneButton;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UMmoButtonWidget> PlusOneButton;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UMmoButtonWidget> PlusTenButton;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UMmoButtonWidget> MaxButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMmoButtonWidget> OkButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMmoButtonWidget> CancelButton;
};
