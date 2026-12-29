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

	/** 지금(bContact면 몸에 닿던 때)의 칼끝. +X가 칼이 지나가는 쪽, +Y가 날 끝이다. 휘두르는 중이 아니면 false다. */
	bool Blade(FTransform& Out, bool bContact = false) const;

	/** 곧 몸에 닿는다. 피해 소식이 칼보다 먼저 왔을 때 이펙트가 기다린다. */
	bool AboutToLand() const { return !History.IsEmpty() && AboutToLand(History.Last().Time, Contact, End); }
	/** 회전처럼 닿는 때가 따로 없는 동작(Contact가 End)과 0.12초보다 먼 때에는 기다리지 않는다. */
	static bool AboutToLand(float Time, float Contact, float End) { return Contact < End && Time < Contact && Contact - Time < .12f; }

	/** 띠를 그리는 스킬인가. 띠는 더 쓰지 않기로 해 하나씩 걷어낸다. 101은 칼의 자리만 재서 칼날 조각을 그 길에 놓는다. */
	static bool Draws(uint32 SkillId) { return SkillId != 101; }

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
	bool bDrawn = true;
	FLinearColor Color = FLinearColor::White;
	/** 잔상의 바깥쪽을 검 끝보다 멀리 뻗는 배율. */
	double Reach = 1.;
	float Start = 0.f;
	/** 칼이 몸에 닿는 때. */
	float Contact = 0.f;
	float TraceEnd = 0.f;
	float End = 0.f;
};
