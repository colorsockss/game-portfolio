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
	/** 캐릭터 창에서 가까이 보는 정도(0 평소 ~ 1 가까이). 이름표 층이 그만큼 흐려진다. */
	float PortraitAmount() const { return Portrait; }

	AMmoCharacter();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void CalcCamera(float DeltaSeconds, FMinimalViewInfo& View) override;

	/** 카메라를 당기거나 민다. 양수가 가까이다. */
	void Zoom(float Amount);

	/** 서버가 정한 자리로 순간 이동한다(PositionReset). Location은 지면의 자리다. */
	void Teleport(const FVector& Location);

	/** 카메라를 흔든다(내가 맞음은 기본 세기, 큰 스킬의 착지는 연출 표의 세기. 105). 콘솔 변수 Mmo.CameraShake가 0이면 흔들지 않는다. */
	void Shake(float Strength = 12.0f);
	/** 큰 착지의 순간 화면 전체를 그 색으로 밝혔다가 놓는다. Weight는 0–1이다. 흔들림을 껐으면 이것도 하지 않는다. */
	void Flash(const FLinearColor& Color, float Weight);
	/** 스킬이 터진 자리의 풀을 바깥으로 눕힌다. Radius(cm)까지 퍼졌다가 다시 선다. Delay초 뒤에 시작한다. */
	void Gust(const FVector& At, double Radius, float Delay);

	/** 필드에서 내 캐릭터와 손에 든 장비만 받는 측면 반사광을 카메라 방향에 맞춘다. */
	void UpdateSideLight(bool bHigh, UStaticMeshComponent* Weapon);

	/** 전투 표식과 같은 대상의 몸통을 카메라에서 볼 수 있게 한다. */
	void SetCombatCenter(const TOptional<FVector>& Center, float Size) { CombatCenter = Center; CombatSize = Size; }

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
	/** 노리는 대상의 키를 사람 키로 나눈 값(1 이상). 큰 몸은 가린 것을 그만큼 넓게 걷는다. */
	float CombatSize = 1.f;
	TArray<FVector> NearbyBodies;
	TMap<TWeakObjectPtr<UStaticMeshComponent>, FOpenings> Occluders;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY(Transient)
	TObjectPtr<URectLightComponent> SideLight;

	/** 고른 카메라 거리(휠과 두 손가락). 카메라가 놓일 자리가 막는 것 안이면 그보다 당긴다. */
	float WantedArmLength = 0.0f;

	/** 캐릭터 창을 열고 서 있는 동안 앞에서 가까이 보는 정도(0 평소 ~ 1 가까이)와 그 시선의 방향. */
	float Portrait = 0.0f;
	bool bAlone = false;
	/** 가까이 보는 동안 몸 앞의 키 큰 풀꽃을 숨기고, 끝나면 제자리에 되돌린다. */
	void ClearView(bool bClear);
	struct FHiddenPlant
	{
		TWeakObjectPtr<class UHierarchicalInstancedStaticMeshComponent> Mesh;
		int32 Index;
		FTransform Transform;
	};
	TArray<FHiddenPlant> HiddenPlants;
	FRotator PortraitView = FRotator::ZeroRotator;
	double LastCombat = -100.0;

	/** 흔들림이 끝나는 때(초, FPlatformTime)와 그 세기(cm). */
	double ShakeUntil = 0.0;
	FVector GustAt = FVector::ZeroVector;
	double GustRadius = 0.;
	float GustAge = 1.f;
	float ShakeStrength = 0.0f;

	/** 모습을 불러오는 동안 보이는 단순한 메시. */
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Placeholder;
};
