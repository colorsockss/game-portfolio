#include "UI/MmoItemSlotWidget.h"

#include "UI/ViewModels/MmoItemSlotViewModel.h"

void UMmoItemSlotWidget::NativeOnListItemObjectSet(UObject* ListItemObject)
{
	UMmoViewModel::SetOn(*this, *CastChecked<UMmoItemSlotViewModel>(ListItemObject));
}

void UMmoItemSlotWidget::NativeOnEntryReleased()
{
	// 풀로 돌아간 칸 위젯이 옛 항목의 알림을 받지 않게 한다.
	UMmoViewModel::ClearOn(*this, UMmoItemSlotViewModel::StaticClass());
}
