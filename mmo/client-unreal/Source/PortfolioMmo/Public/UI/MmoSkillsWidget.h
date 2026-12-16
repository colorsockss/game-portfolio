#pragma once

#include "CoreMinimal.h"
#include "UI/MmoScreenWidget.h"

#include "MmoSkillsWidget.generated.h"

class UMmoSkillCellViewModel;
class UMmoSkillsViewModel;

class UMmoButtonWidget;
class UMmoQuickslotBarWidget;

/**
 * 스킬 창(WBP_Skills의 기반, 36). HUD의 스킬 버튼과 K 키로 열고 닫는다. 스킬 버튼, 고른 스킬의 설명, 안내 글은 뷰모델(UMmoSkillsViewModel과 그 칸들)에
 * 묶여 있고, 누른 스킬과 퀵슬롯의 자리는 뷰모델에 넘긴다.
 */
UCLASS(Abstract)
class UMmoSkillsWidget : public UMmoScreenWidget
{
	GENERATED_BODY()

public:
	/** 뷰모델의 필드를 이 화면의 위젯에 묶는다(MMO_BIND: 지금 값을 넣고, 필드가 알릴 때마다 세터가 불림). 다시 부르면 다시 묶는다. */
	void Bind(UMmoSkillsViewModel& Model);
	void Bind(UMmoSkillCellViewModel& Model, int32 Index);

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
