#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"

#include "MmoCharacter.generated.h"

class UCameraComponent;
class UMaterialParameterCollection;
class URectLightComponent;
class USpringArmComponent;
class UStaticMeshComponent;

/**
 * 내 캐릭터. UMmoEntitySubsystem이 내 개체가 들어오면 만들어 플레이어 컨트롤러에 붙이고, 나가면(끊김) 지운다.
 * 이동 컴포넌트가 걷기를 맡고, 위치는 AMmoPlayerController가 Move로 보낸다. 카메라는 컨트롤러의 회전을 따른다.
 */
UCLASS()
class AMmoCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AMmoCharacter();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	/** 카메라를 당기거나 민다. 양수가 가까이다. */
	void Zoom(float Amount);

	/** 서버가 정한 자리로 순간 이동한다(PositionReset). Location은 지면의 자리다. */
	void Teleport(const FVector& Location);

	/** 카메라를 흔든다(내가 맞음은 기본 세기, 큰 스킬의 착지는 연출 표의 세기. 105). 콘솔 변수 Mmo.CameraShake가 0이면 흔들지 않는다. */
	void Shake(float Strength = 12.0f);

	/** 필드에서 내 캐릭터와 손에 든 장비만 받는 측면 반사광을 카메라 방향에 맞춘다. */
	void UpdateSideLight(bool bHigh, UStaticMeshComponent* Weapon);

	/** 전투 표식과 같은 대상의 몸통을 카메라에서 볼 수 있게 한다. */
	void SetCombatCenter(const TOptional<FVector>& Center) { CombatCenter = Center; }

	/** 전투 대상과 독립적으로, 화면에 그리는 근접 몬스터의 가슴 위치만 전달한다. */
	void SetNearbyBodies(TConstArrayView<FVector> Bodies) { NearbyBodies.Reset(Bodies.Num()); NearbyBodies.Append(Bodies); }

	UStaticMeshComponent& PlaceholderMesh() const { return *Placeholder; }

private:
	/** 건물·산·수관이 나를 가리면 화면 중심을 비우고, 벗어나면 되돌린다(97). */
	void FadeOccluders(float DeltaSeconds);

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USpringArmComponent> CameraArm;

	/** 내 몸과 선택 대상 앞의 가림이 서로 독립적으로 열리고 닫힌다. */
	struct FOpenings
	{
		float Player = 0.f;
		FVector3f Enemy = FVector3f::ZeroVector;
		FVector3f Branch = FVector3f::ZeroVector;
	};
	// 풀숲 앞에서 몸이 가리지 않도록 지면 식물 재질에 두 지점을 전달한다.
	UPROPERTY(Transient)
	TObjectPtr<UMaterialParameterCollection> FieldTouch;
	FVector3f TargetBend = FVector3f::ZeroVector;
	TOptional<FVector> CombatCenter;
	TArray<FVector> NearbyBodies;
	TMap<TWeakObjectPtr<UStaticMeshComponent>, FOpenings> Occluders;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY(Transient)
	TObjectPtr<URectLightComponent> SideLight;

	/** 고른 카메라 거리(휠과 두 손가락). 카메라가 놓일 자리가 막는 것 안이면 그보다 당긴다. */
	float WantedArmLength = 0.0f;

	/** 흔들림이 끝나는 때(초, FPlatformTime)와 그 세기(cm). */
	double ShakeUntil = 0.0;
	float ShakeStrength = 0.0f;

	/** 모습을 불러오는 동안 보이는 단순한 메시. */
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Placeholder;
};
