#include "UI/MmoItemSlotWidget.h"

#include "Components/Border.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "UI/ViewModels/MmoItemSlotViewModel.h"

void UMmoItemSlotWidget::NativeOnListItemObjectSet(UObject* ListItemObject)
{
	// 목록이 이 칸 위젯을 다른 항목에 다시 쓴다: 옛 항목의 구독을 떼고 새 항목에 묶는다.
	NativeOnEntryReleased();
	Shown = CastChecked<UMmoItemSlotViewModel>(ListItemObject);
	Bind(*Shown);
}

void UMmoItemSlotWidget::NativeOnEntryReleased()
{
	// 풀로 돌아간 칸 위젯이 옛 항목의 알림을 받지 않게 한다.
	if (UMmoItemSlotViewModel* Old = Shown.Get())
	{
		Old->RemoveAllFieldValueChangedDelegates(this);
	}
	Shown = nullptr;
}

void UMmoItemSlotWidget::Bind(UMmoItemSlotViewModel& Model)
{
	Model.RemoveAllFieldValueChangedDelegates(this);
	UI_BIND(Model, Grade, UiBind::Find<UBorder>(*this, TEXT("GradeBorder")), SetBrushColor);
	UI_BIND(Model, Icon, UiBind::Find<UImage>(*this, TEXT("IconImage")), SetBrush);
	UI_BIND(Model, IconVisibility, UiBind::Find<UImage>(*this, TEXT("IconImage")), SetVisibility);
	UI_BIND(Model, Letter, UiBind::Find<UTextBlock>(*this, TEXT("LetterText")), SetText);
	UI_BIND(Model, CountText, UiBind::Find<UTextBlock>(*this, TEXT("CountText")), SetText);
}
