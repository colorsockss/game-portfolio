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
			const V Seal(W - 42.f, Half);
			const V Number(48.f, Half);
			const bool bArcher = CharacterClass == portfolio::mmo::CHARACTER_CLASS_ARCHER;
			const bool bMage = CharacterClass == portfolio::mmo::CHARACTER_CLASS_MAGE;
			const bool bOccupied = CharacterClass != 0;
			const bool bActive = bPicked && bOccupied;
			const FLinearColor Ink(.009f, .008f, .012f, .92f);
			const FLinearColor Metal(.73f, .39f, .12f, bActive ? .96f : bOccupied ? .69f : .32f);
			const FLinearColor Light(1.f, .78f, .39f, bActive ? 1.f : bOccupied ? .82f : .38f);
			FLinearColor Silk = bMage ? FLinearColor(.044f, .124f, .26f) :
				bArcher ? FLinearColor(.016f, .146f, .094f) : FLinearColor(.24f, .027f, .024f);
			if (!bActive)
			{
				Silk *= bOccupied ? .56f : 0.f;
			}
			const auto Stroke = [&](TArray<V> Points, FLinearColor Color, float Width, int32 Band = 2)
			{
				FSlateDrawElement::MakeLines(Out, Layer + Band, Geo.ToPaintGeometry(), MoveTemp(Points),
					ESlateDrawEffect::None, Color, true, Width);
			};
			// 바탕은 양끝에만 짙은 색을 넣고 두 줄 글자가 오는 구간은 비운다.
			TArray<FSlateGradientStop> Fabric;
			Fabric.Emplace(V(2,0), Silk.CopyWithNewOpacity(bActive ? .87f : .5f));
			Fabric.Emplace(V(73,0), Ink.CopyWithNewOpacity(.26f));
			Fabric.Emplace(V(111,0), FLinearColor::Transparent);
			Fabric.Emplace(V(W-95,0), FLinearColor::Transparent);
			Fabric.Emplace(V(W-48,0), Silk.CopyWithNewOpacity(bActive ? .85f : .56f));
			Fabric.Emplace(V(W-1,0), Ink);
			FSlateDrawElement::MakeGradient(Out, Layer,
				Geo.ToPaintGeometry(Size - V(4,4), FSlateLayoutTransform(V(2,2))), MoveTemp(Fabric), Orient_Vertical);
			for (float S : { -1.f, 1.f })
			{
				const auto N = [&](float X, float Y) { return Number + V(S * X, Y); };
				Stroke({ N(0,-32), N(25,0), N(0,32) }, Ink, 5.f, 1);
				Stroke({ N(0,-32), N(25,0), N(0,32) }, Metal, 2.f);
				Stroke({ N(11,-17), N(19,0), N(11,17) }, Light, 1.f);
				Stroke({ N(0,S*19), N(4,S*24), N(0,S*29), N(-4,S*24), N(0,S*19) }, Light, 1.5f);
				const float Border = Half + S * (Half - 5.f);
				Stroke({ V(6,Border - S*12), V(18,Border), V(bActive ? 107.f : 33.f,Border) }, Metal, 1.35f);
				Stroke({ V(W-6,Border - S*12), V(W-18,Border), V(W-(bActive ? 102.f : 33.f),Border) }, Metal, 1.35f);
				if (bActive)
				{
					Stroke({ V(4,Border), V(W-4,Border) }, FLinearColor(.94f,.66f,.19f,.34f), 1.f);
					Stroke({ V(12,Half+S*15), V(21,Half), V(12,Half+S*8), V(7,Half+S*11) }, Light, 2.f);
					Stroke({ V(10,Half+S*3), V(16,Half) }, Light, 3.f);
				}
			}
			if (!bOccupied || W < 360.f)
			{
				return Layer + 2;
			}

			// 오른쪽은 줄 번호보다 작은 원형 칠보 문장이다. 가로 폭을 고정해 긴 이름에 자리를 내준다.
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
			static const FSlateRoundedBoxBrush Enamel(FLinearColor::White, 26.f);
			FSlateDrawElement::MakeBox(Out, Layer + 1, Geo.ToPaintGeometry(V(52,52), FSlateLayoutTransform(Seal - V(26,26))),
				&Enamel, ESlateDrawEffect::None, Ink);
			Ring(26.f, Metal, 2.f, 2);
			Ring(22.5f, FLinearColor(.64f,.39f,.14f,.5f), 1.f, 2);
			for (float S : { -1.f, 1.f })
			{
				const auto P = [&](float X, float Y) { return Seal + V(X * S, Y); };
				Stroke({ P(0,S*23), P(5,S*29), P(0,S*36), P(-5,S*29), P(0,S*23) }, Light, 1.5f);
				Stroke({ P(0,S*27), P(0,S*32) }, Metal, 2.6f);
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
			if (Kind == EMmoFrontTrim::Badge)
			{
				return DrawRow(Geo, Out, Layer);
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
