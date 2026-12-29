#pragma once

#include "CoreMinimal.h"
#include "Blueprint/IUserObjectListEntry.h"
#include "Blueprint/UserWidget.h"

#include "MmoItemSlotWidget.generated.h"

class UMmoItemSlotViewModel;

/**
 * 아이템 칸(WBP_ItemSlot의 기반, 32): 등급의 색 테두리, 아이콘(아이콘 표의 그림, 없으면 이름의 첫 글자), 겹친 수. 그리는 값은 모두 항목인
 * 칸 뷰모델(UMmoItemSlotViewModel)의 것이고 Bind가 넣는다. 목록 위젯이 칸 위젯을 다른 항목에 다시 쓸 때 여기서 뷰모델만 바꿔 넣는다.
 * 인벤토리 창과 뒤의 창(상점 37, 제작 48)이 같은 위젯을 쓴다. 제작 창의 제작법과 재료는 칸 옆에 이름과 글이 붙은 줄 모양(WBP_ItemRow)이다.
 */
UCLASS(Abstract)
class UMmoItemSlotWidget : public UUserWidget, public IUserObjectListEntry
{
	GENERATED_BODY()

public:
	/** 뷰모델의 필드를 이 화면의 위젯에 묶는다(UI_BIND: 지금 값을 넣고, 필드가 알릴 때마다 세터가 불림). 다시 부르면 다시 묶는다. */
	void Bind(UMmoItemSlotViewModel& Model);

	/** 이 칸이 그릴 항목을 바꾼다. 목록 밖에 하나만 놓은 큰 그림(상세, 상점, 퀘스트 보상)도 이것으로 묶는다. */
	void Show(UMmoItemSlotViewModel& Model);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeOnListItemObjectSet(UObject* ListItemObject) override;
	virtual void NativeOnEntryReleased() override;

private:
	/** 지금 그리는 항목(구독을 뗄 때 씀). */
	TWeakObjectPtr<UMmoItemSlotViewModel> Shown;
};
