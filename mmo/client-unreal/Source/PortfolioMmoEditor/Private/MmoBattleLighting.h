#pragma once

#include "CoreMinimal.h"

class AActor;
class ULocalFogVolumeComponent;

namespace MmoBattleLighting
{
	/** 지역 번호는 맵의 Battle01부터 시작한다. */
	void Apply(AActor& Floor, int32 Index);
	void ApplyMist(ULocalFogVolumeComponent& Mist, int32 Index);
}
