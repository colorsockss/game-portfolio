#include "UI/MmoItemSlotWidget.h"

#include "Components/Border.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "UI/ViewModels/MmoItemSlotViewModel.h"

void UMmoItemSlotWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	// 그림 위의 글(수, 강화, 표시)은 외곽선을 둘러 읽히게 한다. 목록이 칸을 다시 쓰므로 처음 한 번만 정한다.
	for (const TCHAR* Name : { TEXT("CountText"), TEXT("EnchantText"), TEXT("TagText") })
	{
		UTextBlock* Text = MmoBind::Find<UTextBlock>(*this, Name);
		FSlateFontInfo Font = Text->GetFont();
		Font.OutlineSettings.OutlineSize = 1;
		Font.OutlineSettings.OutlineColor = FLinearColor(.004f, .003f, .002f);
		Text->SetFont(Font);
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
	MMO_BIND(Model, EnchantText, MmoBind::Find<UTextBlock>(*this, TEXT("EnchantText")), SetText);
	MMO_BIND(Model, Badge, MmoBind::Find<UImage>(*this, TEXT("BadgeImage")), SetBrush);
	MMO_BIND(Model, BadgeVisibility, MmoBind::Find<UImage>(*this, TEXT("BadgeImage")), SetVisibility);
	MMO_BIND(Model, Tag, MmoBind::Find<UTextBlock>(*this, TEXT("TagText")), SetText);
	MMO_BIND(Model, PickedVisibility, MmoBind::Find<UBorder>(*this, TEXT("PickedRim")), SetVisibility);
	MMO_BIND(Model, Opacity, MmoBind::Find<UBorder>(*this, TEXT("GradeBorder")), SetRenderOpacity);
	// 줄 모양(WBP_ItemRow)에만 있다.
	if (UTextBlock* NameText = Cast<UTextBlock>(GetWidgetFromName(TEXT("NameText"))))
	{
		MMO_BIND(Model, Name, NameText, SetText);
		MMO_BIND(Model, Note, MmoBind::Find<UTextBlock>(*this, TEXT("NoteText")), SetText);
		MMO_BIND(Model, NoteColor, MmoBind::Find<UTextBlock>(*this, TEXT("NoteText")), SetColorAndOpacity);
	}
}
