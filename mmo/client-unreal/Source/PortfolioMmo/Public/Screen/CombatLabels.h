#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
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

	/**
	 * 겹치지 않게 표의 자리를 잡는다. 놓은 표는 화면을 나눈 격자의 칸에 적어 두고, 새 표는 닿는 칸의 표와만 견준다
	 * (115. 전에는 놓은 표 전부와 견줘 표가 많으면 표 수의 제곱으로 늘었음). 프레임마다 Clear로 비우고 다시 쓴다.
	 */
	class FCombatLabels
	{
	public:
		/** 놓은 표와 피할 자리를 모두 잊는다(버퍼는 남겨 다음 프레임에 할당하지 않음). */
		void Clear()
		{
			for (const uint16_t Cell : Touched)
			{
				Cells[Cell].clear();
			}
			Touched.clear();
			Used.clear();
			Checked.clear();
			Panels.clear();
			Drops.clear();
			Header = {};
			Player = {};
		}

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
					if (bPeripheral && (bCovered || Box.Y > Anchor.Y + Anchor.Height * .5))
					{
						if (Row == 0 && Side == 0)
						{
							// 고정 UI에 가리거나 몸통까지 끌려 내려올 이름은 옆으로 밀지 않고 감춘다. 밀면 다른 몬스터의 이름처럼 보인다.
							return Best;
						}
						continue;
					}
					size_t Count = (bCovered ? PanelCost : 0) + Overlapping(Box);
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
						Add(Box);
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
						if (!std::any_of(Panels.begin(), Panels.end(), Overlap) && Overlapping(Box) == 0)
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
				Add(Best);
			}
			return Best;
		}

	private:
		/** 격자: 칸 하나가 128×64이고 32×32칸(4096×2048). 그 밖의 표는 가장자리 칸에 든다(넣을 때와 찾을 때 똑같이 잘라 빠뜨리지 않음). */
		static constexpr int GridColumns = 32;
		static constexpr int GridRows = 32;

		struct FSpan
		{
			int Left;
			int Right;
			int Top;
			int Bottom;
		};

		/** 그 표와 겹칠 수 있는 표가 든 칸들. Overlaps의 여유(가로 4, 세로 3)만큼 넓힌다. */
		static FSpan SpanOf(const FLabelRect& Box)
		{
			const auto Column = [](double X) { return std::clamp(static_cast<int>(std::floor(X / 128.)), 0, GridColumns - 1); };
			const auto Row = [](double Y) { return std::clamp(static_cast<int>(std::floor(Y / 64.)), 0, GridRows - 1); };
			return { Column(Box.X - Box.Width * .5 - 4.), Column(Box.X + Box.Width * .5 + 4.), Row(Box.Y - Box.Height - 3.), Row(Box.Y + 3.) };
		}

		/** 놓은 표 가운데 그 표와 겹치는 것의 수. */
		size_t Overlapping(const FLabelRect& Box)
		{
			++Query;
			size_t Count = 0;
			const FSpan Span = SpanOf(Box);
			for (int Row = Span.Top; Row <= Span.Bottom; ++Row)
			{
				for (int Column = Span.Left; Column <= Span.Right; ++Column)
				{
					for (const uint32_t Index : Cells[Row * GridColumns + Column])
					{
						// 여러 칸에 걸친 표는 한 번만 센다.
						if (Checked[Index] != Query)
						{
							Checked[Index] = Query;
							Count += Used[Index].Overlaps(Box);
						}
					}
				}
			}
			return Count;
		}

		void Add(const FLabelRect& Box)
		{
			const uint32_t Index = static_cast<uint32_t>(Used.size());
			Used.push_back(Box);
			Checked.push_back(0);
			const FSpan Span = SpanOf(Box);
			for (int Row = Span.Top; Row <= Span.Bottom; ++Row)
			{
				for (int Column = Span.Left; Column <= Span.Right; ++Column)
				{
					std::vector<uint32_t>& Cell = Cells[Row * GridColumns + Column];
					if (Cell.empty())
					{
						Touched.push_back(static_cast<uint16_t>(Row * GridColumns + Column));
					}
					Cell.push_back(Index);
				}
			}
		}

		double ViewWidth = 0.;
		double ViewHeight = 0.;
		std::vector<FLabelRect> Panels;
		std::vector<FLabelRect> Drops;
		FLabelRect Header{};
		FLabelRect Player{};
		std::vector<FLabelRect> Used;

		/** 칸마다 그 칸에 닿는 표(Used의 번호), 표가 든 칸들, 표마다 마지막으로 견준 물음의 번호. */
		std::array<std::vector<uint32_t>, GridColumns * GridRows> Cells;
		std::vector<uint16_t> Touched;
		std::vector<uint64_t> Checked;
		uint64_t Query = 0;
	};
}
