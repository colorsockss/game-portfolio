#pragma once

#include "CoreMinimal.h"
#include "Components/InstancedStaticMeshComponent.h"

#include "MmoGroundContacts.generated.h"

class USkeletalMeshComponent;
class USkeletalMesh;
class UMmoFootsteps;
namespace MmoData { struct FGameData; }

/** 가까운 캐릭터와 전리품이 땅을 가리는 정도를 공용 평면 인스턴스에 모은다. */
UCLASS(Transient)
class UMmoGroundContacts final : public UInstancedStaticMeshComponent
{
	GENERATED_BODY()

public:
	void SetUp(const MmoData::FGameData& Data);
	void BeginFrame(float DeltaTime, bool bEnabled);
	void Collect(const USkeletalMeshComponent& Body, float Strength, float FeetFade);
	void CollectLoot(const UStaticMeshComponent& Prop, float Strength);
	void Flush();

	/** 골격별로 한 번만 확인하는 접지 본이다. */
	struct FFootRig
	{
		explicit FFootRig(const USkeletalMesh& Mesh);
		struct FJoint
		{
			int32 Index;
			int32 Pair;
		};
		TArray<FJoint, TInlineAllocator<6>> Feet;
		int32 PairCount = 1;
	};

private:
	const FFootRig& RigOf(USkeletalMesh* Mesh);
	void AddContact(const FVector& Origin, const FVector& Forward, double Length, double Width, float Weight);

	TMap<TWeakObjectPtr<USkeletalMesh>, FFootRig> Rigs;
	UPROPERTY(Transient)
	TObjectPtr<UMmoFootsteps> Steps;

	TArray<FTransform> Contacts;
	TArray<float> Weights;
};
