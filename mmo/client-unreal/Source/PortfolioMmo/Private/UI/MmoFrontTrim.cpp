#include "UI/MmoFrontTrim.h"

#include "Brushes/SlateRoundedBoxBrush.h"
#include "Protocol/MmoPackets.h"
#include "Rendering/DrawElements.h"
#include "Widgets/SLeafWidget.h"

namespace MmoFront
{
	class SMmoFrontTrim final : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SMmoFrontTrim) {}
		SLATE_END_ARGS()

		void Construct(const FArguments&, EMmoFrontTrim InKind)
		{
			Kind = InKind;
			SetCanTick(Kind == EMmoFrontTrim::Shade);
		}

		virtual FVector2D ComputeDesiredSize(float) const override
		{
			return Kind == EMmoFrontTrim::Badge ? FVector2D(60., 66.) : FVector2D(0., Kind == EMmoFrontTrim::Divider ? 32. : 0.);
		}

		virtual void Tick(const FGeometry&, double CurrentTime, float) override
		{
			Time = FMath::Fmod(CurrentTime, 120.);
			Invalidate(EInvalidateWidgetReason::Paint);
		}

		// 직업과 선택 여부는 목록이 바뀔 때만 받는다. 그림의 겹을 나눠 숫자와 이름을 덮지 않는다.
		void SetBadge(int32 InClass, bool bInPicked)
		{
			if (InClass != CharacterClass || bPicked != bInPicked)
			{
				CharacterClass = InClass;
				bPicked = bInPicked;
				Invalidate(EInvalidateWidgetReason::Paint);
			}
		}

		int32 DrawRow(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer) const
		{
			using V = FVector2f;
			const V Size(Geo.GetLocalSize());
			const float W = Size.X, H = Size.Y, Half = .5f * H;
			const bool bEmblem = Kind == EMmoFrontTrim::Emblem;
			const V Seal = bEmblem ? V(W * .5f, H * .38f) : V(48.f, Half);
			const bool bArcher = CharacterClass == portfolio::mmo::CHARACTER_CLASS_ARCHER;
			const bool bMage = CharacterClass == portfolio::mmo::CHARACTER_CLASS_MAGE;
			const bool bOccupied = CharacterClass != 0;
			const bool bActive = bPicked && bOccupied;
			const FLinearColor Metal = bEmblem && bActive ? FLinearColor(1.f, .84f, .55f, .9f) : FLinearColor(.73f, .52f, .27f, bActive ? .96f : bOccupied ? .6f : .22f);
			const FLinearColor Light = bEmblem && bActive ? FLinearColor(1.f, .96f, .86f) : FLinearColor(1.f, .84f, .55f, bActive ? 1.f : .78f);
			const auto Stroke = [&](TArray<V> Points, FLinearColor Color, float Width, int32 Band = 2)
			{
				FSlateDrawElement::MakeLines(Out, Layer + Band, Geo.ToPaintGeometry(), MoveTemp(Points),
					ESlateDrawEffect::None, Color, true, Width);
			};
			if (bActive && !bEmblem)
			{
				// 고른 줄: 왼쪽에서 번지는 금빛과 위아래의 가는 선. 창의 탭과 같은 표시다.
				TArray<FSlateGradientStop> Warm;
				Warm.Emplace(V(0,0), FLinearColor(.62f, .33f, .09f, .5f));
				Warm.Emplace(V(W * .8f,0), FLinearColor(.62f, .33f, .09f, 0.f));
				FSlateDrawElement::MakeGradient(Out, Layer, Geo.ToPaintGeometry(), MoveTemp(Warm), Orient_Vertical);
				for (const float Y : { 1.f, H - 1.f })
				{
					Stroke({ V(0,Y), V(W,Y) }, Light, 2.f);
				}
			}
			// 왼쪽은 직업의 문장. 빈 칸은 고리만 남긴다.
			const auto Ring = [&](float Radius, FLinearColor Color, float Width, int32 Band)
			{
				TArray<V> Points;
				Points.Reserve(33);
				for (int32 Step = 0; Step <= 32; ++Step)
				{
					const float Angle = Step * (UE_PI / 16.f);
					Points.Add(Seal + Radius * V(FMath::Cos(Angle), FMath::Sin(Angle)));
				}
				Stroke(MoveTemp(Points), Color, Width, Band);
			};
			Ring(26.f, Metal, 1.5f, 2);
			if (!bOccupied)
			{
				return Layer + 2;
			}
			for (float S : { -1.f, 1.f })
			{
				const auto P = [&](float X, float Y) { return Seal + V(X * S, Y); };
				if (bArcher)
				{
					Stroke({ P(0,-11), P(8,-9), P(12,-4), P(17,-3), P(0,9) }, Light, 2.f);
					Stroke({ P(0,-17), P(3,-10), P(0,-12) }, Light, 1.5f);
					Stroke({ P(0,14), P(3,16), P(3,11) }, Metal, 1.6f);
				}
				else if (bMage)
				{
					Stroke({ P(0,-18), P(7,-7), P(0,3) }, Light, 2.f);
					Stroke({ P(15,-11), P(11,-2), P(0,6) }, Light, 1.8f);
					Stroke({ P(9,5), P(3,9), P(0,17) }, Metal, 2.f);
				}
				else
				{
					Stroke({ P(0,-18), P(3,-11), P(2,5), P(0,8) }, Light, 2.f);
					Stroke({ P(6,-9), P(16,-12), P(11,-4), P(6,0) }, Metal, 2.f);
					Stroke({ P(0,6), P(9,5), P(12,8) }, Light, 2.f);
					Stroke({ P(0,12), P(3,15), P(0,18) }, Light, 1.6f);
				}
			}
			Stroke({ Seal + V(0,bMage ? -10.f : bArcher ? -15.f : 7.f),
				Seal + V(0,bMage ? -4.f : bArcher ? 14.f : 14.f) }, Light, bMage ? 3.4f : 1.9f);
			return Layer + 2;
		}

		virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geo, const FSlateRect&, FSlateWindowElementList& Out,
			int32 Layer, const FWidgetStyle&, bool) const override
		{
			using V = FVector2f;
			const V Size(Geo.GetLocalSize());
			const V Center = Size * .5f;
			const auto Gold = [&](TArray<V> Points, float A, float Width)
			{
				FSlateDrawElement::MakeLines(Out, Layer + 2, Geo.ToPaintGeometry(), MoveTemp(Points), ESlateDrawEffect::None,
					FLinearColor(1.f, .61f, .22f, A), true, Width);
			};
			if (Kind == EMmoFrontTrim::Badge || Kind == EMmoFrontTrim::Emblem)
			{
				return DrawRow(Geo, Out, Layer);
			}
			if (Kind == EMmoFrontTrim::Divider)
			{
				// 가운데의 작은 마름모에서 양쪽으로 옅어지는 선.
				for (float Side : { -1.f, 1.f })
				{
					const auto P = [&](float X, float Y) { return Center + V(Side * X, Y); };
					Gold({ P(0,-4), P(4,0), P(0,4) }, 1.f, 2.f);
					Gold({ P(12,0), P(Center.X * .55f,0) }, .6f, 1.2f);
					Gold({ P(Center.X * .55f,0), P(Center.X,0) }, .25f, 1.2f);
				}
				return Layer + 2;
			}

			TArray<FSlateGradientStop> Shade;
			Shade.Emplace(V(Size.X * .48f, 0), FLinearColor::Transparent);
			Shade.Emplace(V(Size.X * .74f, 0), FLinearColor(.001f, .004f, .011f, .66f));
			Shade.Emplace(V(Size.X, 0), FLinearColor(.001f, .003f, .009f, .73f));
			FSlateDrawElement::MakeGradient(Out, Layer, Geo.ToPaintGeometry(), MoveTemp(Shade), Orient_Vertical);
			// 석양 앞에서 천천히 올라와 사라지는 작은 불씨. 글자를 가리지 않게 왼쪽에만 둔다.
			for (int32 I = 0; I < 52; ++I)
			{
				const float Phase = FMath::Frac(Time * (5 + I % 7) / 120.f + I * .618f);
				const float X = Size.X * (.012f + .59f * FMath::Frac(I * .382f)) + 17.f * FMath::Sin(Phase * 7.f + I);
				const V P(X, Size.Y * (1.f - Phase * (.34f + .46f * FMath::Frac(I * .79f))));
				const float Glow = FMath::Sin(Phase * PI) * (.52f + .3f * FMath::Sin(I + Phase * 18.f));
				Gold({ P, P + V(1.f, -2.f) }, Glow * .14f, 7.f);
				Gold({ P, P + V(1.f, -2.f) }, Glow, 1.4f + (I % 3) * .55f);
			}
			return Layer + 2;
		}

	private:
		EMmoFrontTrim Kind = EMmoFrontTrim::Shade;
		float Time = 0.f;
		int32 CharacterClass = 0;
		bool bPicked = false;
	};
}

TSharedRef<SWidget> UMmoFrontTrim::RebuildWidget()
{
	TSharedRef<MmoFront::SMmoFrontTrim> Widget = SNew(MmoFront::SMmoFrontTrim, Kind);
	Trim = Widget;
	UpdateBadge();
	return Widget;
}

void UMmoFrontTrim::SetCharacterClass(int32 InClass)
{
	CharacterClass = InClass;
	UpdateBadge();
}

void UMmoFrontTrim::SetPicked(bool bInPicked)
{
	bPicked = bInPicked;
	UpdateBadge();
}

void UMmoFrontTrim::UpdateBadge()
{
	if (TSharedPtr<MmoFront::SMmoFrontTrim> Widget = Trim.Pin())
	{
		Widget->SetBadge(CharacterClass, bPicked);
	}
}
