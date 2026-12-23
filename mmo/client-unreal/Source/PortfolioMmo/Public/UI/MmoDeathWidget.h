#pragma once

#include "CoreMinimal.h"
#include "UiScreenWidget.h"
#include "MmoDeathWidget.generated.h"

class UMmoDeathViewModel;

class UMmoButtonWidget;
class UTextBlock;

/**
 * 사망 화면(WBP_Death의 기반): 사망 페널티(45)로 잃은 것의 글과 부활 버튼 하나. 내가 죽으면 화면 흐름(UMmoUiFlow)이 열고 Revived가 오면 닫는다.
 * 글과 버튼의 기다림은 UMmoDeathViewModel의 바인딩이 채운다.
 */
UCLASS(Abstract)
class UMmoDeathWidget : public UUiScreenWidget
{
	GENERATED_BODY()

public:
	/** 뷰모델의 필드를 이 화면의 위젯에 묶는다(UI_BIND: 지금 값을 넣고, 필드가 알릴 때마다 세터가 불림). 다시 부르면 다시 묶는다. */
	void Bind(UMmoDeathViewModel& Model);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;

private:
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UTextBlock> PenaltyText;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UMmoButtonWidget> ReviveButton;
};
