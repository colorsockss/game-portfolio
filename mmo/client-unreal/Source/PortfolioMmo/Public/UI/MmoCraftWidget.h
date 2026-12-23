#pragma once

#include "CoreMinimal.h"
#include "UI/MmoScreenWidget.h"

#include "MmoCraftWidget.generated.h"

class UMmoButtonWidget;
class UMmoCraftViewModel;
class UTileView;

/**
 * 제작 화면(WBP_Craft의 기반, 48). 제작 NPC에게 말하면 열린다. 왼쪽에서 제작법을 고르고, 가운데에서 결과를 보고, 오른쪽에서 재료와 수량을 정해 만든다.
 * 보이는 값은 모두 뷰모델(UMmoCraftViewModel)에 묶여 있다.
 */
UCLASS(Abstract)
class UMmoCraftWidget : public UMmoScreenWidget
{
	GENERATED_BODY()

public:
	/** 뷰모델의 필드를 이 화면의 위젯에 묶는다(MMO_BIND: 지금 값을 넣고, 필드가 알릴 때마다 세터가 불림). 다시 부르면 다시 묶는다. */
	void Bind(UMmoCraftViewModel& Model);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;

private:
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTileView> RecipeList;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTileView> MaterialList;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMmoButtonWidget> ActButton;
};
