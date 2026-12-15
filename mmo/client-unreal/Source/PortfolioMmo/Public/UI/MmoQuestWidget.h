#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"

#include "MmoQuestWidget.generated.h"

class UMmoButtonWidget;

/**
 * 퀘스트 창(WBP_Quest의 기반, 50). HUD의 퀘스트 버튼과 L 키, 퀘스트 NPC에게 말하기로 연다. 글과 버튼의 상태는 뷰모델(UMmoQuestViewModel)에 묶여 있고,
 * 목표로·받기·끝내기 버튼은 뷰모델의 명령을 부른다.
 */
UCLASS(Abstract)
class UMmoQuestWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;

private:
	UFUNCTION()
	void HandleCloseClicked();

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UMmoButtonWidget> GoalButton;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UMmoButtonWidget> AcceptButton;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UMmoButtonWidget> CompleteButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMmoButtonWidget> CloseButton;
};
