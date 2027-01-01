#include "Game/MmoCharacter.h"
#include "Screen/MmoScreens.h"

#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Game/MmoCharacterLook.h"
#include "Game/MmoEntityActor.h"
#include "Game/MmoFootsteps.h"
#include "Game/MmoMapObject.h"
#include "Game/MmoPlayerCover.h"
#include "GameFramework/PlayerController.h"
#include "Game/MmoDev.h"
#include "Game/MmoFieldLayout.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "UiScreenManager.h"
#include "UObject/UObjectIterator.h"
#include "World/Units.h"

namespace
{
	// 16:9에서 중심을 지나는 화면 너비는 약 23.7 m다. 기본 자세의 기사가 화면 높이의 약 11%다.
	constexpr float DefaultArmLength = 3650.0f;
	constexpr float MinArmLength = 1800.0f;
	constexpr float MaxArmLength = 5000.0f;
	constexpr float FieldOfView = 36.0f;

	/** 나를 가리는 맵의 것의 사라진 정도(0 다 보임 ~ 1 안 보임. 97). 몸이 있는 자리만 완전히 걷어 낸다. */
	constexpr float OccluderFade = 1.0f;
	// 가리는 메시의 깊이 대신 화면 가운데에 있는 몸까지의 거리를 전달한다.
	constexpr int32 OccluderDepthIndex = 4;
	constexpr int32 CombatOpeningIndex = 5;
	constexpr int32 BranchOpeningIndex = 9;
	const FName PlayerBrush(TEXT("PlayerBrush"));
	const FName TargetBrush(TEXT("TargetBrush"));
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
	// 전체와 그늘의 채도, 비네팅은 지역 볼륨을 따른다. 여기서 덮으면 지역의 설정이 화면에 닿지 않는다.
	FPostProcessSettings& Lens = Camera->PostProcessSettings;
	Lens.bOverride_MotionBlurAmount = true;
	Lens.MotionBlurAmount = 0.f;
	// 스킬의 빛이 튀어 보이려면 둘레가 어두워야 한다. 그림자를 밝히는 국소 노출을 끄고, 암부와 중간 밝기를 눌러 검정을 만든다.
	// 엔진의 명부는 햇빛 받은 땅(0.5)부터라 그대로 채도를 올리면 모랫길에 샛노란 얼룩이 진다. 땅보다 밝은 스킬의 빛에서 시작하게 옮긴다.
	// 채도는 조금만 올린다. 1.4로 두면 뜨거운 불이 흰색으로 넘어가지 못하고 샛노랑이나 주황 한 색으로 잘려, 이펙트의 결이 물감처럼 평평해진다.
	Lens.bOverride_LocalExposureShadowContrastScale = true;
	Lens.LocalExposureShadowContrastScale = 1.05f;
	Lens.bOverride_LocalExposureHighlightContrastScale = true;
	Lens.LocalExposureHighlightContrastScale = 1.f;
	Lens.bOverride_ColorGainMidtones = true;
	Lens.ColorGainMidtones = FVector4(1., 1., 1., .85);
	Lens.bOverride_ColorCorrectionHighlightsMin = true;
	Lens.ColorCorrectionHighlightsMin = 1.f;
	Lens.bOverride_ColorCorrectionHighlightsMax = true;
	Lens.ColorCorrectionHighlightsMax = 2.5f;
	Lens.bOverride_ColorSaturationHighlights = true;
	Lens.ColorSaturationHighlights = FVector4(1., 1., 1., 1.15);
	// 엔진의 파랑 보정(기본값 .6)은 밝은 보라와 파랑을 희끄무레하게 뺀다. 이펙트의 색이 죽으므로 끈다.
	Lens.bOverride_BlueCorrection = true;
	Lens.BlueCorrection = 0.f;
	// 블룸 여섯 겹의 비율(가는 것부터). 휴대폰용 렌더러는 가는 두 겹을 절반으로 깎고 BloomSizeScale을 쓰지 않아, 기본값(.35 .14 .12 .066 .066 .061)으로는
	// 넓은 안개만 남아 이펙트가 솜뭉치처럼 뭉개진다. 심 바로 옆에서 가파르게 떨어지게 옮긴다. 넓은 겹(4~6)은 터지는 순간의
	// 과장된 번짐을 만든다. 비우면 스킬의 번짐이 절반으로 줄어 번쩍임이 약해지므로 남긴다. 첫 겹은 절반, 둘째 겹은 한 배 반으로 더해진다.
	const float Bloom[] = { 1.f, .16f, .03f, .01f, .015f, .04f };
	Lens.bOverride_Bloom1Tint = Lens.bOverride_Bloom2Tint = Lens.bOverride_Bloom3Tint = true;
	Lens.bOverride_Bloom4Tint = Lens.bOverride_Bloom5Tint = Lens.bOverride_Bloom6Tint = true;
	FLinearColor* const Tints[] = { &Lens.Bloom1Tint, &Lens.Bloom2Tint, &Lens.Bloom3Tint, &Lens.Bloom4Tint, &Lens.Bloom5Tint, &Lens.Bloom6Tint };
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Bloom); ++Index)
	{
		*Tints[Index] = FLinearColor(Bloom[Index], Bloom[Index], Bloom[Index]);
	}
	Lens.bOverride_FilmToe = true;
	Lens.FilmToe = .59f;
	// 캐릭터의 거리에 초점을 두고 화면 위아래의 먼 곳과 가까운 곳만 흐린다. 실제 렌즈로는 이 거리에서 흐려지지 않아 센서를 크게 잡는다.
	// 이동 중에도 싸우는 거리(앞뒤 약 8 m)는 1픽셀 안팎이라 또렷하다. 초점 거리는 줌을 따라간다(Tick).
	Lens.bOverride_DepthOfFieldEnabled = true;
	Lens.DepthOfFieldEnabled = true;
	Lens.bOverride_DepthOfFieldFstop = true;
	Lens.DepthOfFieldFstop = 1.f;
	Lens.bOverride_DepthOfFieldSensorWidth = true;
	Lens.DepthOfFieldSensorWidth = 150.f;
	Lens.bOverride_DepthOfFieldFocalDistance = true;
	Lens.DepthOfFieldFocalDistance = DefaultArmLength;
	Lens.bOverride_ColorOffset = true;
	Lens.ColorOffset = FVector4(0., 0., 0., -.0024);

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

void AMmoCharacter::UpdateSideLight(bool bHigh, UStaticMeshComponent* Weapon)
{
	// 0번 채널의 태양과 지역 광색을 보존하고, 1번 채널에는 플레이어의 메시만 둔다.
	static const bool bCompare = MmoDev::Has(TEXT("MmoNoSideLight"));
	const bool bEnabled = bHigh && !bCompare && GetWorld()->GetFeatureLevel() >= ERHIFeatureLevel::SM5 && GetMesh()->IsVisible();
	GetMesh()->SetLightingChannels(true, bEnabled, false);
	const float Painted = FMath::Lerp(bEnabled || bCompare ? 0.f : 1.f, 2.f, Portrait);
	GetMesh()->SetCustomPrimitiveDataFloat(MmoCharacterLook::HeroLightIndex, Painted);
	if (Weapon)
	{
		Weapon->SetCustomPrimitiveDataFloat(MmoCharacterLook::HeroLightIndex, Painted);
		Weapon->SetLightingChannels(true, bEnabled, false);
	}
	if (!bEnabled)
	{
		if (SideLight && SideLight->IsVisible())
		{
			SideLight->SetVisibility(false);
		}
		return;
	}
	if (!SideLight)
	{
		SideLight = NewObject<URectLightComponent>(this);
		SideLight->SetMobility(EComponentMobility::Movable);
		SideLight->SetLightingChannels(false, true, false);
		SideLight->SetCastShadows(false);
		SideLight->bAffectTranslucentLighting = false;
		SideLight->SetAffectGlobalIllumination(false);
		SideLight->SetAffectReflection(false);
		SideLight->SetVolumetricScatteringIntensity(0.f);
		SideLight->SetIndirectLightingIntensity(0.f);
		SideLight->SetIntensityUnits(ELightUnits::Candelas);
		// 밝은 설원과 어두운 숲 사이에서 반사광의 변화 폭만 완화한다.
		SideLight->InverseExposureBlend = .3f;
		SideLight->SetIntensity(46.f);
		SideLight->SetSourceWidth(64.f);
		SideLight->SetSourceHeight(147.f);
		SideLight->SetAttenuationRadius(366.f);
		SideLight->SetLightColor(FLinearColor(.76f, .87f, 1.f));
		SideLight->SetupAttachment(GetRootComponent());
		SideLight->RegisterComponent();
	}
	// 캐릭터가 도는 동안 광원까지 함께 돌지 않게 시선의 수평각만 쓴다.
	const FRotator Heading(0., FMath::Lerp(GetControlRotation(), PortraitView, Portrait).Yaw, 0.);
	const FVector Offset = Heading.RotateVector(FVector(93., 144., 75.));
	SideLight->SetWorldLocationAndRotation(GetActorLocation() + Offset, (FVector(0., 0., 34.) - Offset).Rotation());
	SideLight->SetVisibility(true);
}

void AMmoCharacter::Gust(const FVector& At, double Radius, float Delay)
{
	GustAt = At;
	GustRadius = Radius;
	GustAge = -Delay;
	if (UMmoFootsteps* Water = FindComponentByClass<UMmoFootsteps>())
	{
		Water->Ripple(At, Radius, Delay);
	}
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

void AMmoCharacter::Flash(const FLinearColor& Color, float Weight)
{
	const APlayerController* Player = Cast<APlayerController>(GetController());
	APlayerCameraManager* View = Player ? Player->PlayerCameraManager.Get() : nullptr;
	if (Weight <= 0.f || !CVarCameraShake.GetValueOnGameThread() || !View)
	{
		return;
	}
	// 색을 덮으면(카메라 페이드) 어두운 곳까지 떠서 안개처럼 흐려진다. 밝기를 곱하면 어두운 곳은 남는다. 크게 곱하면 화면이 한 색으로 물들어 이펙트의 모양과 심이 묻힌다.
	// 톤매퍼의 색 표에서 곱하므로 화면을 덮는 판을 따로 그리지 않는다.
	const FLinearColor Hue = FMath::Lerp(Color / FMath::Max(Color.GetMax(), UE_SMALL_NUMBER), FLinearColor::White, .3f);
	View->bEnableColorScaling = true;
	View->ColorScale = FVector::OneVector + FVector(Hue.R, Hue.G, Hue.B) * (.45 * FMath::Min(Weight, 1.f));
	View->SetDesiredColorScale(FVector::OneVector, .25f);
}

void AMmoCharacter::CalcCamera(float DeltaSeconds, FMinimalViewInfo& View)
{
	Super::CalcCamera(DeltaSeconds, View);
	APlayerController* Player = Cast<APlayerController>(GetController());
	const ULocalPlayer* Local = Player ? Player->GetLocalPlayer() : nullptr;
	// 걷거나 싸우는 동안은 둘레가 보여야 하므로 평소 시점으로 둔다. 자동 사냥이 다음 적을 고르는 틈에 카메라가 움찔하지 않게 조금 기다린다.
	const double Now = FPlatformTime::Seconds();
	if (CombatCenter.IsSet())
	{
		LastCombat = Now;
	}
	const bool bShow = Local && Local->GetSubsystem<UUiScreenManager>()->IsOpen(MmoScreen::EScreen::Character)
		&& GetVelocity().IsNearlyZero() && Now - LastCombat > 3.0;
	if (bShow && Portrait <= 0.f)
	{
		// 지평선이 들어오지 않게 내려다본다. 먼 곳을 그리지 않아 휴대폰에서도 평소보다 무겁지 않다.
		PortraitView = FRotator(-20., GetActorRotation().Yaw + 160., 0.);
	}
	Portrait = FMath::FInterpConstantTo(Portrait, bShow ? 1.f : 0.f, DeltaSeconds, 1.f / .55f);
	if (Player && (bAlone || Portrait > .35f))
	{
		// 가까이 볼 때는 둘레의 몬스터와 주민이 내 모습을 가리지 않게 이 화면에서만 뺀다.
		const bool bWasAlone = bAlone;
		bAlone = Portrait > .35f;
		if (bAlone != bWasAlone)
		{
			ClearView(bAlone);
		}
		Player->HiddenActors.Reset();
		if (bAlone)
		{
			for (TActorIterator<AMmoEntityActor> It(GetWorld()); It; ++It)
			{
				Player->HiddenActors.Add(*It);
			}
		}
	}
	if (Portrait <= 0.f)
	{
		return;
	}
	const float Near = FMath::SmoothStep(0.f, 1.f, Portrait);
	const float Far = CameraArm->TargetArmLength;
	// 창이 오른쪽을 덮으므로 몸을 화면 가운데보다 조금 왼쪽에 둔다.
	const FVector Body = GetActorLocation() + FVector(0., 0., 4.) + FRotationMatrix(PortraitView).GetUnitAxis(EAxis::Y) * 32.;
	FHitResult Wall;
	const bool bWall = GetWorld()->SweepSingleByChannel(Wall, Body, Body - PortraitView.Vector() * 690., FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(20.f),
		FCollisionQueryParams(NAME_None, false, this));
	const float Distance = FMath::Lerp(Far, bWall ? FMath::Max(Wall.Distance, 260.f) : 690.f, Near);
	const FVector Pivot = FMath::Lerp(View.Location + View.Rotation.Vector() * Far, Body, Near);
	const FRotator Look = FMath::Lerp(View.Rotation, PortraitView, Near);
	View.Location = Pivot - Look.Vector() * Distance;
	View.Rotation = Look;
	View.PostProcessSettings.DepthOfFieldFocalDistance = Distance;
}

void AMmoCharacter::ClearView(bool bClear)
{
	for (const FHiddenPlant& Plant : HiddenPlants)
	{
		if (UHierarchicalInstancedStaticMeshComponent* Mesh = Plant.Mesh.Get())
		{
			Mesh->UpdateInstanceTransform(Plant.Index, Plant.Transform, true, true, true);
		}
	}
	HiddenPlants.Reset();
	if (!bClear)
	{
		return;
	}
	// 20도로 내려다보므로 이보다 멀리 선 풀꽃은 몸을 가리지 않는다. 발목까지 오는 풀은 그대로 둔다.
	constexpr double Reach = 330., Side = 85., MinHeight = 45.;
	const FVector Feet = GetActorLocation() - FVector(0., 0., GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	const FVector Front = -FRotator(0., PortraitView.Yaw, 0.).Vector(), Right(-Front.Y, Front.X, 0.);
	for (TObjectIterator<UHierarchicalInstancedStaticMeshComponent> It; It; ++It)
	{
		if (It->GetWorld() != GetWorld() || !It->IsRegistered() || !It->GetStaticMesh())
		{
			continue;
		}
		const FBox Shape = It->GetStaticMesh()->GetBoundingBox();
		const double Wide = Shape.GetExtent().Size2D();
		for (const int32 Index : It->GetInstancesOverlappingSphere(Feet + Front * Reach * .5, Reach * .5 + Side, true))
		{
			FTransform Transform;
			It->GetInstanceTransform(Index, Transform, true);
			const FVector Offset = Transform.GetLocation() - Feet;
			const double Ahead = Offset | Front, Spread = Wide * Transform.GetMaximumAxisScale();
			if (Shape.Max.Z * Transform.GetScale3D().Z < MinHeight || Ahead < -Spread * .5 || Ahead > Reach || FMath::Abs(Offset | Right) > Side * .5 + Spread)
			{
				continue;
			}
			HiddenPlants.Add({ *It, Index, Transform });
			Transform.SetScale3D(FVector(.001));
			It->UpdateInstanceTransform(Index, Transform, true, true, true);
		}
	}
}

void AMmoCharacter::Zoom(float Amount)
{
	WantedArmLength = FMath::Clamp(WantedArmLength - Amount, MinArmLength, MaxArmLength);
}

void AMmoCharacter::BeginPlay()
{
	Super::BeginPlay();
	FieldTouch = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/Environment/Battles/MPC_FieldTouch.MPC_FieldTouch"));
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
	const auto Blocked = [&](float At) { return GetWorld()->OverlapBlockingTestByChannel(Pivot + Back * At, FQuat::Identity, ECC_Camera, Probe); };
	float Wall = Length;
	while (Length > 0.0f && Blocked(Length))
	{
		Wall = Length;
		Length -= 50.0f;
	}
	// 0.5 m 단위로 멈추면 몸이 움직이는 동안 카메라가 그만큼씩 튄다. 막힌 곳 바로 앞까지 좁힌다.
	for (Length = FMath::Max(Length, 0.f); Wall - Length > 1.f;)
	{
		const float Middle = (Length + Wall) * .5f;
		(Blocked(Middle) ? Wall : Length) = Middle;
	}
	CameraArm->TargetArmLength = FMath::Max(Length, 0.0f);
	Camera->PostProcessSettings.DepthOfFieldFocalDistance = CameraArm->TargetArmLength;
	// 안개는 얼마나 확대했든 캐릭터의 바로 앞에서 시작해 뒤로 갈수록 쌓인다.
	static IConsoleVariable* const FogStart = IConsoleManager::Get().FindConsoleVariable(TEXT("r.LocalFogVolume.GlobalStartDistance"));
	if (const float Start = CameraArm->TargetArmLength * .9f; FogStart && FogStart->GetFloat() != Start)
	{
		FogStart->Set(Start, ECVF_SetByCode);
	}

	// 식물마다 충돌을 두지 않는다. 거리가 먼 대상으로 전환하면 이전 자리를 먼저 놓아 준다.
	if (FieldTouch)
	{
		auto* Contact = GetWorld()->GetParameterCollectionInstance(FieldTouch);
		const FVector Here = GetActorLocation();
		Contact->SetVectorParameterValue(PlayerBrush, FLinearColor(Here.X, Here.Y, 1.f));
		const FVector Target = CombatCenter.Get(FVector::ZeroVector);
		const bool bTouch = CombatCenter.IsSet() && (TargetBend.Z == 0.f ||
			FVector2D::DistSquared(FVector2D(Target), FVector2D(TargetBend.X, TargetBend.Y)) < 180. * 180.);
		TargetBend.Z = FMath::FInterpConstantTo(TargetBend.Z, bTouch ? 1.f : 0.f, DeltaSeconds, 6.f);
		if (bTouch)
		{
			TargetBend.X = Target.X;
			TargetBend.Y = Target.Y;
		}
		// 스킬의 바람이 0.2초에 퍼져 풀을 눕히고, 풀은 0.6초에 걸쳐 되튀며 일어선다. 그동안 대상의 발밑 대신 그린다.
		constexpr float Spread = .2f, Settle = .6f;
		GustAge = FMath::Min(GustAge + DeltaSeconds, Spread + Settle);
		const float Left = 1.f - FMath::Max(GustAge - Spread, 0.f) / Settle;
		if (GustAge > 0.f && Left > 0.f)
		{
			const double Front = GustRadius * (1. - FMath::Square(1. - FMath::Min(GustAge / Spread, 1.f)));
			Contact->SetVectorParameterValue(TargetBrush, FLinearColor(GustAt.X, GustAt.Y, Left * Left * (1.f + .35f * FMath::Sin(18.f * (1.f - Left))), Front));
		}
		else
		{
			Contact->SetVectorParameterValue(TargetBrush, FLinearColor(TargetBend.X, TargetBend.Y, TargetBend.Z, 0.f));
		}
	}
	FadeOccluders(DeltaSeconds);
}

void AMmoCharacter::EndPlay(const EEndPlayReason::Type Reason)
{
	// 캐릭터를 바꾸면 이전 카메라가 가린 맵 오브젝트도 원래대로 돌린다.
	for (const auto& Pair : Occluders)
	{
		if (UStaticMeshComponent* Mesh = Pair.Key.Get())
		{
			Mesh->SetCustomPrimitiveDataFloat(MmoCharacterLook::PlaceholderFadeIndex, 0.f);
			Mesh->SetCustomPrimitiveDataVector3f(CombatOpeningIndex, FVector3f::ZeroVector);
			Mesh->SetCustomPrimitiveDataVector3f(BranchOpeningIndex, FVector3f::ZeroVector);
			AMmoMapObject::SetOpening(*Mesh, false);
		}
	}
	Occluders.Reset();
	if (!GetWorld()->bIsTearingDown)
	{
		// 캐릭터 창을 연 채 나가도 숨긴 풀꽃이 맵에 남게 한다.
		ClearView(false);
	}
	if (FieldTouch && !GetWorld()->bIsTearingDown)
	{
		auto* Contact = GetWorld()->GetParameterCollectionInstance(FieldTouch);
		Contact->SetVectorParameterValue(PlayerBrush, FLinearColor::Transparent);
		Contact->SetVectorParameterValue(TargetBrush, FLinearColor::Transparent);
	}
	Super::EndPlay(Reason);
}

void AMmoCharacter::FadeOccluders(float DeltaSeconds)
{
	// 채널을 막는 첫 물체에서 멈추므로 찾은 것을 빼고 다시 본다. 두 시선의 제외 목록은 공유하지 않는다.
	const auto FindBlockers = [this](const FVector& Point, float Radius, TSet<UStaticMeshComponent*>& Out, FCollisionQueryParams& Query)
	{
		const FCollisionShape Probe = FCollisionShape::MakeSphere(Radius);
		FHitResult Hit;
		for (int32 Index = 0; Index < MaxOccluders && GetWorld()->SweepSingleByChannel(Hit,
			Camera->GetComponentLocation(), Point, FQuat::Identity, ECC_Camera, Probe, Query); ++Index)
		{
			AActor* Actor = Hit.GetActor();
			if (!Actor)
			{
				break;
			}
			if (const auto* Object = Cast<AMmoMapObject>(Actor))
			{
				const FMmoMapObjectKind& Kind = Object->Kind();
				if (Kind.OccluderShape() != EMmoOccluderShape::Column ||
					MmoPlayerCover::ColumnBetween(Point, Camera->GetComponentLocation(), Object->GetActorLocation(),
						50. * FMath::Min(Kind.Width, Kind.Depth) + Radius))
				{
					Out.Add(&Object->Mesh());
				}
			}
			Query.AddIgnoredActor(Actor);
		}
	};
	TSet<UStaticMeshComponent*> Hiding;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(MmoOccluders), false, this);
	FindBlockers(GetActorLocation(), OccluderProbeRadius, Hiding, Params);

	TSet<UStaticMeshComponent*> BlockingTarget;
	TOptional<FVector2f> Offset;
	const auto* Player = Cast<APlayerController>(GetController());
	FVector2D Screen;
	if (Player && CombatCenter.IsSet() && Player->ProjectWorldLocationToScreen(CombatCenter.GetValue(), Screen))
	{
		int32 Width = 0, Height = 0;
		Player->GetViewportSize(Width, Height);
		Offset = MmoPlayerCover::ScreenOffset(Screen, Width, Height);
		if (Offset.IsSet())
		{
			FCollisionQueryParams ToTarget(SCENE_QUERY_STAT(MmoTargetOccluders), false, this);
			FindBlockers(CombatCenter.GetValue(), 66.f * CombatSize, BlockingTarget, ToTarget);
		}
	}

	// 수관은 카메라 이동을 막지 않는다. 몸에서 렌즈 쪽으로 수관이 닿을 거리까지만 기존 통행 상자를 검사한다.
	const FVector Body = GetActorLocation();
	const FVector ToCamera = Camera->GetComponentLocation() - Body;
	const float PivotDepth = FMath::RoundToFloat(ToCamera.Size());
	TMap<UStaticMeshComponent*, FVector2f> Branches;
	const bool bCheckCrowns = Player && !NearbyBodies.IsEmpty();
	const FVector Limit = Body + ToCamera.GetClampedToMaxSize(1450.);
	TArray<FHitResult> Nearby;
	GetWorld()->SweepMultiByObjectType(Nearby, Body, Limit, FQuat::Identity, FCollisionObjectQueryParams(ECC_WorldStatic),
		FCollisionShape::MakeSphere(bCheckCrowns ? 370.f : 130.f), FCollisionQueryParams(SCENE_QUERY_STAT(MmoCanopy), false, this));
	for (const FHitResult& Candidate : Nearby)
	{
		const auto* Tree = Cast<AMmoMapObject>(Candidate.GetActor());
		if (!Tree)
		{
			continue;
		}
		const FMmoMapObjectKind& Kind = Tree->Kind();
		const auto Shape = Kind.OccluderShape();
		if (Shape == EMmoOccluderShape::Awning)
		{
			// 통행 상자보다 넓게 뻗은 천막도 기존 근거리 검사에 들어온다. 뒤쪽에 서 있을 때만 내 시야를 연다.
			UStaticMeshComponent& Stall = Tree->Mesh();
			if (MmoPlayerCover::CrownBetween(Body, Limit, Stall.Bounds.GetBox()))
			{
				Hiding.Add(&Stall);
			}
			continue;
		}
		if (Shape != EMmoOccluderShape::Canopy)
		{
			continue;
		}
		UStaticMeshComponent& Crown = Tree->Mesh();
		const FBox Bounds = Crown.Bounds.GetBox();
		if (Kind.MeshKey == TEXT("tree") && MmoPlayerCover::CrownBetween(Body, Limit, Bounds.ExpandBy(16.)))
		{
			Hiding.Add(&Crown);
		}
		if (!bCheckCrowns)
		{
			continue;
		}
		// 수관에 걸린 적의 중심만 모은다. 적마다 월드를 다시 쓸거나 재질을 복제하지 않는다.
		FVector Sum = FVector::ZeroVector;
		int32 Count = 0;
		for (const FVector& Chest : NearbyBodies)
		{
			if (MmoPlayerCover::CrownBetween(Chest, Camera->GetComponentLocation(), Bounds))
			{
				Sum += Chest;
				++Count;
			}
		}
		if (Count && Player->ProjectWorldLocationToScreen(Sum / Count, Screen))
		{
			int32 Width = 0, Height = 0;
			Player->GetViewportSize(Width, Height);
			if (const auto Center = MmoPlayerCover::ScreenOffset(Screen, Width, Height))
			{
				Branches.Add(&Crown, Center.GetValue());
				Occluders.FindOrAdd(&Crown);
			}
		}
	}

	for (UStaticMeshComponent* Mesh : Hiding)
	{
		Occluders.FindOrAdd(Mesh);
	}
	for (UStaticMeshComponent* Mesh : BlockingTarget)
	{
		Occluders.FindOrAdd(Mesh);
	}
	for (auto It = Occluders.CreateIterator(); It; ++It)
	{
		UStaticMeshComponent* Mesh = It.Key().Get();
		if (!Mesh)
		{
			It.RemoveCurrent();
			continue;
		}
		Mesh->SetCustomPrimitiveDataFloat(OccluderDepthIndex, PivotDepth);
		auto& State = It.Value();
		const float Speed = 1.f / MmoCharacterLook::FadeSeconds;
		const float Next = FMath::FInterpConstantTo(State.Player, Hiding.Contains(Mesh) ? OccluderFade : 0.f, DeltaSeconds, Speed);
		if (Next != State.Player)
		{
			Mesh->SetCustomPrimitiveDataFloat(MmoCharacterLook::PlaceholderFadeIndex, Next);
			State.Player = Next;
		}
		// 가림이 끝난 메시에서는 마지막으로 보이던 위치에서 닫아 다른 적에게 구멍이 옮겨 가지 않게 한다.
		const bool bCover = BlockingTarget.Contains(Mesh);
		// 1까지는 걷히는 정도, 1을 넘는 만큼은 구멍의 크기다(configure_aperture).
		const float Amount = FMath::FInterpConstantTo(State.Enemy.Z, bCover ? OccluderFade * CombatSize : 0.f, DeltaSeconds, Speed * CombatSize);
		const FVector3f Enemy = bCover ? FVector3f(Offset.GetValue().X, Offset.GetValue().Y, Amount)
			: FVector3f(State.Enemy.X, State.Enemy.Y, Amount);
		if (Enemy != State.Enemy)
		{
			Mesh->SetCustomPrimitiveDataVector3f(CombatOpeningIndex, Enemy);
			State.Enemy = Enemy;
		}
		const auto* Center = Branches.Find(Mesh);
		const float Open = FMath::FInterpConstantTo(State.Branch.Z, Center ? 1.f : 0.f, DeltaSeconds, Speed);
		FVector2f Point(State.Branch.X, State.Branch.Y);
		if (Center)
		{
			// 한 마리가 빠졌을 때 구멍이 순간이동하지 않도록 처음 열린 뒤에만 중심을 보간한다.
			Point = State.Branch.Z == 0.f ? *Center : FMath::Lerp(Point, *Center, FMath::Min(1.f, 15.f * DeltaSeconds));
		}
		const FVector3f Branch(Point.X, Point.Y, Open);
		if (State.Branch != Branch)
		{
			Mesh->SetCustomPrimitiveDataVector3f(BranchOpeningIndex, Branch);
			State.Branch = Branch;
		}
		const bool bOpen = Next > 0.f || Amount > 0.f || Open > 0.f;
		AMmoMapObject::SetOpening(*Mesh, bOpen);
		if (!bOpen)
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
