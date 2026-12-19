#include "UI/MmoNoticeWidget.h"

#include "Components/TextBlock.h"
#include "UI/MmoUiManager.h"

namespace
{
	constexpr float ShowSeconds = 3.0f;
}

void UMmoNoticeWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	Refresh();
}

void UMmoNoticeWidget::Show(const FText& Message, EMmoNoticeTone Tone)
{
	// 연속 처치로 같은 문장이 들어오면 한 줄에 모아 표적과 드롭 이름을 가리지 않는다.
	if (!Lines.IsEmpty() && Lines.Last().Tone == Tone && Lines.Last().Message.EqualTo(Message))
	{
		++Lines.Last().Count;
		Lines.Last().RemainingSeconds = ShowSeconds;
		Refresh();
		return;
	}
	if (Lines.Num() == MaxLines)
	{
		Lines.RemoveAt(0);
	}
	Lines.Add({ Message, ShowSeconds, Tone });
	Refresh();
}

void UMmoNoticeWidget::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
	Super::NativeTick(Geometry, DeltaTime);
	const int32 Before = Lines.Num();
	for (FLine& Line : Lines)
	{
		Line.RemainingSeconds -= DeltaTime;
	}
	Lines.RemoveAll([](const FLine& Line) { return Line.RemainingSeconds <= 0; });
	if (Lines.Num() != Before)
	{
		Refresh();
	}
	UWidget* const Rows[] = { Line0, Line1, Line2, Line3 };
	for (int32 Index = 0; Index < Lines.Num(); ++Index)
	{
		const float Left = Lines[Index].RemainingSeconds;
		if (Left < .35f)
		{
			Rows[Index]->SetRenderOpacity(FMath::SmoothStep(0.f, .35f, Left));
		}
	}
}

void UMmoNoticeWidget::Refresh()
{
	UWidget* const Rows[] = { Line0, Line1, Line2, Line3 };
	UTextBlock* const Texts[] = { Line0Text, Line1Text, Line2Text, Line3Text };
	for (int32 Index = 0; Index < MaxLines; ++Index)
	{
		const bool bShown = Lines.IsValidIndex(Index);
		Rows[Index]->SetVisibility(bShown ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		if (bShown)
		{
			const FLine& Line = Lines[Index];
			// 연속 보상은 황금색으로, 거리가 멀거나 재사용할 수 없는 경우는 주홍색으로 구별한다.
			const FLinearColor Ink = Line.Tone == EMmoNoticeTone::Reward ? FLinearColor(1.f, .747f, .302f)
				: Line.Tone == EMmoNoticeTone::Warning ? FLinearColor(1.f, .456f, .324f) : FLinearColor(.963f, .922f, .798f);
			Rows[Index]->SetRenderOpacity(FMath::SmoothStep(0.f, .35f, Line.RemainingSeconds));
			Texts[Index]->SetColorAndOpacity(FSlateColor(Ink));
			Texts[Index]->SetText(Line.Count == 1 ? Line.Message
				: FText::Format(INVTEXT("{0}  ×{1}"), Line.Message, FText::AsNumber(Line.Count)));
		}
	}
}
