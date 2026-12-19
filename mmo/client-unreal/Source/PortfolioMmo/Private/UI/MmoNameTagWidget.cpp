#include "UI/MmoNameTagWidget.h"

#include "Components/ProgressBar.h"
#include "Components/Spacer.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"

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

void UMmoNameTagWidget::SetVitals(float Hp, float Mp, bool bSelf, bool bTarget, float DeltaTime)
{
	Bars.Update(Hp, Mp, bSelf, bTarget, DeltaTime);
	const FVector2D Extent(Bars.Health >= 0.f ? 102. : 80., Bars.Mana >= 0.f ? 15. : Bars.Health >= 0.f ? 10. : 6.);
	if (VitalsSpace->GetSize() != Extent)
	{
		VitalsSpace->SetSize(Extent);
	}
}

void UMmoNameTagWidget::SetStatus(const FString& Status)
{
	if (Status == ShownStatus)
	{
		return;
	}
	ShownStatus = Status;
	StatusText->SetText(FText::FromString(Status));
	StatusText->SetVisibility(Status.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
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
