#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "MmoConfirmWidget.generated.h"

class UMmoButtonWidget;
class UTextBlock;

/** 예·아니요를 묻는 팝업(WBP_Confirm의 기반). 글과 버튼은 UMmoConfirmViewModel의 바인딩이 채우고, 버튼은 그 뷰모델의 답에 잇는다. */
UCLASS(Abstract)
class UMmoConfirmWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeOnInitialized() override;

private:
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UTextBlock> MessageText;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UMmoButtonWidget> YesButton;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UMmoButtonWidget> NoButton;
};
