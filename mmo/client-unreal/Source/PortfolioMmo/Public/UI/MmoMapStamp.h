#pragma once

#include "CoreMinimal.h"
#include "Engine/AssetUserData.h"
#include "MmoMapStamp.generated.h"

/** 지도 그림을 구운 때의 구역과 통행 격자. 그림이 낡으면 현재 격자로 바로 그린다. */
UCLASS()
class PORTFOLIOMMO_API UMmoMapStamp : public UAssetUserData
{
	GENERATED_BODY()

public:
	static constexpr const TCHAR* Package = TEXT("/Game/UI/Art/T_FieldChart");
	static constexpr const TCHAR* Path = TEXT("/Game/UI/Art/T_FieldChart.T_FieldChart");

	UPROPERTY()
	uint32 GridCrc = 0;
};
