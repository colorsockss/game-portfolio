#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"

#include "MmoSkillsWidget.generated.h"

class UMmoButtonWidget;
class UMmoQuickslotBarWidget;

/**
 * 스킬 창(WBP_Skills의 기반, 36). HUD의 스킬 버튼과 K 키로 열고 닫는다. 스킬 버튼, 고른 스킬의 설명, 안내 글은 뷰모델(UMmoSkillsViewModel과 그 칸들)에
 * 묶여 있고, 누른 스킬과 퀵슬롯의 자리는 뷰모델에 넘긴다.
 */
UCLASS(Abstract)
class UMmoSkillsWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** 생성기가 만드는 스킬 버튼의 이름(Skill0, Skill1, ...). 수는 UMmoSkillsViewModel::CellCount다. */
	static FString SkillName(int32 Index) { return FString::Printf(TEXT("Skill%d"), Index); }

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;

private:
	UFUNCTION()
	void HandleCloseClicked();

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMmoQuickslotBarWidget> SlotBar;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMmoButtonWidget> ClearButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMmoButtonWidget> CloseButton;
};
