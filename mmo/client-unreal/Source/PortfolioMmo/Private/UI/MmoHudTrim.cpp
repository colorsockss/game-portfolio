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

		void SetBurst(float InAge, const FLinearColor& InColor, const FSlateBrush& InBroken)
		{
			if (Age >= BurstSeconds && InAge >= BurstSeconds)
			{
				return;
			}
			Age = InAge;
			BurstTone = InColor;
			Broken = InBroken;
			Invalidate(EInvalidateWidgetReason::Paint);
		}

		void SetCharge(float InCharge)
		{
			if (Charge != InCharge)
			{
				if (Kind == EMmoTrim::Dial && InCharge <= 0.f)
				{
					ReadyAt = FPlatformTime::Seconds();
					RegisterActiveTimer(0.f, FWidgetActiveTimerDelegate::CreateLambda([this](double, float)
					{
						Invalidate(EInvalidateWidgetReason::Paint);
						return FPlatformTime::Seconds() - ReadyAt < ReadySeconds ? EActiveTimerReturnType::Continue : EActiveTimerReturnType::Stop;
					}));
				}
				Charge = InCharge;
				Invalidate(EInvalidateWidgetReason::Paint);
			}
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
			const FColor PanelTop(27, 28, 32), PanelBottom(12, 13, 15), Sheen(150, 126, 86, 26);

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
					// Slate의 정점은 가장자리를 다듬지 않아 돌아간 화살표가 계단으로 깨진다. 변마다 한 화소 폭으로 사라지는 띠를 덧댄다.
					const auto Soften = [&](V A, V B, const FColor& Color)
					{
						V Out(A.Y - B.Y, B.X - A.X);
						Out = Out.GetSafeNormal() * (V::DotProduct(Out, A - P(3.f, 2.5f)) < 0.f ? -1.2f : 1.2f);
						Quad({ A, B, B + Out, A + Out }, { Color, Color, Fade(Color), Fade(Color) });
					};
					Soften(P(0, -11), P(9.6f, 9.2f), Ink);
					Soften(P(9.6f, 9.2f), P(0, 5.5f), Ink);
					Soften(P(0, -8.4f), P(7.2f, 6.8f), Tone);
					Soften(P(7.2f, 6.8f), P(0, 3.6f), Tone);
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
				// Slate의 정점은 가장자리를 다듬지 않는다. 선의 안팎을 한 화소씩 옅게 풀지 않으면 원과 빗금이 계단으로 깨진다.
				const auto Trace = [&](float Radius, float Width, const FColor& Color)
				{
					Ring(Radius - .9f, Radius, Fade(Color), Color);
					Ring(Radius, Radius + Width - .5f, Color, Color);
					Ring(Radius + Width - .5f, Radius + Width + .4f, Color, Fade(Color));
				};
				Trace(R * .96f, 1.5f, Bright);
				Trace(R * .88f, .8f, Dim);
				Trace(R * .62f, 1.5f, Bright);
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
					const V Side = V(-Along.Y, Along.X) * 1.2f;
					Quad({ From - Side, To - Side, To, From }, { Fade(Dim), Fade(Dim), Dim, Dim });
					Quad({ From, To, To + Side, From + Side }, { Dim, Dim, Fade(Dim), Fade(Dim) });
				}
				for (int32 Corner = 0; Corner < 4; ++Corner)
				{
					Gem(At(Corner * UE_PI / 2.f, R * .96f), 6.f, Gold, FColor(150, 104, 52));
				}
			}
			else if (Kind == EMmoTrim::Dial)
			{
				const V C = Size * .5f;
				// 네모 칸의 테두리까지 닿는 바늘. 한 바퀴를 32로 나누면 네 귀가 정확히 걸린다.
				const auto At = [&](float Turn)
				{
					const V Way(FMath::Sin(Turn * UE_TWO_PI), -FMath::Cos(Turn * UE_TWO_PI));
					return C + Way * (FMath::Min(W, H) * .5f - 1.f) / FMath::Max(FMath::Abs(Way.X), FMath::Abs(Way.Y));
				};
				const float Hand = 1.f - Charge;
				constexpr int32 Steps = 32;
				if (Charge > 0.f)
				{
					const FColor Dusk(0, 0, 0, 172);
					for (int32 Step = FMath::FloorToInt(Hand * Steps); Step < Steps; ++Step)
					{
						Quad({ C, At(FMath::Max(Hand, Step / float(Steps))), At((Step + 1) / float(Steps)), C }, { Dusk, Dusk, Dusk, Dusk });
					}
					// 어둠을 걷는 바늘: 흰 선과, 막 지나온 쪽에 남는 빛.
					const V Tip = At(Hand), Way = (Tip - C).GetSafeNormal(), Side = V(-Way.Y, Way.X);
					const FColor Core(255, 246, 220, 235), Glow(255, 214, 140, 96);
					Quad({ C, C - Side * 2.f, Tip - Side * 9.f, Tip }, { Fade(Glow), Fade(Glow), Fade(Glow), Glow });
					Quad({ C - Side * .4f, Tip - Side * .9f, Tip + Side * .9f, C + Side * .4f }, { Fade(Core), Core, Core, Fade(Core) });
				}
				else if (const float Left = 1.f - static_cast<float>((FPlatformTime::Seconds() - ReadyAt) / ReadySeconds); Left > 0.f)
				{
					FColor Bright(255, 240, 206), Inner = Fade(Bright);
					Bright.A = FMath::RoundToInt(235.f * Left * Left);
					Inner.A = FMath::RoundToInt(120.f * Left * Left * Left);
					for (int32 Step = 0; Step < Steps; ++Step)
					{
						const V A = At(Step / float(Steps)), B = At((Step + 1) / float(Steps));
						Quad({ FMath::Lerp(C, A, .45f), A, B, FMath::Lerp(C, B, .45f) }, { Inner, Bright, Bright, Inner });
						Quad({ C, FMath::Lerp(C, A, .45f), FMath::Lerp(C, B, .45f), C }, { Inner, Inner, Inner, Inner });
					}
				}
			}
			else if (Kind == EMmoTrim::Burst)
			{
				return Age < BurstSeconds || Charge > 0.f ? PaintBurst(Geo, Out, Layer) : Layer;
			}
			else if (Kind == EMmoTrim::Soft || Kind == EMmoTrim::SoftRight)
			{
				const FColor Ink(4, 5, 7, 190);
				const bool bRight = Kind == EMmoTrim::SoftRight;
				const float Reach = 30.f, Feather = 12.f;
				const float L = bRight ? -46.f : -Reach, Rt = bRight ? W + Reach : W + 46.f;
				const FColor Near = bRight ? Fade(Ink) : Ink, Far = bRight ? Ink : Fade(Ink);
				Across(L, 0, Rt, H, Near, Far);
				Quad({ { L, -Feather }, { Rt, -Feather }, { Rt, 0 }, { L, 0 } }, { Fade(Ink), Fade(Ink), Far, Near });
				Quad({ { L, H }, { Rt, H }, { Rt, H + Feather }, { L, H + Feather } }, { Near, Far, Fade(Ink), Fade(Ink) });
				// 화면 끝(노치의 안전 영역 바깥)까지 잇는다. 여백에서 멈추면 받침이 칼로 자른 듯 끊긴다.
				const float Rim = bRight ? Rt : L - 600.f;
				Across(Rim, 0, Rim + 600.f, H, Ink, Ink);
				Down(Rim, -Feather, Rim + 600.f, 0, Fade(Ink), Ink);
				Down(Rim, H, Rim + 600.f, H + Feather, Ink, Fade(Ink));
			}
			else if (Kind == EMmoTrim::Banner)
			{
				const FColor Ink(3, 4, 6, 204);
				const float Mid = W * .5f, Feather = 26.f;
				for (const float Edge : { 0.f, W })
				{
					// 글이 놓이는 안쪽은 고르게 어둡고 끝에서만 옅어진다. 가운데부터 옅어지면 긴 문장의 양 끝이 뒤의 그림에 묻힌다.
					const float Core = FMath::Lerp(Mid, Edge, .62f), Out_ = FMath::Lerp(Mid, Edge, 1.16f);
					for (const auto& [A, B, Far] : { MakeTuple(Out_, Core, Fade(Ink)), MakeTuple(Core, Mid, Ink) })
					{
						Quad({ { A, 0 }, { B, 0 }, { B, H }, { A, H } }, { Far, Ink, Ink, Far });
						Quad({ { A, -Feather }, { B, -Feather }, { B, 0 }, { A, 0 } }, { Fade(Ink), Fade(Ink), Ink, Far });
						Quad({ { A, H }, { B, H }, { B, H + Feather }, { A, H + Feather } }, { Far, Ink, Fade(Ink), Fade(Ink) });
					}
					for (const float Y : { 0.f, H })
					{
						const float Reach = FMath::Lerp(Mid, Edge, .82f);
						Quad({ { Reach, Y - 1.f }, { Mid, Y - 1.f }, { Mid, Y + 1.f }, { Reach, Y + 1.f } }, { Fade(Gold), Gold, Gold, Fade(Gold) });
					}
				}
				for (const float Y : { 0.f, H })
				{
					Gem(V(Mid, Y), 6.f, FColor(255, 240, 200), Gold);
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
			if (Vertices.IsEmpty())
			{
				return Layer;
			}
			const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
			const FSlateResourceHandle Handle = FSlateApplication::Get().GetRenderer()->GetResourceHandle(*White);
			FSlateDrawElement::MakeCustomVerts(Out, Layer, Handle, Vertices, Indices, nullptr, 0, 0);
			return Layer;
		}

	private:
		/** 성공: 하얗게 터지는 빛, 빛살, 퍼지는 고리, 불티. 실패: 그 장비의 그림이 조각나 떨어지고 붉게 식는다. */
		int32 PaintBurst(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer) const
		{
			using V = FVector2f;
			const V Size(Geo.GetLocalSize());
			const V C = Size * .5f;
			const float R = Size.GetMin() * .5f;
			const float Late = Age / BurstSeconds;
			const bool bBroken = Age < BurstSeconds && Broken.GetResourceObject() != nullptr;
			TArray<FSlateVertex> Vertices;
			TArray<SlateIndex> Indices;
			const auto Point = [&](V Place, V Uv, FColor Color)
			{
				Indices.Add(Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Geo.GetAccumulatedRenderTransform(), Place, Uv, Color)));
			};
			// 조각과 불티의 방향, 빠르기, 크기는 번호로 흩는다(그릴 때마다 같다).
			const auto Any = [](int32 Index, float Salt) { return FMath::Frac(FMath::Abs(FMath::Sin(Index * 12.9898f + Salt * 78.233f)) * 43758.547f); };
			const auto Draw = [&](const FSlateBrush& Brush, int32 At, ESlateDrawEffect Effect)
			{
				FSlateDrawElement::MakeCustomVerts(Out, At, FSlateApplication::Get().GetRenderer()->GetResourceHandle(Brush), Vertices, Indices, nullptr, 0, 0, Effect);
				Vertices.Reset();
				Indices.Reset();
			};
			if (bBroken)
			{
				constexpr int32 Cells = 6;
				const auto Corner = [&](int32 X, int32 Y)
				{
					const bool bEdge = X == 0 || Y == 0 || X == Cells || Y == Cells;
					const int32 Index = Y * 7 + X;
					return V((X + (bEdge ? 0.f : (Any(Index, 1.f) - .5f) * .7f)) / Cells, (Y + (bEdge ? 0.f : (Any(Index, 2.f) - .5f) * .7f)) / Cells);
				};
				const uint8 Heat = FMath::RoundToInt(255.f * FMath::Lerp(1.f, .45f, Late));
				const FColor Ink(255, Heat, Heat, FMath::RoundToInt(255.f * FMath::Clamp((1.f - Late) * 2.f, 0.f, 1.f)));
				for (int32 Half = 0; Half < Cells * Cells * 2; ++Half)
				{
					const int32 X = Half / 2 % Cells, Y = Half / 2 / Cells;
					const V Uvs[3] = { Corner(X, Y), Half % 2 ? Corner(X + 1, Y + 1) : Corner(X + 1, Y), Half % 2 ? Corner(X, Y + 1) : Corner(X + 1, Y + 1) };
					const V Home = ((Uvs[0] + Uvs[1] + Uvs[2]) / 3.f - V(.5f)) * R * .92f;
					const V Push = (Home.GetSafeNormal() + V(Any(Half, 3.f) - .5f, Any(Half, 4.f) - .7f)) * R * (.25f + 1.1f * Any(Half, 5.f));
					const V Shift = Push * (1.f - FMath::Square(1.f - Late)) + V(0.f, R * 1.5f * Late * Late);
					const float Spin = (Any(Half, 6.f) - .5f) * 9.f * Late;
					for (const V Uv : Uvs)
					{
						const V Arm = (Uv - V(.5f)) * R * .92f - Home;
						Point(C + Home + Shift + V(Arm.X * FMath::Cos(Spin) - Arm.Y * FMath::Sin(Spin), Arm.X * FMath::Sin(Spin) + Arm.Y * FMath::Cos(Spin)), Uv, Ink);
					}
				}
				Draw(Broken, Layer++, ESlateDrawEffect::None);
			}

			// 빛은 밑의 그림에 더한다(곱해 둔 색, 투명도 0). 덮으면 뿌옇게 가린다.
			const auto Light = [](const FLinearColor& Color, float Strength)
			{
				FColor Result = Color.ToFColor(true);
				const float Scale = FMath::Clamp(Strength, 0.f, 1.f);
				return FColor(FMath::RoundToInt(Result.R * Scale), FMath::RoundToInt(Result.G * Scale), FMath::RoundToInt(Result.B * Scale), 0);
			};
			const auto Quad = [&](const V (&Places)[4], const FColor (&Colors)[4])
			{
				for (const int32 Index : { 0, 1, 2, 2, 3, 0 })
				{
					Point(Places[Index], V(.5f), Colors[Index]);
				}
			};
			const auto At = [&](float Turn, float Radius) { return C + V(FMath::Cos(Turn), FMath::Sin(Turn)) * Radius; };
			const auto Ring = [&](float In, float Outer, FColor InColor, FColor OutColor)
			{
				constexpr int32 Sides = 48;
				for (int32 Side = 0; Side < Sides; ++Side)
				{
					const float A = Side * UE_TWO_PI / Sides, B = (Side + 1) * UE_TWO_PI / Sides;
					Quad({ At(A, In), At(A, Outer), At(B, Outer), At(B, In) }, { InColor, OutColor, OutColor, InColor });
				}
			};
			if (Age >= BurstSeconds)
			{
				// 만드는 동안: 위에서부터 고리가 달아오르며 차고, 둘레의 불티가 물건으로 빨려 들며 가운데가 점점 뜨거워진다.
				const FLinearColor White(1.f, .93f, .74f), Ember(1.f, .42f, .08f);
				const FColor Clear(0, 0, 0, 0);
				const float Now = static_cast<float>(FMath::Fmod(FPlatformTime::Seconds(), 1000.));
				Ring(0.f, R * .74f, Light(Ember, (.16f + .5f * Charge) * (.92f + .08f * FMath::Sin(Now * 9.f))), Clear);
				constexpr int32 Steps = 96;
				const float Head = Charge * Steps;
				for (int32 Step = 0; Step < FMath::CeilToInt(Head); ++Step)
				{
					const float A = Step * UE_TWO_PI / Steps - UE_HALF_PI, B = FMath::Min(Step + 1.f, Head) * UE_TWO_PI / Steps - UE_HALF_PI;
					// 막 지나간 자리가 가장 밝다.
					const float Fresh = .55f + .45f * FMath::Exp((Step - Head) * .09f);
					const float Mid = R * .96f;
					const FColor Core = Light(White, Fresh), Glow = Light(Ember, Fresh * .6f);
					Quad({ At(A, Mid - 2.f), At(A, Mid + 2.f), At(B, Mid + 2.f), At(B, Mid - 2.f) }, { Core, Core, Core, Core });
					Quad({ At(A, Mid - R * .1f), At(A, Mid), At(B, Mid), At(B, Mid - R * .1f) }, { Clear, Glow, Glow, Clear });
					Quad({ At(A, Mid), At(A, Mid + R * .1f), At(B, Mid + R * .1f), At(B, Mid) }, { Glow, Clear, Clear, Glow });
				}
				for (int32 Bit = 0; Bit < 34; ++Bit)
				{
					const float Phase = FMath::Frac(Now * (.5f + .5f * Any(Bit, 1.f)) + Any(Bit, 2.f));
					const float Turn = Any(Bit, 3.f) * UE_TWO_PI + Phase * 1.1f;
					const float Far = R * FMath::Lerp(1.12f, .2f, Phase * Phase);
					const float Life = FMath::Sin(Phase * UE_PI) * (.35f + .65f * Charge);
					const V Spot = At(Turn, Far), Tail = At(Turn - .1f, Far + R * .16f * Phase);
					const V Way = (Spot - Tail).GetSafeNormal();
					const V Side = V(-Way.Y, Way.X) * (1.f + 1.4f * Any(Bit, 4.f));
					Quad({ Tail, Spot - Side, Spot + Way * 3.f, Spot + Side }, { Clear, Light(White, Life), Light(White, Life), Light(White, Life) });
				}
				Draw(*FCoreStyle::Get().GetBrush("WhiteBrush"), Layer, ESlateDrawEffect::PreMultipliedAlpha);
				return Layer;
			}
			const FLinearColor Hot(1.f, .94f, .78f), Deep = bBroken ? FLinearColor(.9f, .07f, .03f) : FLinearColor(1.f, .34f, .05f);
			const FColor None(0, 0, 0, 0);
			const float Flash = FMath::Square(1.f - FMath::Clamp(Age / (bBroken ? .22f : .40f), 0.f, 1.f));
			const float Rest = FMath::Square(1.f - Late);
			Ring(0.f, R * .5f, Light(Hot, Flash), Light(BurstTone, Flash * .55f));
			Ring(R * .5f, R * 1.2f, Light(BurstTone, Flash * .55f), None);
			Ring(0.f, R * 1.1f, Light(Deep, Rest * .8f), None);
			if (!bBroken)
			{
				const float Grow = 1.f - FMath::Square(1.f - FMath::Clamp(Age / .45f, 0.f, 1.f));
				for (int32 Ray = 0; Ray < 22; ++Ray)
				{
					const float Turn = (Ray + Any(Ray, 1.f) * .7f) * UE_TWO_PI / 22.f + Late * .12f;
					const float Long = R * (.7f + 1.1f * FMath::Square(Any(Ray, 2.f))) * Grow;
					const float Half = .02f + .03f * Any(Ray, 3.f);
					Quad({ C, At(Turn - Half, Long * .45f), At(Turn, Long), At(Turn + Half, Long * .45f) },
						{ Light(Hot, Rest), Light(BurstTone, Rest * .5f), None, Light(BurstTone, Rest * .5f) });
				}
				const float Wave = R * FMath::Lerp(.4f, 1.4f, Grow);
				Ring(Wave * .8f, Wave, None, Light(Hot, 1.f - Grow));
				Ring(Wave, Wave * 1.03f, Light(Hot, 1.f - Grow), None);
			}
			for (int32 Bit = 0; Bit < (bBroken ? 16 : 44); ++Bit)
			{
				const float Pace = Any(Bit, 7.f);
				const float Far = R * (.1f + 1.5f * Pace) * (1.f - FMath::Square(1.f - Late));
				const V Way(At(Any(Bit, 8.f) * UE_TWO_PI, 1.f) - C);
				const V Spot = C + Way * Far + V(0.f, R * .35f * Late * Late);
				const V Side = V(-Way.Y, Way.X) * (1.2f + 1.6f * Any(Bit, 9.f));
				const float Life = FMath::Clamp((1.f - Late) * (1.f + Any(Bit, 10.f)), 0.f, 1.f);
				Quad({ Spot - Way * R * .22f * (1.f - Late), Spot - Side, Spot + Way * 4.f, Spot + Side }, { None, Light(Hot, Life), Light(Hot, Life), Light(Hot, Life) });
			}
			Draw(*FCoreStyle::Get().GetBrush("WhiteBrush"), Layer, ESlateDrawEffect::PreMultipliedAlpha);
			return Layer;
		}

		static constexpr float BurstSeconds = 1.1f;
		static constexpr double ReadySeconds = .35;
		double ReadyAt = -1.;
		EMmoTrim Kind = EMmoTrim::Window;
		float Age = BurstSeconds;
		float Charge = 0.f;
		FLinearColor BurstTone = FLinearColor::White;
		FSlateBrush Broken;
	};
}

TSharedRef<SWidget> UMmoHudTrim::RebuildWidget()
{
	return SAssignNew(Painted, SMmoHudTrim, Kind);
}

void UMmoHudTrim::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	Painted.Reset();
}

void UMmoHudTrim::SetBurst(float Age, const FLinearColor& Color, const FSlateBrush& Broken)
{
	if (Painted)
	{
		StaticCastSharedPtr<SMmoHudTrim>(Painted)->SetBurst(Age, Color, Broken);
	}
}

void UMmoHudTrim::SetCharge(float Ratio)
{
	if (Painted)
	{
		StaticCastSharedPtr<SMmoHudTrim>(Painted)->SetCharge(Ratio);
	}
}
