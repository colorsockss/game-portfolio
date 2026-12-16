#pragma once

#include "CoreMinimal.h"
#include "UI/MmoScreenWidget.h"
#include "MmoConfirmWidget.generated.h"

class UMmoConfirmViewModel;

class UMmoButtonWidget;
class UTextBlock;

/** 예·아니요를 묻는 팝업(WBP_Confirm의 기반). 글과 버튼은 UMmoConfirmViewModel의 바인딩이 채우고, 버튼은 그 뷰모델의 답에 잇는다. */
UCLASS(Abstract)
class UMmoConfirmWidget : public UMmoScreenWidget
{
	GENERATED_BODY()

public:
	/** 뷰모델의 필드를 이 화면의 위젯에 묶는다(MMO_BIND: 지금 값을 넣고, 필드가 알릴 때마다 세터가 불림). 다시 부르면 다시 묶는다. */
	void Bind(UMmoConfirmViewModel& Model);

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
