#pragma once

#include "Game/MmoMapObject.h"

struct FMmoFieldLayout;
class UWorld;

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

	/** 만들어진 필드를 위에서 내려다본 그림을 찍어 지도와 미니맵이 함께 쓰는 텍스처로 저장한다. 렌더링이 켜져 있어야 한다. */
	bool Bake(UWorld& World, const FMmoFieldLayout& Layout);
}
