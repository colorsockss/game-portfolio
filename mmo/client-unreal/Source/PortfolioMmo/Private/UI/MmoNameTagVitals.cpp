#include "UI/MmoNameTagLayer.h"

#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"
#include "UI/MmoNameTagWidget.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SOverlay.h"

// UUserWidget의 NativePaint는 자식 위젯 뒤에 호출된다. 글판은 반드시 캔버스 아래에서 먼저 그린다.
class UMmoNameTagLayer::SLootBackground final : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SLootBackground) {}
	SLATE_END_ARGS()

	void Construct(const FArguments&, UMmoNameTagLayer* InOwner)
	{
		Owner = InOwner;
		SetCanTick(false);
		ForceVolatile(true);
		SetVisibility(EVisibility::HitTestInvisible);
	}

	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }

	virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&, FSlateWindowElementList& Out,
		int32 Layer, const FWidgetStyle& Style, bool) const override
	{
		if (const UMmoNameTagLayer* Screen = Owner.Get(); Screen && !(Screen->LootPlates.IsEmpty() && Screen->Numbers.IsEmpty()))
		{
			Screen->PaintMarks(Geometry, Out, Layer, Style, true);
		}
		return Layer;
	}

private:
	TWeakObjectPtr<UMmoNameTagLayer> Owner;
};

TSharedRef<SWidget> UMmoNameTagLayer::WithLootBackground(TSharedRef<SWidget> Content)
{
	return SNew(SOverlay)
		.Visibility(EVisibility::HitTestInvisible)
		+ SOverlay::Slot()[ SNew(SLootBackground, this) ]
		+ SOverlay::Slot()[ Content ];
}

int32 UMmoNameTagLayer::NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Clip,
	FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const
{
	const int32 Base = Super::NativePaint(Args, Geometry, Clip, Out, Layer, Style, bEnabled);
	if (Active.IsEmpty())
	{
		return Base;
	}
	PaintMarks(Geometry, Out, Base + 1, Style, false);
	return Base + 1;
}

void UMmoNameTagLayer::PaintMarks(const FGeometry& Geometry, FSlateWindowElementList& Out, int32 DrawLayer, const FWidgetStyle& Style, bool bBackground) const
{
	// 캔버스 칸의 아래 가운데를 기준으로 전부 모은다. 개체별로 브러시나 틱을 추가하지 않는다.
	using V = FVector2f;
	TArray<FSlateVertex> Vertices;
	TArray<SlateIndex> Indices;
	const int32 Quads = bBackground ? LootPlates.Num() * 10 : Active.Num() * 6 + 32;
	Vertices.Reserve(Quads * 4);
	Indices.Reserve(Quads * 6);
	const float LayerOpacity = Style.GetColorAndOpacityTint().A;
	float Opacity = LayerOpacity;
	const auto Vertex = [&](V P, FColor Color)
	{
		Color.A = FMath::RoundToInt(Color.A * Opacity);
		Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Enabled>(
			Geometry.GetAccumulatedRenderTransform(), P, V(.5f, .5f), Color));
	};
	const auto Face = [&](V A, V B, V C, V D, FColor Top, FColor Bottom)
	{
		const SlateIndex Start = static_cast<SlateIndex>(Vertices.Num());
		Vertex(A, Top);
		Vertex(B, Top);
		Vertex(C, Bottom);
		Vertex(D, Bottom);
		for (int Offset : { 0, 1, 2, 0, 2, 3 })
		{
			Indices.Add(Start + Offset);
		}
	};
	const FColor Shade(15, 10, 13), Deep(33, 20, 19), Gold(212, 162, 88), Glint(255, 234, 177);
	const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
	const FSlateResourceHandle Handle = FSlateApplication::Get().GetRenderer()->GetResourceHandle(*White);
	const auto Flush = [&]()
	{
		FSlateDrawElement::MakeCustomVerts(Out, DrawLayer, Handle, Vertices, Indices, nullptr, 0, 0);
		Vertices.Reset();
		Indices.Reset();
	};
	if (bBackground)
	{
		// 치명타 숫자의 뒤에서 빛살과 가로로 긴 빛줄기가 번쩍였다가 숫자보다 먼저 꺼진다.
		for (const FNumber& Number : Numbers)
		{
			const float Left = 1.f - Number.Age / .45f;
			if (!Number.bCritical || Left <= 0.f || !Number.Text->IsVisible())
			{
				continue;
			}
			const FVector2D Size = Number.Text->GetDesiredSize();
			const V Center = V(CastChecked<UCanvasPanelSlot>(Number.Text->Slot)->GetPosition()) - V(0.f, Size.Y * .5f * Number.Text->GetRenderTransform().Scale.Y);
			// 부드러운 타원은 노란 얼룩으로 보인다. 길이가 제각각인 가는 빛살만 뻗었다가 거두어들인다.
			const auto Ray = [&](float Angle, float Length, float HalfWidth, FLinearColor Color)
			{
				FColor Core = Color.ToFColorSRGB();
				Core.A = FMath::RoundToInt(235.f * Left);
				FColor Tip = Core;
				Tip.A = 0;
				const V Along(FMath::Cos(Angle), FMath::Sin(Angle)), Across(-Along.Y, Along.X);
				const SlateIndex Start = static_cast<SlateIndex>(Vertices.Num());
				Vertex(Center - Across * HalfWidth, Tip);
				Vertex(Center, Core);
				Vertex(Center + Across * HalfWidth, Tip);
				Vertex(Center + Along * Length, Tip);
				Indices.Append({ Start, static_cast<SlateIndex>(Start + 1), static_cast<SlateIndex>(Start + 3), static_cast<SlateIndex>(Start + 1), static_cast<SlateIndex>(Start + 2), static_cast<SlateIndex>(Start + 3) });
			};
			const float Wide = FMath::Max(static_cast<float>(Size.X), 46.f), Open = 1.f - FMath::Square(FMath::Square(Left));
			constexpr int32 Rays = 18;
			for (int32 I = 0; I < Rays; ++I)
			{
				// 옆으로 뻗는 것이 길고 위아래는 짧다. 짝수는 굵고 홀수는 가늘다.
				const float Luck = FMath::Frac(FMath::Sin(I * 12.9898f + Number.Target * .37f) * 43758.5f);
				const float Angle = (I + .7f * Luck) * UE_TWO_PI / Rays;
				const float Reach = Wide * (.75f + .75f * FMath::Abs(FMath::Cos(Angle)) + .55f * Luck) * (.55f + .75f * Open);
				Ray(Angle, Reach, I % 2 ? 3.f : 6.f + 4.f * Luck, I % 2 ? FLinearColor(1.f, .95f, .8f) : Number.Color);
			}
			for (const float Side : { 0.f, UE_PI })
			{
				Ray(Side, Wide * (2.6f - .8f * Left), 5.f, FLinearColor(1.f, .97f, .88f));
			}
		}
		// 이름보다 먼저 전리품의 어두운 받침과 금속 모서리를 한 묶음으로 그린다.
		for (const FLootPlate& Plate : LootPlates)
		{
			if (Vertices.Num() > 64000)
			{
				Flush();
			}
			const V Center(Plate.Bottom);
			const float Half = Plate.Size.X * .5f - 7.f;
			const float Top = -Plate.Size.Y - 1.f;
			const float Low = -4.f;
			const uint8 Alpha = FMath::RoundToInt(Plate.Tint.A * 220.f);
			const FColor Upper(47, 35, 29, Alpha), Lower(13, 11, 16, Alpha);
			FColor Rim = Plate.Tint.ToFColorSRGB();
			Rim.A = Alpha;
			const auto P = [&](float X, float Y) { return Center + V(X, Y); };
			// 글판이 위로 밀리면 원래 위치까지 잇는다. 옆으로 누운 선은 가리키는 곳이 보이지 않아 긁힌 자국 같으므로 긋지 않고, 모서리 HUD를 가로지를 긴 선도 생략한다.
			const V EndPoint(Plate.Anchor);
			const V Start = P(FMath::Clamp(EndPoint.X - Center.X, -Half, Half), Low);
			const V Ray = EndPoint - Start;
			if (Ray.Y >= .7f * FMath::Abs(Ray.X) && Ray.SizeSquared() > 100.f && Ray.SizeSquared() <= 22500.f)
			{
				const V Edge = V(-Ray.Y, Ray.X).GetSafeNormal();
				Face(Start-Edge, Start+Edge, EndPoint+Edge, EndPoint-Edge, Lower, Lower);
				Face(Start, Start+Edge, EndPoint+Edge, EndPoint, Rim, FColor(250, 219, 155, Alpha / 2));
				Face(EndPoint-V(3,0), EndPoint-V(0,3), EndPoint+V(3,0), EndPoint+V(0,3), Rim, Gold);
			}
			Face(P(-Half, Top), P(Half, Top), P(Half, Low), P(-Half, Low), Upper, Lower);
			for (const float Side : {-1.f, 1.f})
			{
				const float End = Side * Half;
				const float Tip = End + Side * 6.f;
				const float Mid = (Top + Low) * .5f;
				Face(P(End, Top), P(Tip, Mid), P(End, Low), P(End, Low), Upper, Lower);
				Face(P(End, Top), P(Tip, Mid), P(Tip - Side * 2, Mid), P(End - Side, Top), Rim, Gold);
				Face(P(Tip, Mid), P(End, Low), P(End - Side, Low), P(Tip - Side * 2, Mid), Gold, Rim);
			}
			Face(P(-Half, Low), P(Half, Low), P(Half, Low+1), P(-Half, Low+1), Rim, Rim);
			Face(P(-4, Low), P(4, Low), P(0, 1), P(0, 1), Rim, Gold);
		}
		if (!Vertices.IsEmpty())
		{
			Flush();
		}
		return;
	}
	for (const auto& Entry : Active)
	{
		const MmoScreen::FOverheadVitals& Bar = Entry.Value->Vitals();
		// 바와 글을 따로 그리므로 같은 불투명도를 적용한다.
		Opacity = LayerOpacity * Entry.Value->GetRenderOpacity();
		if (Opacity <= 0.f || Bar.Health < 0.f || !Entry.Value->IsVisible())
		{
			continue;
		}
		if (Vertices.Num() > 64000)
		{
			Flush();
		}

		const bool bMana = Bar.Mana >= 0.f;
		const bool bFrame = Bar.bSelf || Bar.bTarget;
		const float Half = bFrame ? 40.f : 36.f;
		const V Origin = V(CastChecked<UCanvasPanelSlot>(Entry.Value->Slot)->GetPosition()) - V(0, bMana ? 12 : 7);
		const auto Rect = [&](float L, float T, float R, float B, FColor Upper, FColor Lower)
		{
			Face(Origin + V(L,T), Origin + V(R,T), Origin + V(R,B), Origin + V(L,B), Upper, Lower);
		};
		const float End = Half * (2.f * Bar.Health - 1.f);
		const float Height = bFrame ? 5.f : 4.f;
		const float Bottom = bMana ? 10.f : Height;
		Rect(-Half-2, -2, Half+2, Bottom+2, Shade, Shade);
		Rect(-Half-1, -1, Half+1, Bottom+1, bFrame ? Gold : FColor(147, 100, 66), FColor(95, 61, 37));
		Rect(-Half, 0, Half, Bottom, Deep, Shade);
		if (Bar.Trail > Bar.Health)
		{
			Rect(End, 0, Half * (2.f * Bar.Trail - 1.f), Height, Glint, FColor(235, 133, 52));
		}
		if (Bar.Health > 0.f)
		{
			Rect(-Half, 0, End, Height, FColor(236, 67, 44), FColor(102, 9, 15));
			Rect(-Half, 0, End, 1, FColor(255, 148, 93), FColor(236, 75, 47));
		}
		if (bMana && Bar.Mana > 0.f)
		{
			Rect(-Half, 6, Half * (2.f * Bar.Mana - 1.f), Bottom, FColor(113, 196, 252), FColor(31, 72, 145));
		}
		if (!bFrame)
		{
			continue;
		}
		// 자신의 마름모와, 대상의 이름과 바를 함께 묶는 꺾쇠는 색이 보이지 않아도 구별된다.
		const FVector2D Tag = Entry.Value->GetDesiredSize();
		const float Wide = FMath::Max(static_cast<float>(Tag.X) * .5f, Half) + 7.f;
		const float Tall = 7.f - static_cast<float>(Tag.Y);
		for (float Direction : {-1.f, 1.f})
		{
			const auto P = [&](float X, float Y) { return Origin + V(Direction * (Half + X), Bottom * .5f + Y); };
			if (Bar.bSelf)
			{
				Face(P(3,-7), P(9,0), P(3,7), P(-2,0), Shade, Shade);
				Face(P(3,-6), P(8,0), P(3,6), P(-1,0), Glint, Gold);
				Face(P(3,-4), P(6,0), P(3,4), P(1,0), FColor(133, 241, 255), FColor(25, 56, 99));
			}
			else
			{
				const auto Bracket = [&](float Grow, FColor Upper, FColor Lower)
				{
					const auto Side = [&](float In, float Out, float T, float B, FColor Top, FColor Low)
					{
						Face(Origin + V(Direction * (Wide + In - Grow), T - Grow), Origin + V(Direction * (Wide + Out + Grow), T - Grow),
							Origin + V(Direction * (Wide + Out + Grow), B + Grow), Origin + V(Direction * (Wide + In - Grow), B + Grow), Top, Low);
					};
					Side(4.f, 6.5f, Tall, Height + 3.f, Upper, Lower);
					Side(-3.f, 4.f, Tall, Tall + 2.5f, Upper, Upper);
					Side(-3.f, 4.f, Height + .5f, Height + 3.f, Lower, Lower);
				};
				Bracket(1.5f, Shade, Shade);
				Bracket(0.f, Glint, Gold);
			}
		}
	}
	if (!Vertices.IsEmpty())
	{
		Flush();
	}
}
