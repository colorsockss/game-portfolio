#pragma once

#include "CoreMinimal.h"
#include "UI/MmoScreenWidget.h"

#include "MmoQuestWidget.generated.h"

class UMmoQuestViewModel;

class UMmoButtonWidget;

/**
 * 퀘스트 창(WBP_Quest의 기반, 50). HUD의 퀘스트 버튼과 L 키, 퀘스트 NPC에게 말하기로 연다. 글과 버튼의 상태는 뷰모델(UMmoQuestViewModel)에 묶여 있고,
 * 목표로·받기·끝내기 버튼은 뷰모델의 명령을 부른다.
 */
UCLASS(Abstract)
class UMmoQuestWidget : public UMmoScreenWidget
{
	GENERATED_BODY()

public:
	/** 뷰모델의 필드를 이 화면의 위젯에 묶는다(MMO_BIND: 지금 값을 넣고, 필드가 알릴 때마다 세터가 불림). 다시 부르면 다시 묶는다. */
	void Bind(UMmoQuestViewModel& Model);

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
