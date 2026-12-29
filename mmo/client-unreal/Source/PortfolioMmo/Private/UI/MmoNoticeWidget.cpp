#include "UI/MmoNoticeWidget.h"

#include "Components/TextBlock.h"
#include "Net/MmoSession.h"
#include "Screen/MmoScreens.h"
#include "UI/MmoItemSlotWidget.h"
#include "UI/MmoText.h"
#include "UI/MmoUiFlow.h"
#include "UI/ViewModels/MmoItemSlotViewModel.h"
#include "UiScreenManager.h"

namespace
{
	constexpr float ShowSeconds = 3.0f;
	constexpr float BannerSeconds = 2.6f;

	FLinearColor InkOf(EMmoNoticeTone Tone)
	{
		return Tone == EMmoNoticeTone::Reward ? FLinearColor(1.f, .747f, .302f)
			: Tone == EMmoNoticeTone::Warning ? FLinearColor(1.f, .456f, .324f) : FLinearColor(.963f, .922f, .798f);
	}
}

void UMmoNoticeWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	Banner->SetVisibility(ESlateVisibility::Collapsed);
	for (int32 Index = 0; Index < MaxLines; ++Index)
	{
		UMmoItemSlotViewModel* Tile = Tiles.Add_GetRef(NewObject<UMmoItemSlotViewModel>(this));
		UiBind::Find<UMmoItemSlotWidget>(*this, *FString::Printf(TEXT("Line%dTile"), Index))->Show(*Tile);
	}
	Refresh();
}

void UMmoNoticeWidget::Announce(const FText& Title, const FText& Detail, EMmoNoticeTone Tone)
{
	Waiting.RemoveAll([&Title, Tone](const FBanner& Each)
	{
		return Each.Title.EqualTo(Title) || (Tone == EMmoNoticeTone::Info && Each.Tone == EMmoNoticeTone::Info);
	});
	Waiting.Insert({ Title, Detail, Tone }, Tone == EMmoNoticeTone::Warning ? 0 : Waiting.Num());
	if (BannerTone == EMmoNoticeTone::Info && Tone != EMmoNoticeTone::Info)
	{
		BannerAge = MAX_flt;
	}
}

void UMmoNoticeWidget::NextBanner()
{
	const UUiScreenManager& Ui = *GetOwningLocalPlayer()->GetSubsystem<UUiScreenManager>();
	if (Ui.IsOpen(MmoScreen::EScreen::CharacterSelect))
	{
		// 다른 캐릭터로 들어갔을 때 앞 캐릭터의 글이 나오지 않게 한다.
		Waiting.Reset();
	}
	// 게임 화면만 보일 때 나온다. 보이는 도중에 창을 열면 그 글은 거기서 끝난다.
	const bool bCovered = Ui.InputMode() != UiCore::EInputMode::Game;
	if (bCovered)
	{
		BannerAge = MAX_flt;
	}
	if (BannerAge < BannerSeconds)
	{
		return;
	}
	if (bCovered || Waiting.IsEmpty())
	{
		Banner->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}
	BannerTone = Waiting[0].Tone;
	BannerAge = 0.f;
	BannerTitle->SetText(Waiting[0].Title);
	BannerDetail->SetText(Waiting[0].Detail);
	// 부제가 없는 지역은 빈 줄까지 접어야 이름이 받침 가운데에 온다.
	BannerDetail->SetVisibility(Waiting[0].Detail.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	Banner->SetVisibility(ESlateVisibility::HitTestInvisible);
	Waiting.RemoveAt(0);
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

void UMmoNoticeWidget::ShowGain(uint32 ItemId, int64 Amount)
{
	FLine* Line = Lines.FindByPredicate([ItemId](const FLine& Each) { return Each.Gain == ItemId; });
	if (!Line)
	{
		if (Lines.Num() == MaxLines)
		{
			Lines.RemoveAt(0);
		}
		Line = &Lines.AddDefaulted_GetRef();
		Line->Tone = EMmoNoticeTone::Reward;
		Line->Gain = ItemId;
	}
	Line->Amount += Amount;
	Line->RemainingSeconds = ShowSeconds;
	Refresh();
}

void UMmoNoticeWidget::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
	Super::NativeTick(Geometry, DeltaTime);
	NextBanner();
	if (BannerAge < BannerSeconds)
	{
		// 크게 하얗게 나타나 제자리로 줄며 제 색을 찾고, 천천히 사라진다.
		BannerAge += DeltaTime;
		const float In = FMath::SmoothStep(0.f, .22f, BannerAge);
		const float Scale = FMath::Lerp(1.3f, 1.f, In);
		Banner->SetRenderScale(FVector2D(Scale, Scale));
		Banner->SetRenderOpacity(In * (1.f - FMath::SmoothStep(BannerSeconds - .5f, BannerSeconds, BannerAge)));
		BannerTitle->SetColorAndOpacity(FMath::Lerp(FLinearColor(1.6f, 1.6f, 1.6f), InkOf(BannerTone), FMath::SmoothStep(.12f, .6f, BannerAge)));
	}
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
			FLinearColor Ink = InkOf(Line.Tone);
			FText Message = Line.Message;
			const uint32 ItemId = Line.Gain.Get(0);
			if (Line.Gain)
			{
				UMmoSession& Session = *GetGameInstance()->GetSubsystem<UMmoSession>();
				const FString Sum = FText::AsNumber(Line.Amount).ToString();
				const portfolio::mmo::data::ItemsRow* Item = Session.Data().Item(ItemId);
				if (ItemId == 0 || ItemId == UMmoItemSlotViewModel::GoldItemId)
				{
					Message = MmoText::Format(&Session, ItemId == 0 ? TEXT("notice.exp") : TEXT("notice.gainGold"), { Sum });
				}
				else if (Item)
				{
					Message = MmoText::Format(&Session, TEXT("notice.gainItem"), { MmoText::Get(&Session, Item->name_key()).ToString(), Sum });
					Ink = UMmoItemSlotViewModel::GradeColor(static_cast<int32>(Item->grade()));
				}
				Tiles[Index]->ItemId = ItemId;
				if (ItemId != 0)
				{
					Tiles[Index]->Refresh(Session);
				}
			}
			UiBind::Find<UWidget>(*this, *FString::Printf(TEXT("Line%dTileFit"), Index))->SetVisibility(ItemId != 0 ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
			Rows[Index]->SetRenderOpacity(FMath::SmoothStep(0.f, .35f, Line.RemainingSeconds));
			Texts[Index]->SetColorAndOpacity(FSlateColor(Ink));
			Texts[Index]->SetText(Line.Count == 1 ? Message
				: FText::Format(INVTEXT("{0}  ×{1}"), Message, FText::AsNumber(Line.Count)));
		}
	}
}
