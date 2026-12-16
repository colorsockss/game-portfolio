#pragma once

#include "CoreMinimal.h"
#include "UI/MmoScreenWidget.h"

#include "MmoCraftWidget.generated.h"

class UMmoCraftViewModel;
class UMmoLineViewModel;

class UMmoButtonWidget;
class UTileView;

/**
 * 제작 창(WBP_Craft의 기반, 48). 제작 NPC에게 말하면 열린다. 제작법 목록을 32의 아이템 칸으로 보이고, 고른 제작법의 결과와 줄들(필요 레벨, 재료, 골드,
 * 등급의 확률, 자리 없음), 만들기 버튼의 상태는 뷰모델(UMmoCraftViewModel과 그 줄들)에 묶여 있다.
 */
UCLASS(Abstract)
class UMmoCraftWidget : public UMmoScreenWidget
{
	GENERATED_BODY()

public:
	/** 뷰모델의 필드를 이 화면의 위젯에 묶는다(MMO_BIND: 지금 값을 넣고, 필드가 알릴 때마다 세터가 불림). 다시 부르면 다시 묶는다. */
	void Bind(UMmoCraftViewModel& Model);
	void Bind(UMmoLineViewModel& Model, int32 Index);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;

private:
	void HandleRecipeClicked(UObject* Item);

	UFUNCTION()
	void HandleActClicked();

	UFUNCTION()
	void HandleCloseClicked();

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTileView> RecipeGrid;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UMmoButtonWidget> ActButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMmoButtonWidget> CloseButton;
};
