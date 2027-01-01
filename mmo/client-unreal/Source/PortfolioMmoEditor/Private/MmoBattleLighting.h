#pragma once

#include "CoreMinimal.h"

class AActor;
class UBoxComponent;
class UPostProcessComponent;
class ALocalFogVolume;
class ULocalFogVolumeComponent;
class USpotLightComponent;

namespace MmoBattleLighting
{
	/** 후처리 상자는 캐릭터가 아니라 카메라가 들어왔는지로 켜진다. 플레이 카메라는 기본 줌에서 캐릭터보다 이만큼(cm) 물러나 있으므로 상자도 함께 옮긴다. */
	inline const FVector CameraOffset(-1930., -1930., 0.);

	/** 지역 번호는 맵의 Battle01부터 시작한다. */
	void Apply(AActor& Floor, int32 Index);
	void ConfigureFill(USpotLightComponent& Fill, int32 Index);
	void ConfigureGrade(UPostProcessComponent& Volume, UBoxComponent& Bounds, int32 Index);
	/** 마을은 공용 후처리에서 노출과 색조만 바꾼다. Extent는 상자의 반 크기(cm)다. */
	void ApplyTown(AActor& Town, const FVector& Extent);
	/** 구역 번호가 아닌 안개의 자리. */
	inline constexpr int32 FieldMist = 0;
	inline constexpr int32 TownMist = -1;
	void ApplyMist(ULocalFogVolumeComponent& Mist, int32 Index);
	/** 들판의 안개를 전투 구역(중심 Zone) 앞까지 밀어낸다. */
	void KeepMistOut(ALocalFogVolume& Field, const FVector& Zone);
}
