#pragma once

#include "CoreMinimal.h"
#include "Components/StaticMeshComponent.h"
#include "MmoSwordWake.generated.h"

class UAnimSequenceBase;

/** 기사 검의 최종 포즈를 읽는다. 휘두르는 동안에만 갱신하고 다음 공격에서 같은 띠를 사용한다. */
UCLASS(Transient)
class PORTFOLIOMMO_API UMmoSwordWake : public UStaticMeshComponent
{
	GENERATED_BODY()

public:
	UMmoSwordWake();
	void BeginSwing(UAnimSequenceBase* Sequence, uint32 SkillId);
	void StopSwing();

protected:
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;

private:
	struct FPair
	{
		FVector Root;
		FVector Tip;
		FVector BodyLocation;
		float Time;
	};

	TWeakObjectPtr<UAnimSequenceBase> Motion;
	TArray<FPair> History;
	bool bSlashing = false;
	FLinearColor Color = FLinearColor::White;
	/** 잔상의 바깥쪽을 검 끝보다 멀리 뻗는 배율. */
	double Reach = 1.;
	float Start = 0.f;
	float TraceEnd = 0.f;
	float End = 0.f;
};
