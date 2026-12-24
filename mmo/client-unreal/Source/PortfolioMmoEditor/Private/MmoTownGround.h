#pragma once

#include "CoreMinimal.h"

/**
 * 휴대폰의 마을 땅. M_Ground는 석판, 줄눈, 이끼, 문양을 픽셀마다 텍스처 24번과 약 1,900번의 계산으로 만드는데 시간에 따라 바뀌는 것이 없다.
 * 광장이 든 땅 조각을 그 재질로 한 번 그려 두 장(T_TownGroundColor: 색과 금속, T_TownGroundSurface: 요철·거칠기·가림)에 담고, 휴대폰은
 * 그것만 읽는다(MI_TownGround, AMmoTerrain). 땅의 재질, 마스크, 가림이 바뀌면 다시 굽는다.
 */
namespace MmoTownGround
{
	/** M_Ground와 MI_Ground로 다시 굽고 저장한다. 실패하면 까닭을 남기고 false. */
	bool Bake();
}
