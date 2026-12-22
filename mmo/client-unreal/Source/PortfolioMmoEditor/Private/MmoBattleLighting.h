#pragma once

#include "CoreMinimal.h"

class AActor;
class UBoxComponent;
class UPostProcessComponent;
class ULocalFogVolumeComponent;
class USpotLightComponent;

namespace MmoBattleLighting
{
	/** 지역 번호는 맵의 Battle01부터 시작한다. */
	void Apply(AActor& Floor, int32 Index);
	void ConfigureFill(USpotLightComponent& Fill, int32 Index);
	void ConfigureGrade(UPostProcessComponent& Volume, UBoxComponent& Bounds, int32 Index);
	void ApplyMist(ULocalFogVolumeComponent& Mist, int32 Index);
}
