#pragma once

#include "CoreMinimal.h"
#include "Components/SlateWrapperTypes.h"
#include "UI/ViewModels/MmoViewModel.h"

#include "MmoQuestViewModel.generated.h"

/**
 * 퀘스트(50). HUD의 진행 한 줄("늑대 잡기 3/10". 받은 것이 없으면 감춤)과 퀘스트 창의 글·버튼을 가진다.
 * 창: 지금 퀘스트(받지 않았으면 다음 차례)의 이름, 설명, 조건과 진행, 보상. 받기와 끝내기는 NPC의 표시가 받을 수 있음·끝낼 수 있음일 때만 켜고,
 * 답을 기다리는 동안 누를 수 없다.
 */
UCLASS()
class PORTFOLIOMMO_API UMmoQuestViewModel : public UMmoViewModel
{
	GENERATED_BODY()

public:
	virtual void Refresh(UMmoSession& InSession) override;

	/** 창을 열 때: 기다리던 요청을 잊는다. */
	void Open();

	/** 목표까지 걷는다. 걷기 시작했으면 창을 닫는다. */
	void WalkToGoal();
	void Accept();
	void Complete();

private:
	void Send(bool bAccept);

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	FText Line;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	ESlateVisibility LineVisibility = ESlateVisibility::Collapsed;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	FText Name;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	FText Description;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	FText Condition;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	FText Reward;

	/** 설명·조건·보상 줄의 보임. 퀘스트를 모두 끝냈으면 감춘다. */
	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	ESlateVisibility DetailVisibility = ESlateVisibility::Collapsed;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	bool bGoalAllowed = false;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	bool bAcceptAllowed = false;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	bool bCompleteAllowed = false;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	bool bAcceptWaiting = false;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	bool bCompleteWaiting = false;

	uint32 PendingRequest = 0;
	bool bPendingAccept = false;

	/** 글에 드는 것: 퀘스트, 가진 아이템(모으기), 내 레벨, 언어, 기다리는 요청. */
	TArray<uint32> Shown;
};
