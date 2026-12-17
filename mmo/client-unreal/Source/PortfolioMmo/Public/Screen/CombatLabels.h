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
		/** 놓은 표를 모두 잊는다(버퍼는 남겨 다음 프레임에 할당하지 않음). */
		void Clear()
		{
			for (const uint16_t Cell : Touched)
			{
				Cells[Cell].clear();
			}
			Touched.clear();
			Used.clear();
			Checked.clear();
		}

		/** 가까운 빈 자리부터 찾고, 몬스터와 동떨어질 만큼 멀리 옮기지 않는다. */
		FLabelRect Place(FLabelRect Anchor, bool bDamage = false, bool bLoot = false)
		{
			FLabelRect Best = Anchor;
			size_t Fewest = Used.size() + 1;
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
					if (Box.Y < Box.Height)
					{
						continue;
					}
					const size_t Count = Overlapping(Box);
					if (Count < Fewest)
					{
						Best = Box;
						Fewest = Count;
					}
					if (Count == 0)
					{
						Add(Box);
						return Box;
					}
				}
			}
			Add(Best);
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

		std::vector<FLabelRect> Used;

		/** 칸마다 그 칸에 닿는 표(Used의 번호), 표가 든 칸들, 표마다 마지막으로 견준 물음의 번호. */
		std::array<std::vector<uint32_t>, GridColumns * GridRows> Cells;
		std::vector<uint16_t> Touched;
		std::vector<uint64_t> Checked;
		uint64_t Query = 0;
	};
}
