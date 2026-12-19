#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

namespace MmoScreen
{
	/** 이름표와 피해 숫자의 아래 가운데 좌표. 먼저 놓은 표는 움직이지 않는다. */
	struct FLabelRect
	{
		double X;
		double Y;
		double Width;
		double Height;

		/** 상단에 따로 표시한 이름표만 낙하물과 겹칠 때 부드럽게 감춘다. */
		float OpacityNear(double CenterX, double CenterY, double Radius) const
		{
			if (Radius <= 0.)
			{
				return 1.f;
			}
			const double Dx = std::max(0., std::abs(CenterX - X) - Width * .5);
			const double Dy = std::max({ 0., CenterY - Y, Y - Height - CenterY });
			const double T = std::clamp((std::sqrt(Dx * Dx + Dy * Dy) - Radius) / std::max(14., .8 * Radius), 0., 1.);
			return static_cast<float>(T * T * (3. - 2. * T));
		}

		bool Overlaps(const FLabelRect& Other) const
		{
			return std::abs(X - Other.X) < (Width + Other.Width) * .5 + 4.
				&& Y + 3. > Other.Y - Other.Height && Other.Y + 3. > Y - Height;
		}
	};

	class FCombatLabels
	{
	public:
		/** 화면 위쪽의 고정 HUD를 기준으로 그 아래 빈 공간에서 탐색을 시작한다. */
		void ReserveHeader(FLabelRect Rect)
		{
			Header = Rect;
		}

		/** 상단에 이미 이름이 있는 대상이 화면 위로 나갈 때 같은 이름을 몸통까지 끌어내리지 않는다. */
		bool HeaderDisplaces(FLabelRect Anchor, bool bHidden) const
		{
			// 경계에서 카메라가 흔들려도 매 프레임 나타났다 사라지지 않게 복귀 여백을 둔다.
			const double Margin = bHidden ? 10. : 0.;
			return Header.Width > 0. && std::abs(Anchor.X - Header.X) < (Anchor.Width + Header.Width) * .5 + 4. + Margin
				&& Anchor.Y < Header.Y + Anchor.Height + 5. + Margin;
		}

		void SetViewport(double Width, double Height)
		{
			ViewWidth = Width;
			ViewHeight = Height;
		}

		/** 머리 위 이름표의 기준점과 발 사이에서 얼굴과 몸통만 보호한다. */
		void ReservePlayer(double X, double Top, double FootX, double Bottom)
		{
			const double Span = Bottom - Top;
			if (Span > 0.)
			{
				const double Width = std::clamp(Span * .51, 34., 152.) + std::abs(FootX - X);
				Player = { (X + FootX) * .5, Bottom - Span * .13, Width, Span * .74 };
				ReservePanel(Player);
			}
		}

		/** 상단에서 이미 읽을 수 있는 몬스터 이름만 가린다. */
		bool CoversPlayer(FLabelRect Anchor, bool bHidden) const
		{
			if (bHidden)
			{
				Anchor.Width += 20.;
				Anchor.Height += 20.;
				Anchor.Y += 10.;
			}
			return Player.Width > 0. && Player.Overlaps(Anchor);
		}

		/** 전리품 글판이 이웃 주머니를 가리지 않도록 투영한 물건 자리를 남긴다. */
		void ReserveDrop(FLabelRect Rect)
		{
			Drops.push_back(Rect);
		}

		/** 고정 UI는 이름표끼리 겹치는 것보다 먼저 피한다. */
		void ReservePanel(FLabelRect Rect)
		{
			if (Rect.Width > 0. && Rect.Height > 0.)
			{
				Panels.push_back(Rect);
			}
		}

		/** 연속 타격은 서로 다른 어깨 쪽으로 퍼진다. 보스가 위쪽 체력 바에 닿아도 상승할 여백을 둔다. */
		FLabelRect PlaceNumber(FLabelRect Anchor, double Progress, bool bLeft, bool bBossFight)
		{
			const double T = std::clamp(Progress, 0., 1.);
			const double Remaining = (1. - T) * (1. - T);
			const double Offset = (bBossFight ? 112. : 21.) + (bBossFight ? 44. : 33.) * (1. - Remaining * (1. - T));
			const double Inset = Offset + Anchor.Width * .5 + 6.;
			if (ViewWidth > 2. * Inset && (Anchor.X < Inset || Anchor.X > ViewWidth - Inset))
			{
				bLeft = Anchor.X > ViewWidth * .5;
			}
			Anchor.X += bLeft ? -Offset : Offset;
			Anchor.Y -= 60. * (1. - Remaining);
			if (bBossFight && Header.Width > 0. && std::abs(Anchor.X - Header.X) < (Anchor.Width + Header.Width) * .5 + 4.)
			{
				Anchor.Y = std::max(Anchor.Y, Header.Y + Anchor.Height + 6. + 42. * Remaining);
			}
			return Place(Anchor, true);
		}

		/** 가까운 빈 자리부터 찾고, 몬스터와 동떨어질 만큼 멀리 옮기지 않는다. */
		FLabelRect Place(FLabelRect Anchor, bool bDamage = false, bool bLoot = false, bool bPeripheral = false)
		{
			FLabelRect Best = Anchor;
			// 화면 밖의 이름표를 가장자리로 끌어와 쌓지 않는다. 자리가 없으면 폭 0으로 돌려준다.
			if (bPeripheral)
			{
				Best.Width = 0.;
				if ((ViewWidth > 0. && (Anchor.X < 0. || Anchor.X > ViewWidth))
					|| (ViewHeight > 0. && (Anchor.Y < 0. || Anchor.Y > ViewHeight)))
				{
					return Best;
				}
			}
			const size_t PanelCost = Used.size() + Drops.size() + 1;
			double Shift = ViewWidth + ViewHeight;
			size_t Fewest = PanelCost * 2;
			const int Rows = bDamage || bLoot ? 5 : 3;
			for (int Row = 0; Row < Rows; ++Row)
			{
				for (const int Side : { 0, -1, 1, -2, 2 })
				{
					FLabelRect Box = Anchor;
					// 먼저 가까운 세 자리를 채운다. 여러 공격이 동시에 들어오면 양쪽에 두 자리 더 허용한다.
					if (std::abs(Side) == 2 && Row == 0)
					{
						continue;
					}
					Box.X += Side * (bLoot ? Anchor.Width + 6. : bDamage ? 72. : 58.);
					Box.Y -= Row * (Anchor.Height + 5.);
					if (ViewWidth >= Box.Width + 12.)
					{
						const double Inset = Box.Width * .5 + 6.;
						Box.X = std::clamp(Box.X, Inset, ViewWidth - Inset);
					}
					if (HeaderDisplaces(Box, false))
					{
						Box.Y = Header.Y + Box.Height + 5.;
					}
					if (ViewHeight >= Box.Height + 12.)
					{
						Box.Y = std::clamp(Box.Y, Box.Height + 6., ViewHeight - 6.);
					}
					if (Box.Y < Box.Height)
					{
						continue;
					}
					const bool bCovered = std::any_of(Panels.begin(), Panels.end(),
						[&Box](const FLabelRect& Panel) { return Panel.Overlaps(Box); });
					if (bCovered && bPeripheral)
					{
						continue;
					}
					size_t Count = bCovered ? PanelCost : 0;
					for (const auto& Taken : Used)
					{
						Count += Taken.Overlaps(Box);
					}
					if (bLoot)
					{
						for (const auto& Drop : Drops)
						{
							Count += Drop.Overlaps(Box);
						}
					}
					// 같은 물건 바로 위의 두 번째 줄이 옆 칸보다 가깝다.
					const double Distance = std::abs(Box.X - Anchor.X) + std::abs(Box.Y - Anchor.Y);
					if (Count < Fewest || (bLoot && Count == Fewest && Distance < Shift))
					{
						Best = Box;
						Fewest = Count;
						Shift = Distance;
					}
					if (Count == 0 && (!bLoot || Distance < 1.))
					{
						Used.push_back(Box);
						return Box;
					}
				}
			}
			// 대상과 피해 숫자가 지도 한가운데에 있으면 가까운 후보들이 전부 가려진다.
			// 이때만 패널 둘레까지 넓힌다. 다른 이름표가 있으면 원래 자리를 지킨다.
			if (!bPeripheral && Fewest >= PanelCost)
			{
				double Nearest = ViewWidth + ViewHeight;
				for (const FLabelRect& Panel : Panels)
				{
					if (!Panel.Overlaps(Anchor))
					{
						continue;
					}
					const auto CheckEdge = [&](double X, double Y)
					{
						const FLabelRect Box{ X, Y, Anchor.Width, Anchor.Height };
						const double Distance = std::abs(X - Anchor.X) + std::abs(Y - Anchor.Y);
						if (Distance >= Nearest || X < Box.Width * .5 + 6. || X > ViewWidth - Box.Width * .5 - 6.
							|| Y < Box.Height + 6. || Y > ViewHeight - 6. || (Header.Width > 0. && Header.Overlaps(Box)))
						{
							return;
						}
						const auto Overlap = [&Box](const FLabelRect& Other) { return Other.Overlaps(Box); };
						if (!std::any_of(Panels.begin(), Panels.end(), Overlap) && !std::any_of(Used.begin(), Used.end(), Overlap))
						{
							Nearest = Distance;
							Best = Box;
						}
					};
					const double Gap = (Panel.Width + Anchor.Width) * .5 + 6.;
					CheckEdge(Panel.X - Gap, Anchor.Y);
					CheckEdge(Panel.X + Gap, Anchor.Y);
					CheckEdge(Anchor.X, Panel.Y - Panel.Height - 5.);
					CheckEdge(Anchor.X, Panel.Y + Anchor.Height + 5.);
				}
			}
			if (Best.Width > 0.)
			{
				Used.push_back(Best);
			}
			return Best;
		}

	private:
		double ViewWidth = 0.;
		double ViewHeight = 0.;
		std::vector<FLabelRect> Panels;
		std::vector<FLabelRect> Drops;
		FLabelRect Header{};
		FLabelRect Player{};
		std::vector<FLabelRect> Used;
	};
}
