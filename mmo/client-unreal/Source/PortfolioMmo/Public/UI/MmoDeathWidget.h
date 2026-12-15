#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "MmoDeathWidget.generated.h"

class UMmoButtonWidget;
class UTextBlock;

/**
 * 사망 화면(WBP_Death의 기반): 사망 페널티(45)로 잃은 것의 글과 부활 버튼 하나. 내가 죽으면 화면 관리자가 열고 Revived가 오면 닫는다.
 * 글과 버튼의 기다림은 UMmoDeathViewModel의 바인딩이 채운다.
 */
UCLASS(Abstract)
class UMmoDeathWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;

private:
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UTextBlock> PenaltyText;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UMmoButtonWidget> ReviveButton;
};
