#pragma once

#include "CoreMinimal.h"
#include "Blueprint/IUserObjectListEntry.h"
#include "Blueprint/UserWidget.h"

#include "MmoItemSlotWidget.generated.h"

/**
 * 아이템 칸(WBP_ItemSlot의 기반, 32): 등급의 색 테두리, 아이콘(아이콘 표의 그림, 없으면 이름의 첫 글자), 겹친 수. 그리는 값은 모두 항목인
 * 칸 뷰모델(UMmoItemSlotViewModel)의 것이고 바인딩이 넣는다. 목록 위젯이 칸 위젯을 다른 항목에 다시 쓸 때 여기서 뷰모델만 바꿔 넣는다.
 * 인벤토리 창과 뒤의 창(상점 37, 제작 48)이 같은 위젯을 쓴다.
 */
UCLASS(Abstract)
class UMmoItemSlotWidget : public UUserWidget, public IUserObjectListEntry
{
	GENERATED_BODY()

protected:
	virtual void NativeOnListItemObjectSet(UObject* ListItemObject) override;
	virtual void NativeOnEntryReleased() override;
};
