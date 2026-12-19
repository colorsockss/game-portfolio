#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "World/Units.h"

namespace MmoScreen
{
	/** 전리품이 들어온 프레임에만 쓰는 화면 배치. 패킷의 위치와 상호작용 거리는 건드리지 않는다. */
	class FLootLayout
	{
	public:
		struct FSpot
		{
			int32_t X;
			int32_t Z;
		};

		void Reserve(FSpot Spot) { Taken.push_back(Spot); }

		template<class OpenLine>
		FSpot Place(FSpot Origin, const OpenLine& CanDraw)
		{
			const int32_t Gap = MmoWorld::Units::FromMeters(.65);
			const int32_t Radius = MmoWorld::Units::FromMeters(.75);
			const int32_t Limit = Gap + Radius;
			// 멀리 놓인 물건은 후보 위치마다 다시 검사하지 않는다.
			Nearby.clear();
			for (const FSpot& Other : Taken)
			{
				if (std::abs(Other.X - Origin.X) <= Limit && std::abs(Other.Z - Origin.Z) <= Limit)
				{
					Nearby.push_back(Other);
				}
			}
			const auto Clearance = [&](FSpot Point)
			{
				int32_t Best = Gap * Gap;
				for (const FSpot& Other : Nearby)
				{
					const int32_t X = Point.X - Other.X;
					const int32_t Z = Point.Z - Other.Z;
					Best = std::min(Best, X * X + Z * Z);
				}
				return Best;
			};
			FSpot Chosen = Origin;
			int32_t Space = Clearance(Origin);
			// 같은 지점에 떨어지면 첫 더미 둘레에 최대 여섯 더미가 들어간다.
			for (int Ring = 1; Ring <= 4 && Space < Gap * Gap; ++Ring)
			{
				// 격자로 반올림해도 대각선의 여섯 자리가 반경 안에 남도록 한다.
				const double Distance = (Radius - .5) * Ring * .25;
				for (int Step = 0; Step < 12 && Space < Gap * Gap; ++Step)
				{
					const double Angle = Step * 3.14159265358979323846 / 6.;
					const int32_t X = static_cast<int32_t>(std::round(std::cos(Angle) * Distance));
					const int32_t Z = static_cast<int32_t>(std::round(std::sin(Angle) * Distance));
					const FSpot Next{ Origin.X + X, Origin.Z + Z };
					const int32_t Score = Clearance(Next);
					if (X * X + Z * Z <= Radius * Radius && Score > Space && CanDraw(Next))
					{
						Space = Score;
						Chosen = Next;
					}
				}
			}
			Reserve(Chosen);
			return Chosen;
		}

	private:
		std::vector<FSpot> Taken;
		std::vector<FSpot> Nearby;
	};
}
