#include "UI/MmoHudTrim.h"

#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SLeafWidget.h"

namespace
{
	// 외곽선과 보석의 각 면을 하나의 정점 목록에 쌓는다. 글자와 쿨다운은 아래 위젯이 그린다.
	class SMmoHudTrim final : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SMmoHudTrim) {}
		SLATE_END_ARGS()

		void Construct(const FArguments&, EMmoTrim InKind)
		{
			Kind = InKind;
			SetCanTick(false);
		}

		virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }

		virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geo, const FSlateRect&, FSlateWindowElementList& Out,
			int32 Layer, const FWidgetStyle& Style, bool) const override
		{
			using V = FVector2f;
			const V Size(Geo.GetLocalSize());
			const float W = Size.X;
			const float H = Size.Y;
			if (W < 8 || H < 8)
			{
				return Layer;
			}
			TArray<FSlateVertex> Vertices;
			TArray<SlateIndex> Indices;
			Vertices.Reserve(240);
			Indices.Reserve(360);
			const auto Vertex = [&](V P, FColor Color)
			{
				Color.A = FMath::RoundToInt(Color.A * Style.GetColorAndOpacityTint().A);
				Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Geo.GetAccumulatedRenderTransform(), P, V(.5f, .5f), Color));
			};
			const auto Face = [&](V A, V B, V C, V D, FColor Top, FColor Bottom)
			{
				const int32 I = Vertices.Num();
				Vertex(A, Top);
				Vertex(B, Top);
				Vertex(C, Bottom);
				Vertex(D, Bottom);
				for (int32 Offset : { 0, 1, 2, 2, 3, 0 })
				{
					Indices.Add(I + Offset);
				}
			};
			const FColor Shadow(18, 14, 18), Bronze(110, 63, 28), Gold(214, 161, 85), Glint(255, 232, 172);
			const auto Jewel = [&](V Center, float X, float Y, FColor Light, FColor Dark)
			{
				const V Left = Center - V(X, 0), Right = Center + V(X, 0);
				Face(Center - V(0, Y), Right, Center + V(0, Y), Left, Light, Dark);
				Face(Center - V(0, Y), Center, Center + V(0, Y), Left, Glint, Light);
			};
			if (Kind == EMmoTrim::Vitals)
			{
				// 두 줄의 양 끝을 닫고, 비워 둔 왼쪽 여백에 날개 달린 방패와 루비를 얹는다.
				const float Mid = H * .5f;
				for (float Y : { 0.f, Mid - 1.f, H - 2.f })
				{
					Face({28,Y}, {W-8,Y}, {W-4,Y+2}, {28,Y+2}, Gold, Bronze);
				}
				Face({W-10,0}, {W,Mid}, {W-10,H}, {W-6,Mid}, Gold, Bronze);
				Jewel({W-6,Mid}, 5, 8, Gold, Bronze);
				for (float Side : { -1.f, 1.f })
				{
					for (int32 I = 0; I < 3; ++I)
					{
						const float Y = 4 + I*7;
						const float End = 31 + Side*(31-I*4);
						Face({31,Y+5}, {End,Y}, {End-Side*6,Y+8}, {31,Y+18}, Glint, Bronze);
					}
				}
				Jewel({31,Mid}, 22, Mid+5, Gold, Bronze);
				Face({31,1}, {50,11}, {31,H+2}, {12,11}, FColor(84,94,109), Shadow);
				Jewel({31,Mid-2}, 13, 20, Gold, Bronze);
				Face({31,6}, {41,Mid-2}, {31,H-10}, {21,Mid-2}, FColor(255,64,36), FColor(63,6,26));
				Face({31,8}, {31,Mid}, {26,Mid+2}, {23,Mid-3}, Glint, FColor(207,27,15));
			}
			else
			{
				const bool bMap = Kind == EMmoTrim::Compass;
				const float Length = bMap ? 31 : 17;
				for (float X : { 0.f, W })
				{
					for (float Y : { 0.f, H })
					{
						const auto P = [=](float U, float T) { return V(X + (X ? -U : U), Y + (Y ? -T : T)); };
						Face(P(0,0), P(Length,0), P(6,6), P(0,Length), Shadow, Bronze);
						Face(P(1,1), P(Length,1), P(Length-5,3), P(1,4), Glint, Bronze);
						Face(P(1,1), P(4,3), P(3,Length-5), P(1,Length), Gold, Bronze);
						Jewel(P(5,5), 3, 3, Glint, Bronze);
						if (bMap)
						{
							Face(P(6,19), P(19,6), P(22,6), P(6,22), Gold, Bronze);
						}
					}
				}
				if (bMap)
				{
					Jewel({W*.5f,3}, 15, 8, Gold, Bronze);
					Jewel({W*.5f,3}, 5, 10, Glint, FColor(78,115,134));
				}
			}
			const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
			const FSlateResourceHandle Handle = FSlateApplication::Get().GetRenderer()->GetResourceHandle(*White);
			FSlateDrawElement::MakeCustomVerts(Out, Layer, Handle, Vertices, Indices, nullptr, 0, 0);
			return Layer;
		}

	private:
		EMmoTrim Kind = EMmoTrim::Slot;
	};
}

TSharedRef<SWidget> UMmoHudTrim::RebuildWidget()
{
	return SNew(SMmoHudTrim, Kind);
}
