#include "Game/MmoFxActor.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Game/MmoTerrain.h"
#include "Materials/MaterialInterface.h"

AMmoFxActor::AMmoFxActor()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

void AMmoFxActor::Start(const TArray<FMmoFxLayer>& Layers, float Hold, const FMmoFxLight& InLight)
{
	for (const FMmoFxLayer& Layer : Layers)
	{
		UStaticMesh* Mesh = Layer.Mesh.Get();
		UMaterialInterface* Material = Layer.Material.Get();
		if (!Mesh || !Material)
		{
			continue;
		}
		UStaticMeshComponent* Component = NewObject<UStaticMeshComponent>(this);
		Component->SetStaticMesh(Mesh);
		Component->SetMaterial(0, Material);
		Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Component->SetCastShadow(false);
		Component->SetReceivesDecals(false);
		Component->SetupAttachment(GetRootComponent());
		Component->SetVisibility(false);
		Component->RegisterComponent();
		Live.Add({ Layer, Layer.bHold ? FMath::Max(Layer.Duration, Hold) : Layer.Duration, Component });
	}
	if (Live.IsEmpty())
	{
		Destroy();
		return;
	}
	const FVector Location = GetActorLocation();
	const FQuat Facing = GetActorQuat();
	GroundTilt = Facing.Inverse() * FQuat::FindBetweenNormals(FVector::UpVector, AMmoTerrain::GroundNormal(Location.X, Location.Y)) * Facing;
	if (InLight.Intensity > 0.0f)
	{
		Light = InLight;
		LightComponent = NewObject<UPointLightComponent>(this);
		LightComponent->SetMobility(EComponentMobility::Movable);
		LightComponent->SetIntensityUnits(ELightUnits::Unitless);
		LightComponent->bUseInverseSquaredFalloff = false;
		LightComponent->LightFalloffExponent = 2.0f;
		LightComponent->SetIntensity(0.0f);
		LightComponent->SetLightColor(Light.Color);
		LightComponent->SetAttenuationRadius(Light.Radius * 100.0f);
		LightComponent->SetCastShadows(false);
		LightComponent->SetupAttachment(GetRootComponent());
		LightComponent->RegisterComponent();
	}
}

void AMmoFxActor::StartArrow(UStaticMesh* Arrow, UStaticMesh* Trail)
{
	SetActorTickEnabled(false);
	const auto Attach = [this](UStaticMesh* Mesh)
	{
		UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this);
		Part->SetStaticMesh(Mesh);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetGenerateOverlapEvents(false);
		Part->SetCastShadow(false);
		Part->SetReceivesDecals(false);
		Part->SetupAttachment(GetRootComponent());
		Part->RegisterComponent();
		return Part;
	};
	Attach(Arrow);
	ArrowTrail = Attach(Trail);
	// 원점은 화살촉이다. 깃 앞에서 금빛이 시작되고, M_Fx의 밝은 머리를 거기 고정한다.
	ArrowTrail->SetRelativeLocation(FVector(Arrow->GetBoundingBox().Min.X * .84, 0., 0.));
	ArrowTrail->SetCustomPrimitiveDataVector4(0, FVector4(5.5, 2.65, .31, 1.));
	ArrowTrail->SetCustomPrimitiveDataFloat(4, .8f);
}

void AMmoFxActor::MoveArrow(const FVector& Position, const FVector& Target, double Travel)
{
	// 발사 자세의 화살촉은 몸 중심에서 앞쪽으로 약 65cm다. 도착할 때까지 이 차이를 줄여 판정과 맞춘다.
	const FVector ToTarget = Target - Position;
	const double Left = ToTarget.Size2D();
	const double Offset = FMath::Min(65., Travel + Left) * Left / FMath::Max(Travel + Left, 1.);
	const FVector Tip = Position + ToTarget.GetSafeNormal() * Offset;
	SetActorLocationAndRotation(Tip, ToTarget.Rotation());
	const double Length = ArrowTrail->GetStaticMesh()->GetBoundingBox().GetSize().X;
	ArrowTrail->SetRelativeScale3D(FVector(FMath::Clamp(Travel / Length, .001, 1.), 1., 1.));
}

void AMmoFxActor::Finish()
{
	if (FinishedAt < 0.0f)
	{
		FinishedAt = Age;
	}
}

void AMmoFxActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	const float Ending = FinishedAt < 0.0f ? 1.0f : 1.0f - (Age - FinishedAt) / FinishSeconds;
	bool bAny = false;
	if (LightComponent)
	{
		// 0.05초에 켜지고 남은 시간의 제곱으로 꺼진다.
		const float Local = Age - Light.Delay;
		const float Left = Local < 0.0f ? 0.0f : 1.0f - Local / Light.Duration;
		const float Glow = Left <= 0.0f ? 0.0f : FMath::Min(Local / 0.05f, 1.0f) * FMath::Square(Left) * FMath::Max(Ending, 0.0f);
		LightComponent->SetIntensity(Light.Intensity * Glow);
		bAny |= Left > 0.0f && Ending > 0.0f;
	}
	for (FLive& Item : Live)
	{
		const FMmoFxLayer& Layer = Item.Layer;
		const float Local = Age - Layer.Delay;
		if (Local < 0.0f && Ending > 0.0f)
		{
			// 아직 나타나지 않음(끝내는 중이면 나타나지 않고 끝남).
			bAny = true;
			continue;
		}
		if (Local >= Item.Duration || Ending <= 0.0f)
		{
			Item.Mesh->SetVisibility(false);
			continue;
		}
		bAny = true;
		const float T = Local / Item.Duration;
		const float Grow = 1.0f - FMath::Square(1.0f - T);
		const float Opacity = FMath::Clamp(FMath::Min(Layer.FadeIn > 0.0f ? Local / Layer.FadeIn : 1.0f,
			Layer.FadeOut > 0.0f ? (Item.Duration - Local) / Layer.FadeOut : 1.0f), 0.0f, 1.0f) * FMath::Max(Ending, 0.0f);
		Item.Mesh->SetVisibility(true);
		Item.Mesh->SetRelativeLocation(FMath::Lerp(Layer.From, Layer.To, T * T));
		const FQuat Turn(FRotator(Layer.Rotation.Pitch, Layer.Rotation.Yaw + Layer.Spin * Local, Layer.Rotation.Roll));
		Item.Mesh->SetRelativeRotation(Layer.bGround ? GroundTilt * Turn : Turn);
		Item.Mesh->SetRelativeScale3D(FMath::Lerp(Layer.StartScale, Layer.EndScale, Grow));
		Item.Mesh->SetCustomPrimitiveDataVector4(0, FVector4(Layer.Color.R, Layer.Color.G, Layer.Color.B, Opacity));
		Item.Mesh->SetCustomPrimitiveDataFloat(4, T);
	}
	if (!bAny)
	{
		Destroy();
	}
}
