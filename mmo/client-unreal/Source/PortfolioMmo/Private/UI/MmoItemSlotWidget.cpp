#include "UI/MmoItemSlotWidget.h"

#include "Components/Border.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "UI/ViewModels/MmoItemSlotViewModel.h"

void UMmoItemSlotWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	// 그림 위의 글(수, 강화)은 외곽선을 둘러 읽히게 한다. 목록이 칸을 다시 쓰므로 처음 한 번만 정한다.
	for (const TCHAR* Name : { TEXT("CountText"), TEXT("EnchantText") })
	{
		UTextBlock* Text = UiBind::Find<UTextBlock>(*this, Name);
		FSlateFontInfo Font = Text->GetFont();
		Font.OutlineSettings.OutlineSize = 2;
		Font.OutlineSettings.OutlineColor = FLinearColor(.004f, .003f, .002f);
		Text->SetFont(Font);
	}
}

void UMmoItemSlotWidget::NativeOnListItemObjectSet(UObject* ListItemObject)
{
	Show(*CastChecked<UMmoItemSlotViewModel>(ListItemObject));
}

void UMmoItemSlotWidget::Show(UMmoItemSlotViewModel& Model)
{
	// 목록이 이 칸 위젯을 다른 항목에 다시 쓴다: 옛 항목의 구독을 떼고 새 항목에 묶는다.
	NativeOnEntryReleased();
	Shown = &Model;
	Bind(Model);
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
	UI_BIND(Model, EnchantText, UiBind::Find<UTextBlock>(*this, TEXT("EnchantText")), SetText);
	UI_BIND(Model, Badge, UiBind::Find<UImage>(*this, TEXT("BadgeImage")), SetBrush);
	UI_BIND(Model, BadgeVisibility, UiBind::Find<UImage>(*this, TEXT("BadgeImage")), SetVisibility);
	UI_BIND(Model, Tag, UiBind::Find<UTextBlock>(*this, TEXT("TagText")), SetText);
	UiBind::To(*this, Model, UMmoItemSlotViewModel::FFieldNotificationClassDescriptor::Tag, [Chip = UiBind::Find<UBorder>(*this, TEXT("TagChip")), Source = &Model]
	{
		Chip->SetVisibility(Source->Tag.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	});
	UI_BIND(Model, PickedVisibility, UiBind::Find<UBorder>(*this, TEXT("PickedRim")), SetVisibility);
	UI_BIND(Model, Opacity, UiBind::Find<UBorder>(*this, TEXT("GradeBorder")), SetRenderOpacity);
	// 줄 모양(WBP_ItemRow)에만 있다.
	if (UTextBlock* NameText = Cast<UTextBlock>(GetWidgetFromName(TEXT("NameText"))))
	{
		UI_BIND(Model, Name, NameText, SetText);
		UI_BIND(Model, Note, UiBind::Find<UTextBlock>(*this, TEXT("NoteText")), SetText);
		UI_BIND(Model, NoteColor, UiBind::Find<UTextBlock>(*this, TEXT("NoteText")), SetColorAndOpacity);
	}
}
