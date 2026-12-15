#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"

#include "MmoCharacterWidget.generated.h"

class UMmoButtonWidget;

/**
 * 캐릭터 창(WBP_Character의 기반, 31). HUD의 캐릭터 버튼과 C 키로 열고 닫는다. 글과 펫 버튼의 상태는 뷰모델(UMmoCharacterViewModel)에 묶여 있다.
 */
UCLASS(Abstract)
class UMmoCharacterWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeOnInitialized() override;

private:
	UFUNCTION()
	void HandleCloseClicked();

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMmoButtonWidget> CloseButton;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UMmoButtonWidget> PetButton;
};
