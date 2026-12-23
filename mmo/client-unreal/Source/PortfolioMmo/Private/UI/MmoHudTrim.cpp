#include "UI/MmoHudTrim.h"

#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SLeafWidget.h"

namespace
{
	// 브러시로 그릴 수 없는 그러데이션(그림자, 녹는 끝)만 정점으로 그린다. 장식은 두지 않고 가는 선 하나로 판을 가른다.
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

		virtual FVector2D ComputeDesiredSize(float) const override
		{
			return Kind == EMmoTrim::Bearing ? FVector2D(22., 22.) : FVector2D::ZeroVector;
		}

		virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geo, const FSlateRect&, FSlateWindowElementList& Out,
			int32 Layer, const FWidgetStyle& Style, bool) const override
		{
			using V = FVector2f;
			const V Size(Geo.GetLocalSize());
			const float W = Size.X;
			const float H = Size.Y;
			if (Kind == EMmoTrim::None || W < 8 || H < 8)
			{
				return Layer;
			}
			TArray<FSlateVertex> Vertices;
			TArray<SlateIndex> Indices;
			const auto Quad = [&](const V (&Points)[4], const FColor (&Colors)[4])
			{
				const int32 First = Vertices.Num();
				for (int32 Index = 0; Index < 4; ++Index)
				{
					FColor Color = Colors[Index];
					Color.A = FMath::RoundToInt(Color.A * Style.GetColorAndOpacityTint().A);
					Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Geo.GetAccumulatedRenderTransform(), Points[Index], V(.5f, .5f), Color));
				}
				for (int32 Offset : { 0, 1, 2, 2, 3, 0 })
				{
					Indices.Add(First + Offset);
				}
			};
			const auto Down = [&](float L, float T, float R, float B, FColor Top, FColor Bottom)
			{
				Quad({ { L, T }, { R, T }, { R, B }, { L, B } }, { Top, Top, Bottom, Bottom });
			};
			const auto Across = [&](float L, float T, float R, float B, FColor Left, FColor Right)
			{
				Quad({ { L, T }, { R, T }, { R, B }, { L, B } }, { Left, Right, Right, Left });
			};
			const auto Gem = [&](V Center, float Radius, FColor Top, FColor Bottom)
			{
				Quad({ Center - V(0, Radius), Center + V(Radius, 0), Center + V(0, Radius), Center - V(Radius, 0) }, { Top, Bottom, Bottom, Top });
			};
			const auto Fade = [](FColor Color) { Color.A = 0; return Color; };
			const FColor Gold(226, 190, 126), Line(168, 152, 122, 92), Shade(0, 0, 0, 150);
			const FColor PanelTop(27, 28, 32, 246), PanelBottom(12, 13, 15, 250), Sheen(150, 126, 86, 26);

			if (Kind == EMmoTrim::Bearing)
			{
				const V C = Size * .5f;
				const FColor Ink(10, 9, 12), Bright(255, 252, 236), Dim(188, 206, 222);
				for (const float Side : { -1.f, 1.f })
				{
					const auto P = [&](float X, float Y) { return C + V(X * Side, Y); };
					const FColor Tone = Side < 0.f ? Bright : Dim;
					Quad({ P(0, -11), P(9.6f, 9.2f), P(0, 5.5f), P(0, 0) }, { Ink, Ink, Ink, Ink });
					Quad({ P(0, -8.4f), P(7.2f, 6.8f), P(0, 3.6f), P(0, 0) }, { Tone, Tone, Tone, Tone });
				}
			}
			else if (Kind == EMmoTrim::Window)
			{
				constexpr float S = 30.f;
				const FColor Clear = Fade(Shade);
				Down(0, -S, W, 0, Clear, Shade);
				Down(0, H, W, H + S, Shade, Clear);
				Across(-S, 0, 0, H, Clear, Shade);
				Across(W, 0, W + S, H, Shade, Clear);
				// 네 귀는 안쪽 꼭짓점만 짙다. 대각선이 그 꼭짓점을 지나야 고르게 퍼진다.
				for (const float X : { 0.f, W })
				{
					for (const float Y : { 0.f, H })
					{
						const float U = X > 0.f ? X + S : -S, T = Y > 0.f ? Y + S : -S;
						Quad({ { X, Y }, { U, Y }, { U, T }, { X, T } }, { Shade, Clear, Clear, Clear });
					}
				}
				Down(0, 0, W, H, PanelTop, PanelBottom);
				Down(0, 0, W, FMath::Min(110.f, H * .5f), Sheen, Fade(Sheen));
				Down(0, H - 1.f, W, H, Line, Line);
				Down(0, 0, 1.f, H, Line, Line);
				Down(W - 1.f, 0, W, H, Line, Line);
				Down(0, 0, W, 1.f, Line, Line);
				// 창의 머리를 알리는 금빛 선은 가운데에서 양 끝으로 녹는다.
				Across(0, -1.f, W * .5f, 1.f, Fade(Gold), Gold);
				Across(W * .5f, -1.f, W, 1.f, Gold, Fade(Gold));
			}
			else if (Kind == EMmoTrim::Side || Kind == EMmoTrim::Left || Kind == EMmoTrim::Right)
			{
				// 노치 쪽 안전 영역의 바깥까지 채운다.
				constexpr float Reach = 600.f;
				const bool bSide = Kind == EMmoTrim::Side;
				const float Soft = bSide ? 22.f : 90.f;
				const float Top = bSide ? 0.f : -Reach, Bottom = bSide ? H : H + Reach;
				const bool bLeft = Kind == EMmoTrim::Left;
				const auto X = [=](float In) { return bLeft ? W - In : In; };
				const FColor High = bSide ? PanelTop : PanelBottom, Low = PanelBottom;
				Quad({ { X(-Soft), Top }, { X(0), Top }, { X(0), Bottom }, { X(-Soft), Bottom } }, { Fade(High), High, Low, Fade(Low) });
				Quad({ { X(0), Top }, { X(W + Reach), Top }, { X(W + Reach), Bottom }, { X(0), Bottom } }, { High, High, Low, Low });
				if (bSide)
				{
					Down(0, 0, W + Reach, FMath::Min(110.f, H * .5f), Sheen, Fade(Sheen));
					Across(-Soft, 0, W * .6f, 1.5f, Fade(Gold), Gold);
					Across(W * .6f, 0, W + Reach, 1.5f, Gold, Fade(Gold));
					Across(-Soft, H - 1.f, W * .5f, H, Fade(Line), Line);
					Across(W * .5f, H - 1.f, W + Reach, H, Line, Line);
				}
			}
			else if (Kind == EMmoTrim::Bar || Kind == EMmoTrim::Boss)
			{
				FColor Edge = Gold;
				Edge.A = 170;
				for (const float X : { -4.f, W + 2.f })
				{
					Down(X, -3.f, X + 2.f, H + 3.f, Gold, Edge);
				}
				Across(-2.f, -2.f, W * .5f, -1.f, Edge, Fade(Edge));
				Across(W * .5f, -2.f, W + 2.f, -1.f, Fade(Edge), Edge);
				Across(-2.f, H + 1.f, W * .5f, H + 2.f, Edge, Fade(Edge));
				Across(W * .5f, H + 1.f, W + 2.f, H + 2.f, Fade(Edge), Edge);
				if (Kind == EMmoTrim::Boss)
				{
					for (const float X : { -13.f, W + 13.f })
					{
						Gem({ X, H * .5f }, 9.f, Gold, FColor(122, 86, 44));
						Gem({ X, H * .5f }, 6.5f, FColor(214, 46, 34), FColor(86, 10, 16));
					}
					for (const float Part : { .25f, .5f, .75f })
					{
						Down(Part * W - .5f, 2.f, Part * W + .5f, H - 2.f, FColor(0, 0, 0, 130), FColor(0, 0, 0, 130));
					}
				}
			}
			else if (Kind == EMmoTrim::Band)
			{
				const FColor Ink(7, 7, 9, 214);
				Across(0, 0, W * .3f, H, Fade(Ink), Ink);
				Across(W * .3f, 0, W * .7f, H, Ink, Ink);
				Across(W * .7f, 0, W, H, Ink, Fade(Ink));
				for (const float Y : { 0.f, H - 1.f })
				{
					Across(W * .1f, Y, W * .5f, Y + 1.f, Fade(Gold), Gold);
					Across(W * .5f, Y, W * .9f, Y + 1.f, Gold, Fade(Gold));
				}
			}
			else if (Kind == EMmoTrim::Circle)
			{
				const V C = Size * .5f;
				const float R = FMath::Min(W, H) * .5f;
				constexpr int32 Sides = 72;
				const auto At = [&](float Turn, float Radius) { return C + V(FMath::Cos(Turn), FMath::Sin(Turn)) * Radius; };
				const auto Ring = [&](float In, float Out, FColor Inner, FColor Outer)
				{
					for (int32 Side = 0; Side < Sides; ++Side)
					{
						const float A = Side * UE_TWO_PI / Sides, B = (Side + 1) * UE_TWO_PI / Sides;
						Quad({ At(A, In), At(A, Out), At(B, Out), At(B, In) }, { Inner, Outer, Outer, Inner });
					}
				};
				const FColor Ember(255, 150, 60, 74), Ink(6, 6, 8, 170);
				Ring(0.f, R, Ink, Fade(Ink));
				Ring(0.f, R * .72f, Ember, Fade(Ember));
				FColor Bright = Gold, Dim = Gold;
				Bright.A = 190;
				Dim.A = 84;
				Ring(R * .96f, R * .96f + 1.5f, Bright, Bright);
				Ring(R * .88f, R * .88f + 1.f, Dim, Dim);
				Ring(R * .62f, R * .62f + 1.5f, Bright, Bright);
				// 두 고리 사이의 눈금과 엇갈린 두 네모가 문양을 이룬다.
				for (int32 Tick = 0; Tick < 48; ++Tick)
				{
					const float A = Tick * UE_TWO_PI / 48.f;
					const V Side = V(-FMath::Sin(A), FMath::Cos(A)) * .7f;
					const float Low = Tick % 4 == 0 ? R * .80f : R * .85f;
					Quad({ At(A, Low) - Side, At(A, R * .88f) - Side, At(A, R * .88f) + Side, At(A, Low) + Side }, { Fade(Dim), Dim, Dim, Fade(Dim) });
				}
				for (int32 Corner = 0; Corner < 8; ++Corner)
				{
					const V From = At(Corner * UE_PI / 4.f, R * .88f), To = At((Corner + 2) * UE_PI / 4.f, R * .88f);
					const V Along = (To - From).GetSafeNormal();
					const V Side = V(-Along.Y, Along.X) * .6f;
					Quad({ From - Side, To - Side, To + Side, From + Side }, { Dim, Dim, Dim, Dim });
				}
				for (int32 Corner = 0; Corner < 4; ++Corner)
				{
					Gem(At(Corner * UE_PI / 2.f, R * .96f), 6.f, Gold, FColor(150, 104, 52));
				}
			}
			else if (Kind == EMmoTrim::Notice)
			{
				const FColor Ink(8, 8, 10, 196);
				Across(0, 0, 70.f, H, Fade(Ink), Ink);
				Across(70.f, 0, W, H, Ink, Ink);
				Down(W - 2.f, 0, W, H, Gold, Gold);
			}
			else
			{
				const FColor Ink(7, 8, 10, 170);
				constexpr float End = 60.f;
				Across(-End, -7.f, 0, H + 7.f, Fade(Ink), Ink);
				Across(0, -7.f, W, H + 7.f, Ink, Ink);
				Across(W, -7.f, W + End, H + 7.f, Ink, Fade(Ink));
				Across(-End, -8.f, W * .5f, -7.f, Fade(Line), Line);
				Across(W * .5f, -8.f, W + End, -7.f, Line, Fade(Line));
			}
			const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
			const FSlateResourceHandle Handle = FSlateApplication::Get().GetRenderer()->GetResourceHandle(*White);
			FSlateDrawElement::MakeCustomVerts(Out, Layer, Handle, Vertices, Indices, nullptr, 0, 0);
			return Layer;
		}

	private:
		EMmoTrim Kind = EMmoTrim::Window;
	};
}

TSharedRef<SWidget> UMmoHudTrim::RebuildWidget()
{
	return SNew(SMmoHudTrim, Kind);
}
