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
	/** 마을은 공용 후처리에서 노출만 올린다. Extent는 상자의 반 크기(cm)다. */
	void ApplyTown(AActor& Town, const FVector& Extent);
	void ApplyMist(ULocalFogVolumeComponent& Mist, int32 Index);
}
