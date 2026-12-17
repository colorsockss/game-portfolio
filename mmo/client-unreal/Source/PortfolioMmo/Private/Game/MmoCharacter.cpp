#include "Game/MmoCharacter.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Game/MmoCharacterLook.h"
#include "Game/MmoMapObject.h"
#include "Game/MmoDev.h"
#include "Game/MmoFieldLayout.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "World/Units.h"

namespace
{
	// 16:9에서 중심을 지나는 화면 너비는 약 23.7 m다. 기본 자세의 기사가 화면 높이의 약 11%다.
	constexpr float DefaultArmLength = 3650.0f;
	constexpr float MinArmLength = 1800.0f;
	constexpr float MaxArmLength = 5000.0f;
	constexpr float FieldOfView = 36.0f;

	/** 나를 가리는 맵의 것의 사라진 정도(0 다 보임 ~ 1 안 보임. 97). 화면 중심에서만 완전히 걷어 낸다. */
	constexpr float OccluderFade = 1.0f;
	/** 가리는 것을 찾는 구의 반지름(언리얼 단위). 몸의 가운데에서 몸통만큼. */
	constexpr float OccluderProbeRadius = 40.0f;
	/** 한 프레임에 찾는 가리는 것의 수. 카메라를 막는 것은 드물게 놓여 이만큼 겹치지 않는다. */
	constexpr int32 MaxOccluders = 4;
}

AMmoCharacter::AMmoCharacter()
{
	// 카메라가 놓일 자리를 프레임마다 본다(Tick).
	PrimaryActorTick.bCanEverTick = true;
	GetCapsuleComponent()->InitCapsuleSize(34.0f, 90.0f);

	// 서버의 이동 검증(속도 예산은 이 속도의 1.1배)과 같은 최대 속도로 걷는다. 출발과 멈춤은 한 프레임이다: 서버가 보는 쪽에 알리는 빠르기가
	// 최대 속도에 감속을 곱한 값이라(54), 가속하는 동안이 있으면 다른 클라이언트가 그 빠르기로 앞질러 그린다.
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->MaxWalkSpeed = MmoWorld::Units::MaxSpeedMetersPerSecond * 100.0;
	Movement->MaxAcceleration = 1.0e6;
	Movement->BrakingDecelerationWalking = 1.0e6;
	Movement->bOrientRotationToMovement = true;
	Movement->RotationRate = FRotator(0.0, 720.0, 0.0);
	bUseControllerRotationYaw = false;

	// 메시의 발을 캡슐의 바닥(지면)에 맞춘다.
	MmoCharacterLook::SetUpBody(*GetMesh(), FVector(0.0, 0.0, -90.0));

	CameraArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraArm"));
	CameraArm->SetupAttachment(GetCapsuleComponent());
	CameraArm->TargetArmLength = DefaultArmLength;
	CameraArm->bUsePawnControlRotation = true;
	// 스프링 암의 충돌은 캐릭터에서 카메라까지의 선을 보아, 건물이 캐릭터를 가리기만 해도 카메라를 당긴다. 설계는 가려지는 것은 그대로 두고
	// 카메라가 건물이나 산 안에 들어가지 않게만 하므로, 카메라가 놓일 자리만 Tick에서 본다.
	CameraArm->bDoCollisionTest = false;
	WantedArmLength = DefaultArmLength;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(CameraArm, USpringArmComponent::SocketName);
	// 넓은 휴대폰에서는 양옆을 더 보여 주고 캐릭터의 세로 비율은 유지한다.
	Camera->SetAspectRatio(16.0f / 9.0f);
	Camera->bOverrideAspectRatioAxisConstraint = true;
	Camera->SetAspectRatioAxisConstraint(AspectRatio_MaintainYFOV);
	Camera->SetFieldOfView(FieldOfView);
	// 달리면서 바닥과 머리 위 글자가 흐려지지 않도록 필드 카메라만 조정한다.
	Camera->PostProcessSettings.bOverride_MotionBlurAmount = true;
	Camera->PostProcessSettings.MotionBlurAmount = 0.f;
	Camera->PostProcessSettings.bOverride_ColorSaturation = true;
	Camera->PostProcessSettings.ColorSaturation = FVector4(.98, .92, .96, 1.);
	Camera->PostProcessSettings.bOverride_VignetteIntensity = true;
	Camera->PostProcessSettings.VignetteIntensity = .53f;

	// 캡슐의 가운데가 원기둥의 가운데다.
	Placeholder = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Placeholder"));
	Placeholder->SetupAttachment(GetCapsuleComponent());
	MmoCharacterLook::SetUpPlaceholder(*Placeholder, FVector::ZeroVector);
}

namespace
{
	/** 카메라 흔들림을 켜고 끄는 한 곳(처음 값은 켬). 설정 창의 줄과 기기에 남기는 것은 77이 이 값에 잇는다. */
	TAutoConsoleVariable<bool> CVarCameraShake(TEXT("Mmo.CameraShake"), true, TEXT("Shake the camera a little when my character is hit."));

	/** 흔들림의 길이(초). 세기는 Shake가 받는다(기본 12 cm). */
	constexpr double ShakeSeconds = 0.2;
}

void AMmoCharacter::Shake(float Strength)
{
	if (!CVarCameraShake.GetValueOnGameThread())
	{
		return;
	}
	// 흔들리는 중이면 남은 세기와 새 세기 중 센 것으로 다시 시작한다.
	const double Left = FMath::Max(0.0, ShakeUntil - FPlatformTime::Seconds()) / ShakeSeconds;
	ShakeStrength = FMath::Max(Strength, static_cast<float>(ShakeStrength * Left));
	ShakeUntil = FPlatformTime::Seconds() + ShakeSeconds;
}

void AMmoCharacter::Zoom(float Amount)
{
	WantedArmLength = FMath::Clamp(WantedArmLength - Amount, MinArmLength, MaxArmLength);
}

void AMmoCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

#if WITH_EDITOR
	// 검수 시 실제 캐릭터와 서버 좌표는 건드리지 않고 시점만 옮긴다.
	static const bool bSurvey = MmoDev::Has(TEXT("MmoFieldReview"));
	if (bSurvey && IsLocallyControlled())
	{
		static const TOptional<FMmoFieldLayout> Layout = FMmoFieldLayout::Load();
		if (Layout && GFrameCounter >= 60)
		{
			const int32 Index = 1 + ((GFrameCounter - 60) / 20) % 10;
			for (const auto& Zone : Layout->Zones)
			{
				if (Zone.Battle == Index)
				{
					const FIntPoint P = Zone.Rect.Min + Zone.Rect.Max;
					CameraArm->TargetOffset = FVector(P.Y * 50., P.X * 50., 100.) - GetActorLocation();
					CameraArm->TargetArmLength = 4750.f;
					break;
				}
			}
		}
		return;
	}
#endif


	// 흔들림: 남은 시간만큼 줄어드는 무작위 자리로 카메라 팔의 끝을 옮긴다.
	const double ShakeLeft = ShakeUntil - FPlatformTime::Seconds();
	CameraArm->SocketOffset = ShakeLeft > 0.0 ? FMath::VRand() * ShakeStrength * (ShakeLeft / ShakeSeconds) : FVector::ZeroVector;

	// 카메라가 놓일 자리(반지름 0.3 m)가 카메라를 막는 것(건물과 테두리의 산의 상자. ECC_Camera) 안이면 밖으로 나올 때까지 0.5 m씩 당긴다.
	// 나무·바위·울타리와 캐릭터는 카메라를 막지 않는다.
	const AController* Owner = GetController();
	if (!Owner)
	{
		return;
	}
	const FVector Pivot = CameraArm->GetComponentLocation();
	const FVector Back = -Owner->GetControlRotation().Vector();
	const FCollisionShape Probe = FCollisionShape::MakeSphere(30.0f);
	// 줌 입력과 가림 해제는 부드럽게 따라가되, 충돌할 때는 같은 프레임에 당긴다.
	float Length = FMath::FInterpTo(CameraArm->TargetArmLength, WantedArmLength, DeltaSeconds, 12.f);
	while (Length > 0.0f && GetWorld()->OverlapBlockingTestByChannel(Pivot + Back * Length, FQuat::Identity, ECC_Camera, Probe))
	{
		Length -= 50.0f;
	}
	CameraArm->TargetArmLength = FMath::Max(Length, 0.0f);

	FadeOccluders(DeltaSeconds);
}

void AMmoCharacter::FadeOccluders(float DeltaSeconds)
{
	// 카메라에서 몸의 가운데까지 카메라를 막는 상자(건물과 테두리의 산만 ECC_Camera를 막음)를 찾는다. 막는 채널은 첫 것에서 멈추므로 찾은 것을 빼고 다시 본다.
	TSet<UStaticMeshComponent*> Hiding;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(MmoOccluders), false, this);
	const FCollisionShape Probe = FCollisionShape::MakeSphere(OccluderProbeRadius);
	FHitResult Hit;
	for (int32 Index = 0; Index < MaxOccluders && GetWorld()->SweepSingleByChannel(Hit, Camera->GetComponentLocation(), GetActorLocation(), FQuat::Identity, ECC_Camera, Probe, Params); ++Index)
	{
		AActor* Actor = Hit.GetActor();
		if (!Actor)
		{
			break;
		}
		if (const AMmoMapObject* Object = Cast<AMmoMapObject>(Actor))
		{
			Hiding.Add(&Object->Mesh());
		}
		Params.AddIgnoredActor(Actor);
	}

	for (UStaticMeshComponent* Mesh : Hiding)
	{
		Occluders.FindOrAdd(Mesh, 0.0f);
	}
	for (auto It = Occluders.CreateIterator(); It; ++It)
	{
		UStaticMeshComponent* Mesh = It.Key().Get();
		if (!Mesh)
		{
			It.RemoveCurrent();
			continue;
		}
		const float Target = Hiding.Contains(Mesh) ? OccluderFade : 0.0f;
		const float Next = FMath::FInterpConstantTo(It.Value(), Target, DeltaSeconds, 1.0f / MmoCharacterLook::FadeSeconds);
		if (Next != It.Value())
		{
			// 산과 건물의 머티리얼은 같은 슬롯에서 가림 정도를 읽는다.
			Mesh->SetCustomPrimitiveDataFloat(MmoCharacterLook::PlaceholderFadeIndex, Next);
			It.Value() = Next;
		}
		if (Next == 0.0f)
		{
			It.RemoveCurrent();
		}
	}
}

void AMmoCharacter::Teleport(const FVector& Location)
{
	GetCharacterMovement()->StopMovementImmediately();
	SetActorLocation(Location + FVector(0.0, 0.0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight()), false, nullptr, ETeleportType::TeleportPhysics);
}
