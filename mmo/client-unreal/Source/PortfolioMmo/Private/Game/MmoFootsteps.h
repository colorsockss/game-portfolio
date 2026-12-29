#pragma once

#include "CoreMinimal.h"
#include "Components/InstancedStaticMeshComponent.h"

#include "MmoFootsteps.generated.h"

class UMaterialInstanceDynamic;
class USkeletalMeshComponent;
namespace MmoData { struct FGameData; }

/** 발목의 실제 월드 위치와 지면에서의 높이(cm). */
struct FMmoFootContact
{
	FVector Point = FVector::ZeroVector;
	int32 Joint = INDEX_NONE;
	double Lift = DBL_MAX;
};

/** 앞다리와 뒷다리가 서로의 접지를 지우지 않도록 한 쌍씩 추적한다. */
struct FMmoStride
{
	float Distance = 0.f;
	int32 Foot = INDEX_NONE;

	bool Advance(const FMmoFootContact& Step, float Moved, float Size, bool bPrint, bool bClaw = false);
	static bool Overlaps(const FVector& Point, const FVector& Previous, float Size)
	{
		return FVector::DistSquared2D(Point, Previous) < FMath::Square(22.f * Size);
	}
};

/** 물가의 파문과 눈이나 모래에 눌린 발자국을 하나의 인스턴스 묶음으로 그린다. */
UCLASS(Transient)
class UMmoFootsteps final : public UInstancedStaticMeshComponent
{
	GENERATED_BODY()

public:
	void SetUp(UStaticMesh* Plane, const MmoData::FGameData& Data);
	void BeginFrame(float DeltaTime, const FVector& Focus, bool bEnabled);
	void Touch(const FVector& Sole, const FVector& Forward, int32 Foot, float Size, float Weight);
	void Follow(const USkeletalMeshComponent& Body, TConstArrayView<FMmoFootContact> Pairs, float Size, float Weight);
	/** 스킬이 물 위에서 터진 자리에서 퍼지는 물결 세 겹. 물이 없는 맵에서는 아무것도 하지 않는다. Radius는 cm. */
	void Ripple(const FVector& At, double Radius, float Delay);
	void Flush();

private:
	struct FRegion
	{
		FVector2D Center;
		int32 Number;
	};

	struct FTrail
	{
		FVector Location;
		float Idle = 0.f;
		FMmoStride Strides[3]{};
	};

	// PowderStep.ush의 Seed 값과 맞춘다.
	enum class EPrint : uint8 { Boot, Paw, Claw };
	void Stamp(const FVector& Support, const FVector& Travel, float Size, float Weight, EPrint Pattern);

	struct FMark
	{
		FTransform Transform;
		float Weight;
		float Age;
		float Pattern;
	};

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Surface;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Powder;

	TArray<FRegion> Regions;
	TMap<TWeakObjectPtr<const USkeletalMeshComponent>, FTrail> Trails;
	TArray<FMark> Marks;
	TArray<FTransform> Transforms;
	TArray<float> Attributes;
	int32 Active = 0;
};
