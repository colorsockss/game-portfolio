#include "UI/MmoNameTagWidget.h"

#include "Components/Image.h"
#include "Components/ProgressBar.h"
#include "Components/Spacer.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "UI/MmoButtonWidget.h"

void UMmoNameTagWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (!UMmoButtonWidget::IsTouchDevice())
	{
		return;
	}
	// 휴대폰에서는 필드 위의 글도 키운다. 체력 바는 이름표 층이 같은 크기로 모아 그리므로 글만 바꾼다.
	for (UTextBlock* Text : { NameText.Get(), BubbleText.Get() })
	{
		FSlateFontInfo Font = Text->GetFont();
		Font.Size *= 1.3f;
		Text->SetFont(Font);
	}
}

void UMmoNameTagWidget::SetName(const FString& Name, const FLinearColor& Color)
{
	if (Name != ShownName)
	{
		ShownName = Name;
		NameText->SetText(FText::FromString(Name));
		NameText->SetVisibility(Name.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
	if (Color != ShownColor)
	{
		ShownColor = Color;
		NameText->SetColorAndOpacity(FSlateColor(Color));
	}
}

void UMmoNameTagWidget::SetMark(UTexture2D* Picture, const FLinearColor& Color)
{
	if (ShownMark == Picture)
	{
		return;
	}
	ShownMark = Picture;
	MarkImage->SetBrushFromTexture(Picture);
	MarkImage->SetColorAndOpacity(Color);
	Mark->SetVisibility(Picture ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}

void UMmoNameTagWidget::SetVitals(float Hp, float Mp, bool bSelf, bool bTarget, float DeltaTime)
{
	Bars.Update(Hp, Mp, bSelf, bTarget, DeltaTime);
	const FVector2D Extent(Bars.Health >= 0.f ? 102. : 80., Bars.Mana >= 0.f ? 15. : Bars.Health >= 0.f ? 10. : 6.);
	if (VitalsSpace->GetSize() != Extent)
	{
		VitalsSpace->SetSize(Extent);
	}
}

void UMmoNameTagWidget::SetStatus(UTexture2D* Stun, UTexture2D* Slow)
{
	const auto Show = [](UImage& Image, UTexture2D* Picture)
	{
		if (Picture && Image.GetBrush().GetResourceObject() != Picture)
		{
			Image.SetBrushResourceObject(Picture);
		}
		UWidget& Plate = *Image.GetParent();
		const ESlateVisibility Wanted = Picture ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
		if (Plate.GetVisibility() != Wanted)
		{
			Plate.SetVisibility(Wanted);
		}
	};
	Show(*StunImage, Stun);
	Show(*SlowImage, Slow);
}

void UMmoNameTagWidget::SetBubble(const FString& Text)
{
	if (Text == ShownBubble)
	{
		return;
	}
	ShownBubble = Text;
	BubbleText->SetText(FText::FromString(Text));
	Bubble->SetVisibility(Text.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
}

void UMmoNameTagWidget::SetProgress(float Ratio)
{
	if (Ratio == ShownProgress)
	{
		return;
	}
	ShownProgress = Ratio;
	ProgressBarSize->SetVisibility(Ratio < 0.0f ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	ProgressBar->SetPercent(FMath::Max(Ratio, 0.0f));
}
