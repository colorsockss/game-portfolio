#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"

#include "MmoQuickslotBarWidget.generated.h"

class UMmoQuickslotViewModel;

/**
 * 퀵슬롯의 자리를 고르는 줄(WBP_QuickslotBar의 기반, 36). 스킬 창과 아이템 상세 창이 함께 쓴다. 자리마다 서버의 퀵슬롯 배치(스킬이나 물약의 그림과 물약의 수)를
 * HUD와 같은 칸 뷰모델(UMmoQuickslotsViewModel의 칸)에 묶어 보이고, 누른 자리의 번호를 OnPicked로 알린다. 무엇을 올릴지는 쓰는 창이 정한다.
 */
UCLASS(Abstract)
class UMmoQuickslotBarWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** 뷰모델의 필드를 이 화면의 위젯에 묶는다(MMO_BIND: 지금 값을 넣고, 필드가 알릴 때마다 세터가 불림). 다시 부르면 다시 묶는다. */
	void Bind(UMmoQuickslotViewModel& Model, int32 Index);

	DECLARE_MULTICAST_DELEGATE_OneParam(FOnPicked, int32 /* Index */);

	/** 누른 자리. */
	FOnPicked OnPicked;

	/** 생성기가 만드는 자리 버튼의 이름(Slot0, Slot1, ...). */
	static FString SlotName(int32 Index) { return FString::Printf(TEXT("Slot%d"), Index); }

protected:
	virtual void NativeOnInitialized() override;
};
