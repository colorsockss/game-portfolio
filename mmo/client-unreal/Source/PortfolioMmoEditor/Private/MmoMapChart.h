#pragma once

#include "Game/MmoMapObject.h"

struct FMmoFieldLayout;

namespace MmoMapChart
{
	struct FPlaced
	{
		int32 Kind = 0;
		int32 X = 0;
		int32 Z = 0;
		int32 Rotation = 0;

		/** 내보내는 차례: 종류, z, x, 방향. */
		bool operator<(const FPlaced& Other) const
		{
			return Kind != Other.Kind ? Kind < Other.Kind : Z != Other.Z ? Z < Other.Z : X != Other.X ? X < Other.X : Rotation < Other.Rotation;
		}
	};

	/** 필드 지면의 색을 미리 읽어 지도와 미니맵이 함께 쓰는 음영 지도를 굽는다. */
	bool Bake(const FMmoFieldLayout& Layout, const TMap<int32, FMmoMapObjectKind>& Kinds, TConstArrayView<FPlaced> Objects);
}
