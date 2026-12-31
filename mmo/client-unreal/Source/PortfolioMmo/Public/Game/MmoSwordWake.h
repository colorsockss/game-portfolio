#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "MmoSwordWake.generated.h"

class UAnimSequenceBase;

/** 기사의 칼끝이 지나간 길을 잰다. 그리지는 않는다. 이펙트가 이 길 위에 제 모양을 놓는다(AMmoFxActor::Follow). */
UCLASS(Transient)
class PORTFOLIOMMO_API UMmoSwordWake : public USceneComponent
{
	GENERATED_BODY()

public:
	UMmoSwordWake();
	void BeginSwing(UAnimSequenceBase* Sequence, uint32 SkillId);
	void StopSwing();

	/** 지금(bContact면 몸에 닿던 때)의 칼끝. +X가 칼이 지나가는 쪽, +Y가 날 끝이다. 휘두르는 중이 아니면 false다. */
	bool Blade(FTransform& Out, bool bContact = false) const;

	/** 지금 손에 든 칼. 원점이 손이고 +Y가 칼끝, +X가 날이 베는 쪽이다. 휘두르는 동작이 끝나면 거짓이다. */
	bool Held(FTransform& Out) const;

	/** 곧 몸에 닿는다. 피해 소식이 칼보다 먼저 왔을 때 이펙트가 기다린다. */
	bool AboutToLand() const { return !History.IsEmpty() && AboutToLand(History.Last().Time, Contact, End); }
	/** 회전처럼 닿는 때가 따로 없는 동작(Contact가 End)과 0.12초보다 먼 때에는 기다리지 않는다. */
	static bool AboutToLand(float Time, float Contact, float End) { return Contact < End && Time < Contact && Contact - Time < .12f; }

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
	float Start = 0.f;
	/** 칼이 몸에 닿는 때. */
	float Contact = 0.f;
	float TraceEnd = 0.f;
	float End = 0.f;
};
