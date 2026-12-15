#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"

#include "MmoBladeTrail.generated.h"

class UStaticMesh;

/** 애니메이션에서 미리 구운 띠를 동작의 재생 위치에 맞춰 드러낸다. */
UCLASS()
class PORTFOLIOMMO_API UMmoBladeTrail : public UAnimNotifyState
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category = "Mmo")
	TObjectPtr<UStaticMesh> TrailMesh;

	// 기본값은 기존 해골의 푸른 잔상이다. 공격 클립별로 발광색을 지정한다.
	UPROPERTY(EditAnywhere, Category = "Mmo")
	FLinearColor TrailColor = FLinearColor(0.38f, 1.95f, 3.25f, 1.f);

	virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration,
		const FAnimNotifyEventReference& EventReference) override;
	virtual void NotifyTick(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float FrameDeltaTime,
		const FAnimNotifyEventReference& EventReference) override;
	virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
		const FAnimNotifyEventReference& EventReference) override;
};
