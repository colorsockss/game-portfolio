#pragma once

#include "CoreMinimal.h"
#include "UI/MmoScreenWidget.h"

#include "MmoCharacterWidget.generated.h"

class UMmoCharacterViewModel;

class UMmoButtonWidget;

/**
 * 캐릭터 창(WBP_Character의 기반, 31). HUD의 캐릭터 버튼과 C 키로 열고 닫는다. 글과 펫 버튼의 상태는 뷰모델(UMmoCharacterViewModel)에 묶여 있다.
 */
UCLASS(Abstract)
class UMmoCharacterWidget : public UMmoScreenWidget
{
	GENERATED_BODY()

public:
	/** 뷰모델의 필드를 이 화면의 위젯에 묶는다(MMO_BIND: 지금 값을 넣고, 필드가 알릴 때마다 세터가 불림). 다시 부르면 다시 묶는다. */
	void Bind(UMmoCharacterViewModel& Model);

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
