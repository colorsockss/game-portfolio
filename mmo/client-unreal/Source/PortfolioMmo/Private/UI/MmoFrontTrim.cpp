#include "UI/MmoFrontTrim.h"

#include "Rendering/DrawElements.h"
#include "Widgets/SLeafWidget.h"

namespace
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
			if (Kind == EMmoFrontTrim::Badge)
			{
				for (float Side : { -1.f, 1.f })
				{
					const auto P = [&](float X, float Y) { return Center + V(Side * X, Y); };
					Gold({ P(0, -31), P(26, 0), P(0, 31) }, .76f, 1.5f);
					Gold({ P(16, -12), P(21, 0), P(16, 12) }, .42f, 1.f);
					Gold({ P(0, -21), P(0, -26) }, .92f, 3.f);
					Gold({ P(0, 21), P(0, 26) }, .92f, 3.f);
				}
				return Layer + 2;
			}
			if (Kind == EMmoFrontTrim::Divider)
			{
				for (float Side : { -1.f, 1.f })
				{
					const auto P = [&](float X, float Y) { return Center + V(Side * X, Y); };
					Gold({ P(0,-10), P(10,0), P(0,10) }, .9f, 1.6f);
					Gold({ P(0,-4), P(4,0), P(0,4) }, 1.f, 3.f);
					Gold({ P(14,0), P(21,-4), P(28,0), P(21,4), P(14,0) }, .85f, 1.6f);
					Gold({ P(28,0), P(Center.X-8,0) }, .65f, 1.4f);
					Gold({ P(42,4), P(Center.X*.76f,4) }, .32f, 1.f);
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
	};
}

TSharedRef<SWidget> UMmoFrontTrim::RebuildWidget()
{
	return SNew(SMmoFrontTrim, Kind);
}
