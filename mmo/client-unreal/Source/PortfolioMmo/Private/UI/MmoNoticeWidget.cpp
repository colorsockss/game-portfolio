#include "UI/MmoNoticeWidget.h"

#include "Components/TextBlock.h"

namespace
{
	constexpr float ShowSeconds = 3.0f;
}

void UMmoNoticeWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	Refresh();
}

void UMmoNoticeWidget::Show(const FText& Message)
{
	// 연속 처치로 같은 문장이 들어오면 한 줄에 모아 표적과 드롭 이름을 가리지 않는다.
	if (!Lines.IsEmpty() && Lines.Last().Message.EqualTo(Message))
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
	Lines.Add({ Message, ShowSeconds });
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
			Texts[Index]->SetText(Line.Count == 1 ? Line.Message
				: FText::Format(INVTEXT("{0}  ×{1}"), Line.Message, FText::AsNumber(Line.Count)));
		}
	}
}
