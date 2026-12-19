#pragma once

#include "GameFramework/Actor.h"

#include "MmoStageCamera.generated.h"

class UCameraComponent;
class UMaterialInstanceDynamic;

/** 긴 지팡이를 든 자세도 가로로 좁은 화면 안에 들어오게 투영 중심을 옮긴다. */
UCLASS(Transient, NotPlaceable)
class AMmoStageCamera : public AActor
{
	GENERATED_BODY()

public:
	AMmoStageCamera();
	UCameraComponent* GetCameraComponent() const { return Camera.Get(); }
	void FrameHero(int32 Key, UMaterialInstanceDynamic* Background);
	virtual void CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult) override;

private:
	UPROPERTY()
	TObjectPtr<UCameraComponent> Camera;

	TWeakObjectPtr<UMaterialInstanceDynamic> Gallery;
	double LeftExtent = 0.;
	float PreviousShift = -1.f;
};
