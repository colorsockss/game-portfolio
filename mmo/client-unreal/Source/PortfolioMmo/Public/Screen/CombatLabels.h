#pragma once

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

		bool Overlaps(const FLabelRect& Other) const
		{
			return std::abs(X - Other.X) < (Width + Other.Width) * .5 + 4.
				&& Y + 3. > Other.Y - Other.Height && Other.Y + 3. > Y - Height;
		}
	};

	class FCombatLabels
	{
	public:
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
					size_t Count = 0;
					for (const auto& Taken : Used)
					{
						Count += Taken.Overlaps(Box);
					}
					if (Count < Fewest)
					{
						Best = Box;
						Fewest = Count;
					}
					if (Count == 0)
					{
						Used.push_back(Box);
						return Box;
					}
				}
			}
			Used.push_back(Best);
			return Best;
		}

	private:
		std::vector<FLabelRect> Used;
	};
}
