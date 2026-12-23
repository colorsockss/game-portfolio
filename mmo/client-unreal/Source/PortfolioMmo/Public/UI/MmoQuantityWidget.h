#pragma once

#include "CoreMinimal.h"
#include "UI/MmoScreenWidget.h"
#include "MmoQuantityWidget.generated.h"

class UMmoQuantityViewModel;

class UMmoButtonWidget;
class UEditableTextBox;
class UTextBlock;

/**
 * 1부터 받은 최대까지의 수를 고르는 공용 팝업(WBP_Quantity의 기반). −10, −1, +1, +10, 최대 버튼으로 고르고 확인을 누르면 고른 수를 넘긴다.
 * 글과 버튼의 상태는 UMmoQuantityViewModel의 바인딩이 채우고, 버튼은 그 뷰모델의 명령에 잇는다.
 */
UCLASS(Abstract)
class UMmoQuantityWidget : public UMmoScreenWidget
{
	GENERATED_BODY()

public:
	/** 뷰모델의 필드를 이 화면의 위젯에 묶는다(MMO_BIND: 지금 값을 넣고, 필드가 알릴 때마다 세터가 불림). 다시 부르면 다시 묶는다. */
	void Bind(UMmoQuantityViewModel& Model);

protected:
	virtual void NativeOnInitialized() override;

private:
	UFUNCTION()
	void HandleTyped(const FText& Text);

	UFUNCTION()
	void HandleCommitted(const FText& Text, ETextCommit::Type Method);

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UTextBlock> TitleText;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UEditableTextBox> ValueBox;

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
