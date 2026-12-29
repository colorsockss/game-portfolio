#pragma once

#include "CoreMinimal.h"
#include "Components/SlateWrapperTypes.h"
#include "UI/ViewModels/MmoViewModel.h"

#include "MmoQuestViewModel.generated.h"

class UMmoItemSlotViewModel;

/**
 * 퀘스트(50). HUD의 진행 한 줄("늑대 잡기 3/10". 받은 것이 없으면 감춤)과 퀘스트 창의 글·버튼을 가진다.
 * 창: 지금 퀘스트(받지 않았으면 다음 차례)의 이름, 설명, 조건과 진행, 보상. 받기와 끝내기는 NPC의 표시가 받을 수 있음·끝낼 수 있음일 때만 켜고,
 * 답을 기다리는 동안 누를 수 없다.
 */
UCLASS()
class PORTFOLIOMMO_API UMmoQuestViewModel : public UMmoRequestViewModel
{
	GENERATED_BODY()

public:
	UMmoQuestViewModel();

	/** 보상의 칸: 골드와 아이템. */
	UMmoItemSlotViewModel& GetGoldTile() const { return *GoldTile; }
	UMmoItemSlotViewModel& GetItemTile() const { return *ItemTile; }

protected:
	virtual void RefreshView(UMmoSession& InSession) override;

public:
	/** 창을 열 때: 기다리던 요청을 잊는다. */
	void Open();

	/** 목표까지 걷는다. 걷기 시작했으면 창을 닫는다. */
	void WalkToGoal();

	/** HUD의 진행 줄을 눌렀다: 목표로 걷고, 갈 곳이 없으면(레벨, 장비 입기) 퀘스트 창을 연다. */
	void FollowLine();
	void Accept();
	void Complete();

private:
	void Send(bool bAccept);

public:
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText Line;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	ESlateVisibility LineVisibility = ESlateVisibility::Collapsed;

	/** 조건을 채웠으면 끝낼 수 있음의 색이다. */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FSlateColor LineColor = FSlateColor(FLinearColor::White);

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText Name;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText Description;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText Condition;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText Reward;

	/** 조건을 채운 비율(0–1). */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	float ConditionRatio = 0.f;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	ESlateVisibility GoldVisibility = ESlateVisibility::Collapsed;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	ESlateVisibility ItemVisibility = ESlateVisibility::Collapsed;

	/** 설명·조건·보상 줄의 보임. 퀘스트를 모두 끝냈으면 감춘다. */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	ESlateVisibility DetailVisibility = ESlateVisibility::Collapsed;

	/** 지금 할 수 있는 버튼 하나만 보인다: 받을(끝낼) 수 있고 퀘스트 NPC 곁이면 받기(끝내기), 멀면 그 NPC에게 가기, 진행 중이면 목표로. */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText GoalLabel;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	ESlateVisibility GoalVisibility = ESlateVisibility::Collapsed;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	ESlateVisibility AcceptVisibility = ESlateVisibility::Collapsed;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	ESlateVisibility CompleteVisibility = ESlateVisibility::Collapsed;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	bool bAcceptWaiting = false;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	bool bCompleteWaiting = false;

private:
	UPROPERTY()
	TObjectPtr<UMmoItemSlotViewModel> GoldTile;

	UPROPERTY()
	TObjectPtr<UMmoItemSlotViewModel> ItemTile;

	/** 기다리는 요청이 받기인지(아니면 끝내기). */
	bool bPendingAccept = false;

	/** 지난번에 본 끝낸 수와 표시. 받은 퀘스트의 조건을 막 채운 때를 한 번만 알린다. */
	TOptional<TPair<uint32, bool>> LastReport;

	/** 글에 드는 것: 퀘스트, 가진 아이템(모으기), 내 레벨, 언어, 기다리는 요청, 퀘스트 NPC 곁인지. */
	TArray<uint32> Shown;
};
