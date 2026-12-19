#include "UI/MmoItemSlotWidget.h"

#include "Components/Border.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "UI/ViewModels/MmoItemSlotViewModel.h"

void UMmoItemSlotWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	// 목록에서 재사용할 때는 등급과 수량만 바뀐다. 겹친 수의 외곽선은 처음 한 번 설정한다.
	if (UTextBlock* Count = WidgetTree->FindWidget<UTextBlock>(TEXT("CountText")))
	{
		FSlateFontInfo Font = Count->GetFont();
		Font.OutlineSettings.OutlineSize = 1;
		Font.OutlineSettings.OutlineColor = FLinearColor(.004f, .003f, .002f);
		Count->SetFont(Font);
		Count->SetColorAndOpacity(FLinearColor(1.f, .92f, .71f));
	}
}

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
	MMO_BIND(Model, Grade, MmoBind::Find<UBorder>(*this, TEXT("GradeBorder")), SetBrushColor);
	MMO_BIND(Model, Icon, MmoBind::Find<UImage>(*this, TEXT("IconImage")), SetBrush);
	MMO_BIND(Model, IconVisibility, MmoBind::Find<UImage>(*this, TEXT("IconImage")), SetVisibility);
	MMO_BIND(Model, Letter, MmoBind::Find<UTextBlock>(*this, TEXT("LetterText")), SetText);
	MMO_BIND(Model, CountText, MmoBind::Find<UTextBlock>(*this, TEXT("CountText")), SetText);
}
