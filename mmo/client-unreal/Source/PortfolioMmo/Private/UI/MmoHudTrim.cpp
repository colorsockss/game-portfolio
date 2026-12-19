#include "UI/MmoHudTrim.h"
#include "UI/MmoButtonWidget.h"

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
			const bool bTouch = UMmoButtonWidget::IsTouchDevice();
			bMenuKey = (Kind == EMmoTrim::Menu || Kind == EMmoTrim::Hunt) && !bTouch;
			// 마우스용 HUD에서는 자동 사냥만 남기고 터치 전용 테두리는 감춘다.
			bHideTouchRim = !bTouch && (Kind == EMmoTrim::Action || Kind == EMmoTrim::Attack);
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
			if (bHideTouchRim || W < 8 || H < 8)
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
			if (Kind == EMmoTrim::Bearing)
			{
				// 중심의 푸른 보석이 내 위치다. 뒷날을 벌려 좁은 미니맵에서도 진행 방향이 드러난다.
				const V C = Size * .5f;
				for (const float Side : {-1.f, 1.f})
				{
					const auto P = [&](float X, float Y) { return C + V(X * Side, Y); };
					Face(P(0,-11), P(9.6f,9.2f), P(0,5.5f), P(0,0), Shadow, Shadow);
					Face(P(0,-8), P(7,6.7f), P(0,3.6f), P(0,0), Glint, Gold);
					Face(P(0,-7), P(5.2f,4.8f), P(0,2), P(0,0),
						FColor(255,255,249), Side < 0.f ? FColor(255,251,225) : FColor(160,201,230));
				}
				Jewel(C, 2.6f, 4.2f, Shadow, Bronze);
				Jewel(C, 1.6f, 2.9f, FColor(111,235,255), FColor(17,81,144));
			}
			else if (Kind == EMmoTrim::WindowBack)
			{
				// 제목과 본문을 나누는 먹빛 안감. 대비가 낮은 무늬는 상하 가장자리에만 놓는다.
				const FColor Clear(10, 12, 16, 0);
				const float C = W * .5f;
				const float Top = FMath::Min(84.f, H * .45f);
				Face({0,0}, {W,0}, {W,H}, {0,H}, FColor(23,32,40,251), FColor(13,15,20,250));
				Face({0,0}, {W,0}, {W,Top}, {0,Top}, FColor(49,83,95,205), Clear);
				Face({0,H}, {W,H}, {W,H-Top}, {0,H-Top}, FColor(93,57,33,104), Clear);
				for (float D : {-1.f, 1.f})
				{
					const float X = C + D * C;
					const float Lip = X - D * 41.f;
					Face({X,0}, {X,H}, {Lip,H}, {Lip,0}, FColor(5,4,5,174), Clear);
					// 중앙 보석 아래로 편 깃을 새기고, 글자가 닿을 수 있는 끝은 어둡게 녹인다.
					const auto P = [=](float T, float Y) { return V(C + D * T, Y); };
					for (int32 I = 0; I < 6; ++I)
					{
						const float T = 12.f + 9.f * I;
						const float Drop = 55.f - 6.6f * I;
						Face(P(T,12), P(T+23,10), P(T+8,Drop-3), P(T-2,Drop+5),
							FColor(142,147,135,39), FColor(74,99,101,8));
						Face(P(T,12), P(T+2,12), P(T-1,Drop+4), P(T-2,Drop+5),
							FColor(203,171,124,52), FColor(89,69,47,10));
					}
					for (float Edge : {0.f, H})
					{
						const auto Q = [=](float T, float In) { return V(X - D * T, Edge == 0 ? In : H - In); };
						Face(Q(8,8), Q(116,8), Q(43,17), Q(8,46), FColor(179,129,74,50), Clear);
						Face(Q(12,65), Q(13,65), Q(13,18), Q(12,20), Clear, FColor(181,137,77,118));
						Face(Q(12,20), Q(13,18), Q(83,11), Q(83,12), FColor(181,137,77,118), Clear);
					}
				}
			}
			else if (Kind == EMmoTrim::Atlas || Kind == EMmoTrim::Window)
			{
				const bool bMap = Kind == EMmoTrim::Atlas;
				const FColor Clear(5, 3, 5, 0);
				const FColor Umber(48, 26, 18);
				const FColor Tint(152, 112, 66);
				const float Long = bMap ? 65.f : 46.f;
				// 폭이 다른 창에도 모서리 장식의 금속 결은 늘어나지 않는다.
				for (float Direction : {-1.f, 1.f})
				{
					const auto X = [=](float T) { return Direction > 0 ? T : W-T; };
					const auto Y = [=](float T) { return Direction > 0 ? T : H-T; };
					Face({0,Y(0)}, {W,Y(0)}, {W,Y(bMap?50:17)}, {0,Y(bMap?50:17)}, FColor(6,4,3,185), Clear);
					Face({X(0),0}, {X(0),H}, {X(bMap?50:16),H}, {X(bMap?50:16),0}, FColor(6,4,3,175), Clear);
					Face({0,Y(0)}, {W,Y(0)}, {W,Y(3)}, {0,Y(3)}, Gold, Umber);
					Face({X(0),0}, {X(0),H}, {X(3),H}, {X(3),0}, Tint, Shadow);
					Face({8,Y(6)}, {W-8,Y(6)}, {W-8,Y(7)}, {8,Y(7)}, Tint, Bronze);
					Face({X(6),8}, {X(6),H-8}, {X(7),H-8}, {X(7),8}, Tint, Bronze);
					for (float Other : {-1.f, 1.f})
					{
						const auto P = [=](float U, float T) { return V(X(U), Other > 0 ? T : H-T); };
						Face(P(0,0), P(Long,1), P(11,11), P(0,Long), Gold, Umber);
						Face(P(0,0), P(11,11), P(3,Long-14), P(1,Long), Glint, Bronze);
						Face(P(4,3), P(Long-4,2), P(14,6), P(4,5), Umber, Gold);
						Face(P(6,20), P(20,6), P(25,6), P(6,25), Glint, Bronze);
						Jewel(P(8,8), 6, 6, Gold, Shadow);
						Face(P(5,8), P(8,5), P(11,8), P(8,11), Glint, FColor(63,114,124));
					}
				}
				if (bMap)
				{
					// 나침반의 방위표. 위쪽에만 루비를 박아 북쪽을 구별한다.
					const V Origin(W - 93.f, 99.f);
					for (int32 I = 0; I < 64; ++I)
					{
						const float A = UE_TWO_PI * I / 64.f;
						const float B = UE_TWO_PI * (I+1) / 64.f;
						const V D(FMath::Sin(A),-FMath::Cos(A)), E(FMath::Sin(B),-FMath::Cos(B));
						Face(Origin+D*34, Origin+E*34, Origin+E*36, Origin+D*36, Tint, Shadow);
						Face(Origin+D*38, Origin+E*38, Origin+E*39, Origin+D*39, Gold, Umber);
						if (I%4 == 0)
						{
							Face(Origin+D*31, Origin+E*31, Origin+D*40, Origin+D*40, Glint, Bronze);
						}
						if (I%8 == 0)
						{
							const V Tip = Origin + D * (I%16 == 0 ? 54 : 29);
							const V Base = Origin + D * 7;
							const V Wing(-D.Y*6, D.X*6);
							Face(Tip, Tip, Base-Wing, Origin, Glint, Tint);
							Face(Tip, Tip, Base+Wing, Origin, Gold, Umber);
						}
					}
					Jewel(Origin, 7, 7, Gold, Shadow);
					Jewel(Origin-V(0,53), 5, 8, FColor(253,95,53), FColor(81,18,15));
				}
				else
				{
					// 제목과 닫기 버튼의 바깥 여백에만 빛을 남긴다.
					Face({18,4}, {W-18,4}, {W-18,61}, {18,61}, FColor(202,151,85,32), FColor(156,102,45,0));
					Face({W*.5f-91,1}, {W*.5f+91,1}, {W*.5f+12,6}, {W*.5f-12,6}, Glint, Umber);
					const float C = W * .5f;
					for (float D : {-1.f, 1.f})
					{
						const auto P = [=](float T, float Y) { return V(C+D*T,Y); };
						Face(P(9,4), P(71,6), P(26,12), P(4,19), Gold, Umber);
						Face(P(17,6), P(54,7), P(21,10), P(12,15), Umber, Glint);
						Face(P(13,10), P(34,10), P(18,14), P(5,19), Glint, Bronze);
						Face(P(5,H-4), P(73,H-6), P(19,H-8), P(6,H-11), Tint, Umber);
						Jewel(P(72,6), 5, 3, Gold, Shadow);
						Jewel(P(24,H-7), 4, 2, Gold, Bronze);
					}
					Jewel({C,9}, 16, 12, Gold, Bronze);
					Jewel({C,9}, 12, 9, Bronze, Umber);
					Face({C,2}, {C+9,9}, {C,17}, {C-9,9}, FColor(95,203,205), FColor(8,31,50));
					Face({C,3}, {C,8}, {C-7,9}, {C-7,9}, Glint, FColor(65,145,148));
					Jewel({C,H-6}, 11, 7, Gold, Bronze);
				}
			}
			else if (Kind == EMmoTrim::Party || Kind == EMmoTrim::Channel || Kind == EMmoTrim::Send)
			{
				// 양끝을 깎은 청동판과 감청색 법랑. 채널 선택과 전송은 왼쪽·오른쪽에 서로 다른 표식을 둔다.
				const bool bParty = Kind == EMmoTrim::Party;
				const bool bSend = Kind == EMmoTrim::Send;
				const float Y = H * .5f;
				const auto Plate = [&](float Inset, FColor Top, FColor Bottom)
				{
					const float Cut = 7.f + .5f * Inset;
					Face({Cut,Inset}, {W-Cut,Inset}, {W-Cut,H-Inset}, {Cut,H-Inset}, Top, Bottom);
					for (int32 Side : {0,1})
					{
						const auto P = [=](float U, float T) { return V(Side ? W-U : U, T); };
						Face(P(Cut,Inset), P(Cut,Inset), P(Cut,Cut), P(Inset,Cut), Top, Top);
						Face(P(Inset,Cut), P(Cut,Cut), P(Cut,H-Cut), P(Inset,H-Cut), Top, Bottom);
						Face(P(Inset,H-Cut), P(Cut,H-Cut), P(Cut,H-Inset), P(Cut,H-Inset), Bottom, Bottom);
					}
				};
				Plate(0, Shadow, FColor(7,5,6,225));
				Plate(1, Gold, Bronze);
				Plate(2.5f, FColor(12,10,14), FColor(13,16,19));
				Plate(4, bSend ? FColor(89,56,35) : FColor(44,55,63), FColor(17,19,25));
				Face({9,1}, {W*.55f,1}, {W*.41f,2}, {9,2}, Glint, Gold);
				Face({9,H-3}, {W-9,H-3}, {W-9,H-2}, {9,H-2}, Bronze, Gold);
				const float X = bParty ? W-17.f : W-10.f;
				if (bParty)
				{
					// 앞뒤로 겹친 두 흉상과 작은 깃발 모양 끝장식.
					for (int32 I : {0,1})
					{
						const V C = V(22.f-7*I, Y-2.f+3*I);
						Face(C+V(-6,2), C+V(6,2), C+V(7,7), C+V(-7,7), Shadow, Shadow);
						Face(C+V(-5,3), C+V(5,3), C+V(6,7), C+V(-6,7), I ? Glint : Gold, Bronze);
						Jewel(C-V(0,3), 4, 5, I ? Glint : Gold, Bronze);
					}
					Jewel({X,Y}, 4, 9, Gold, Bronze);
					Jewel({X,Y}, 2, 6, Glint, FColor(56,107,143));
				}
				else if (bSend)
				{
					Face({X-3,Y-7}, {X+3,Y}, {X-3,Y+7}, {X-1,Y}, Glint, Gold);
				}
				else
				{
					Face({6,Y-2}, {14,Y-2}, {10,Y+3}, {10,Y+3}, Glint, Gold);
				}
			}
			else if (Kind == EMmoTrim::Menu)
			{
				// 모서리를 자른 금속판을 버튼 뒤에 맞춘다. 터치에서는 명판을 빼고 문장을 가운데 둔다.
				const float X = W * .5f, Y = H * .5f - (bMenuKey ? 5.f : 0.f);
				const auto Plate = [&](float Width, float Top, float Bottom, float Cut, FColor High, FColor Low)
				{
					const float L = X - Width, R = X + Width;
					Face({L+Cut, Top}, {R-Cut, Top}, {R-Cut, Bottom}, {L+Cut, Bottom}, High, Low);
					Face({L, Top+Cut}, {L+Cut, Top}, {L+Cut, Bottom}, {L, Bottom-Cut}, High, Low);
					Face({R-Cut, Top}, {R, Top+Cut}, {R, Bottom-Cut}, {R-Cut, Bottom}, High, Low);
				};
				Plate(28, Y-26, Y+29, 11, Shadow, FColor(8, 7, 11, 135));
				Plate(26, Y-25, Y+26, 10, FColor(239, 194, 123), Bronze);
				Plate(24, Y-23, Y+24, 9, FColor(57, 44, 38), FColor(22, 13, 13));
				Plate(22, Y-21, Y+22, 8, FColor(16, 20, 29), FColor(39, 33, 34));
				for (float S : { -1.f, 1.f })
				{
					Jewel({X + S*25, Y}, 3.5f, 7.f, Gold, Bronze);
					Face({X, Y-25}, {X+S*16, Y-25}, {X+S*15, Y-23}, {X, Y-23}, Glint, Bronze);
				}
				// 위쪽 중앙을 비워 투구 깃과 가방 끈이 테두리의 금속 장식에 붙지 않도록 한다.
				if (bMenuKey)
				{
					Plate(20, H-15, H+5, 6, Bronze, Gold);
					Plate(18, H-14, H+3, 5, FColor(36, 28, 25), FColor(12, 11, 15));
				}
				else
				{
					Jewel({X, Y+24}, 5.f, 2.f, Gold, Bronze);
				}
			}
			else if (Kind == EMmoTrim::Notice)
			{
				// 글자와 화면 중앙 사이에서 먹색 바탕을 지우고 오른쪽에만 금속 마감을 남긴다.
				const float Mid = H * .5f;
				const FColor Ink(19, 14, 16, 228), Clear(12, 9, 11, 0), Patina(70, 49, 28, 195);
				Face({ 0, H }, { 0, 0 }, { 49, 0 }, { 49, H }, Clear, Ink);
				Face({ 49, 0 }, { W-12, 0 }, { W-12, H }, { 49, H }, Ink, FColor(8, 6, 10, 207));
				Face({ W-12, 0 }, { W-3, Mid }, { W-12, H }, { W-14, Mid }, Ink, Shadow);
				for (float Side : { -1.f, 1.f })
				{
					const auto P = [=](float X, float Y) { return V(W-X, Mid + Side*Y); };
					Face(P(14,Mid), P(14,Mid-1), P(W-12,Mid-1), P(W-12,Mid), Patina, Clear);
					Face(P(11,Mid), P(3,2), P(6,2), P(14,Mid), Gold, Bronze);
					Face(P(14,Mid), P(11,Mid-2), P(35,Mid-1), P(77,Mid), Glint, Patina);
				}
				Jewel({ W-11, Mid }, 8.f, 11.f, Gold, Shadow);
				Jewel({ W-11, Mid }, 4.f, 7.f, FColor(97, 171, 168), FColor(12, 40, 55));
			}
			else if (Kind == EMmoTrim::BossTitle)
			{
				// 어두운 바탕은 양 끝으로 갈수록 가늘게 걷어 내고, 가운데는 번역된 이름과 레벨에 비워 둔다.
				const float M = W * .5f;
				const FColor Fade(10, 7, 11, 0), Wine(40, 13, 19, 203), Ink(12, 8, 14, 239);
				Face({0,-7}, {W,-7}, {W-52,4}, {52,4}, Fade, Wine);
				Face({52,4}, {W-52,4}, {W-34,H+4}, {34,H+4}, Wine, Ink);
				for (float Side : {-1.f, 1.f})
				{
					const auto Q = [=](float X, float Y) { return V(M + X * Side, Y); };
					Face(Q(M-52,4), Q(M-34,H+4), Q(M+4,H+4), Q(M,4), Ink, Fade);
					Face(Q(0,-1), Q(0,0), Q(157,0), Q(176,-1), Gold, FColor(182,125,63,0));
					const float Y = H * .57f;
					Face(Q(108,Y), Q(143,Y-2), Q(M-14,Y+2), Q(143,Y+1), Glint, Bronze);
					Face(Q(155,Y+3), Q(M-19,Y+4), Q(M-10,Y+6), Q(155,Y+4), Bronze, Shadow);
					Face(Q(128,Y-3), Q(157,Y-9), Q(146,Y-4), Q(128,Y-1), Bronze, Gold);
					Face(Q(129,Y+3), Q(145,Y+4), Q(152,Y+10), Q(132,Y+5), Gold, Bronze);
					Jewel(Q(122,Y), 6, 7, Gold, Shadow);
					Face(Q(119,Y), Q(122,Y-4), Q(125,Y), Q(122,Y+4), FColor(255,106,67), FColor(95,9,18));
				}
				Jewel({M,-1}, 18, 3, Gold, Bronze);
				Jewel({M,-2}, 5, 5, Glint, Bronze);
			}
			else if (Kind == EMmoTrim::Target || Kind == EMmoTrim::Boss)
			{
				const bool bBoss = Kind == EMmoTrim::Boss;
				const float Mid = H * .5f;
				const FColor Edge = bBoss ? Gold : FColor(188, 170, 136);
				const FColor Dark(50, 29, 22);
				// 수치 자리와 피해량을 가리지 않도록 빛나는 금속 선은 위아래에만 둔다.
				Face({0,0}, {W,0}, {W,2}, {0,2}, Edge, Dark);
				Face({0,H-2}, {W,H-2}, {W,H}, {0,H}, Dark, Bronze);
				Face({5,2}, {W-5,2}, {W-5,Mid-1}, {5,Mid-1}, FColor(255,222,185,62), FColor(255,189,131,0));
				for (float Side : {-1.f, 1.f})
				{
					const float End = (Side < 0 ? 0.f : W) + (bBoss ? Side * 14.f : 0.f);
					const auto P = [=](float U, float T) { return V(End + Side * U, Mid + T); };
					if (!bBoss)
					{
						Face(P(0,-Mid), P(21,0), P(0,Mid), P(-4,0), Shadow, Dark);
						Face(P(4,-Mid+2), P(20,0), P(3,-1), P(0,-4), Glint, Bronze);
						Face(P(3,1), P(19,0), P(4,Mid-2), P(0,4), Dark, Gold);
						Jewel(P(0,0), 7, Mid+2, Edge, Dark);
						Face(P(0,-Mid+3), P(4,0), P(0,Mid-3), P(-4,0), Glint, Bronze);
					}
					else
					{
						// 첫 피해량과 마지막 체력을 모두 읽을 수 있게 보석과 날개를 채움 영역 밖에 둔다.
						Face(P(-14,-Mid), P(6,-Mid), P(6,Mid), P(-14,Mid), Dark, Shadow);
						const FColor Red(191, 37, 24), Ruby(83, 8, 20), Flash(255, 186, 110);
						Face(P(-111,-Mid-1), P(-10,-Mid-4), P(-6,-Mid+1), P(-114,-Mid+1), Gold, Shadow);
						Face(P(-10,Mid-1), P(-36,Mid+4), P(-111,Mid+1), P(-50,Mid-1), Gold, Dark);
						for (float Sign : {-1.f, 1.f})
						{
							const auto Wing = [=](float X, float Y) { return P(X, Y * Sign); };
							const float Rise = Sign < 0 ? 23 : 18;
							Face(Wing(-13,9), Wing(28,Rise), Wing(16,4), Wing(4,0), Dark, Bronze);
							Face(Wing(1,9), Wing(28,Rise), Wing(19,11), Wing(9,7), Glint, Bronze);
							Face(Wing(19,11), Wing(28,Rise), Wing(18,6), Wing(9,4), Gold, Dark);
							Face(Wing(-24,11), Wing(12,Rise-4), Wing(4,9), Wing(-9,8), Gold, Dark);
							Face(Wing(14,7), Wing(27,4), Wing(19,0), Wing(10,0), Gold, Bronze);
						}
						Jewel(P(0,0), 16, 18, Gold, Dark);
						Face(P(-11,0), P(0,-15), P(11,0), P(0,15), Bronze, Glint);
						Face(P(-9,0), P(0,-13), P(9,0), P(0,13), Shadow, Ruby);
						Face(P(-7,0), P(0,-11), P(7,0), P(0,10), Flash, Ruby);
						Face(P(-7,0), P(0,-5), P(4,0), P(0,10), Red, Ruby);
						Face(P(0,-5), P(7,0), P(0,10), P(4,0), Red, Flash);
						Jewel(P(-2,-5), 2, 3, Glint, Flash);
					}
				}
				// 체력의 4분의 1 지점에는 작은 눈금만 둔다.
				for (float Part : {.25f, .75f})
				{
					const float X = Part * W;
					Face({X-3,0}, {X+3,0}, {X,6}, {X,6}, Glint, Bronze);
					Face({X-2,H}, {X+2,H}, {X,H-4}, {X,H-4}, Bronze, Gold);
				}
			}
			else if (Kind == EMmoTrim::Vitals)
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
			else if (Kind == EMmoTrim::Hunt || Kind == EMmoTrim::Action || Kind == EMmoTrim::Attack)
			{
				const bool bRed = Kind == EMmoTrim::Attack;
				const float R = .5f * FMath::Min(W,H);
				const V C(W*.5f, H*.5f);
				const bool bLarge = R > 50.f;
				const float Rim = bLarge ? 10.f : 6.f;
				const int32 Steps = bLarge ? 48 : 32;
				Vertices.Reserve(Steps * 24 + 160);
				Indices.Reserve(Steps * 36 + 240);
				const FColor Ink(9,10,16,220), Steel(50,59,77,210), Rust(95,42,28,210);
				const FColor Edge = bRed ? FColor(207,96,46) : Gold;
				// 12시 왼쪽의 반사광과 아래의 반사띠를 같은 광원으로 맞춘다.
				V Prev(0,-1);
				for (int32 I = 1; I <= Steps; ++I)
				{
					float S, K;
					FMath::SinCos(&S, &K, I * (2.f * PI / Steps));
					const V D(S,-K);
					const auto Band = [&](float Outer, float Inner, FColor Outside, FColor Inside)
					{
						Face(C+Prev*Outer, C+D*Outer, C+D*Inner, C+Prev*Inner, Outside, Inside);
					};
					const float Light = -.48f * D.X - .84f * D.Y;
					const FColor Lit = Light > .76f ? Glint : Light > .04f ? Edge : Bronze;
					Band(R, R-2.f, Shadow, Bronze);
					Band(R-2.f, R-Rim+1.f, Lit, Light > .34f ? Edge : Shadow);
					Band(R-Rim+1.f, R-Rim, Bronze, Shadow);
					Band(R-Rim, R-Rim-3.f, Ink, Light < 0.f ? FColor(160,104,51) : Bronze);
					Band(R-Rim-3.f, R-Rim-5.f, Bronze, bRed ? Rust : Steel);
					Band(R-Rim-5.f, 0.f, bRed ? Rust : Steel, Ink);
					Prev = D;
				}
				for (float Sign : {-1.f, 1.f})
				{
					const V Stud = C+V(Sign*(R-Rim*.5f),0);
					Jewel(Stud, Rim*.68f, Rim*1.27f, Edge, Shadow);
					Jewel(Stud, Rim*.32f, Rim*.75f, Glint, Bronze);
					if (bLarge)
					{
						for (float Across : {-1.f, 1.f})
						{
							const auto P = [&](float X, float Y) { return C+V(Across*X, Sign*Y); };
							Face(P(41,59),P(54,54),P(58,47),P(52,50), Gold, Bronze);
							Face(P(6,68),P(36,60),P(18,63),P(0,60), Glint, Bronze);
						}
						Jewel(C+V(0,Sign*68.f), 9, 10, Edge, Bronze);
						Jewel(C+V(0,Sign*68.f), 5, 8, FColor(244,72,38), Shadow);
					}
				}
				if (bMenuKey)
				{
					Face({C.X-14,H-17}, {C.X+14,H-17}, {C.X+12,H+4}, {C.X-12,H+4}, Bronze, Gold);
					Face({C.X-12,H-16}, {C.X+12,H-16}, {C.X+10,H+2}, {C.X-10,H+2}, Steel, Shadow);
				}
			}

			else if (Kind == EMmoTrim::Belt)
			{
				const float Y = H * .5f;
				const FColor Iron(42,49,55), Night(10,12,18);
				// 여덟 칸의 사이로 판 하나가 이어진다. 장식 끝은 눌리는 영역을 넓히지 않는다.
				Face({-6,-4}, {W+6,-4}, {W+6,H+4}, {-6,H+4}, Iron, Night);
				for (int32 Side : {0,1})
				{
					const auto P = [=](float U, float T) { return V(Side ? W-U : U, Y+T); };
					const auto Edge = [=](float U, float T) { return V(U, Side ? H+T : -T); };
					Face(Edge(-6,5), Edge(W+6,5), Edge(W+6,0), Edge(-6,0), Shadow, Night);
					Face(Edge(-4,4), Edge(W+4,4), Edge(W+4,2), Edge(-4,2), Side ? Bronze : Gold, Side ? Gold : Bronze);
					for (float Sign : {-1.f,1.f})
					{
						const float Z = Sign * Y;
						Face(P(7,Z+Sign*4), P(-11,Z+Sign*5), P(-24,0), P(-5,0), Shadow, Night);
						Face(P(8,Z+Sign*4), P(-10,Z+Sign*4), P(-22,0), P(-7,0), Gold, Bronze);
						Face(P(5,Z+Sign*2), P(-9,Z+Sign*1), P(-18,0), P(-4,0), Iron, Night);
						Face(P(-10,Z), P(-6,Z-Sign*7), P(-15,Sign*4), P(-18,Sign*4), Glint, Bronze);
						Face(P(-3,Z-Sign*3), P(-3,Z-Sign*18), P(-11,Sign*3), P(-8,Sign*18), Gold, Bronze);
						Face(P(-12,Sign*23), P(-22,Sign*14), P(-24,Sign*13), P(-17,Sign*15), Gold, Bronze);
					}
					Jewel(P(-14,0), 12, 17, Gold, Bronze);
					Jewel(P(-14,0), 9, 14, Shadow, Night);
					Jewel(P(-14,0), 6, 11, FColor(113,193,216), FColor(13,41,78));
					Face(P(-14,-9), P(-9,0), P(-14,9), P(-18,1), FColor(85,159,188), FColor(12,42,83));
					Jewel(P(-15,-4), 2, 3, Glint, Gold);
				}
			}
			else if (Kind == EMmoTrim::Slot)
			{
				// 64픽셀짜리 그림과 바깥의 호버 표시 사이에 금속 모서리와 안쪽 음영을 둔다.
				const FColor Black(9,6,6,210), Clear(7,5,3,0);
				for (int32 Side : {0,1})
				{
					const auto X = [=](float T) { return Side ? W-T : T; };
					const auto Y = [=](float T) { return Side ? H-T : T; };
					Face({5,Y(5)}, {W-5,Y(5)}, {W-5,Y(13)}, {5,Y(13)}, Black, Clear);
					Face({X(5),5}, {X(5),H-5}, {X(12),H-5}, {X(12),5}, Black, Clear);
					Face({6,Y(4)}, {W-6,Y(4)}, {W-6,Y(5)}, {6,Y(5)}, Side ? Gold : Bronze, Shadow);
					Face({X(4),6}, {X(4),H-6}, {X(5),H-6}, {X(5),6}, Bronze, Shadow);
					for (int32 Bottom : {0,1})
					{
						const auto P = [=](float U, float T) { return V(X(U), Bottom ? H-T : T); };
						Face(P(0,0), P(13,0), P(6,6), P(0,13), Shadow, Bronze);
						Face(P(1,1), P(14,1), P(6,4), P(1,6), Bottom ? Gold : Glint, Bronze);
						Face(P(1,1), P(5,4), P(2,11), P(1,14), Gold, Bronze);
						Face(P(4,8), P(8,4), P(14,4), P(4,14), Shadow, Bronze);
						Face(P(4,9), P(9,4), P(11,4), P(4,11), Gold, Bronze);
					}
				}
			}

			else
			{
				const float Length = 31;
				for (float X : { 0.f, W })
				{
					for (float Y : { 0.f, H })
					{
						const auto P = [=](float U, float T) { return V(X + (X ? -U : U), Y + (Y ? -T : T)); };
						Face(P(0,0), P(Length,0), P(6,6), P(0,Length), Shadow, Bronze);
						Face(P(1,1), P(Length,1), P(Length-5,3), P(1,4), Glint, Bronze);
						Face(P(1,1), P(4,3), P(3,Length-5), P(1,Length), Gold, Bronze);
						Jewel(P(5,5), 3, 3, Glint, Bronze);
						Face(P(6,19), P(19,6), P(22,6), P(6,22), Gold, Bronze);
					}
				}
				{
					for (float Y : {1.f, H - 3.f})
					{
						Face({11,Y}, {W-11,Y}, {W-11,Y+1.5f}, {11,Y+1.5f}, Gold, Shadow);
					}
					for (float X : {1.f, W - 3.f})
					{
						Face({X,11}, {X+1.5f,11}, {X+1.5f,H-11}, {X,H-11}, Bronze, Gold);
						Jewel({X+1,H*.5f}, 4, 9, Gold, Shadow);
					}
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
		bool bMenuKey = false;
		bool bHideTouchRim = false;
	};
}

TSharedRef<SWidget> UMmoHudTrim::RebuildWidget()
{
	return SNew(SMmoHudTrim, Kind);
}
