#pragma once

#include "CoreMinimal.h"
#include "Components/ScaleBox.h"
#include "MmoTouchScale.generated.h"

/**
 * 기기에 맞춰 내용을 키우는 상자. 같은 위젯이 PC에서는 PointerScale배, 휴대폰에서는 손가락에 맞는 크기로 보인다.
 * 창은 생성기의 Window가, HUD는 묶음마다 이 상자로 감싼다. 화면을 넘치는 창은 바깥의 줄이는 상자가 다시 맞춘다.
 */
UCLASS()
class PORTFOLIOMMO_API UMmoTouchScale : public UScaleBox
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere)
	float TouchScale = 1.5f;

	/** 터치 기기가 아닐 때의 배율. 화면을 가득 쓰는 창(제작, 강화)만 키운다. */
	UPROPERTY(EditAnywhere)
	float PointerScale = 1.0f;

	virtual void SynchronizeProperties() override;
};
