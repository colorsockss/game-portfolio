#include "Game/MmoFxActor.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Game/MmoTerrain.h"
#include "World/Units.h"
#include "Game/MmoArrowFlight.h"
#include "Materials/MaterialInterface.h"

AMmoFxActor::AMmoFxActor()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

void AMmoFxActor::Start(const TArray<FMmoFxLayer>& Layers, float Hold, const FMmoFxLight& InLight, bool bEndAtHold)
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
		if (bEndAtHold)
		{
			// 시전이 짧아도 마지막 위치에 도달하도록 각 겹의 시작을 끝 시점에서 거꾸로 센다.
			FLive& Item = Live.Last();
			Item.Duration = FMath::Min(Hold, Item.Duration);
			Item.Layer.Delay = Hold - Item.Duration;
			// 요청과 서버 확인 사이 두 틱까지 궤적을 잇는다. 확인이나 취소가 먼저 오면 그 즉시 지운다.
			Item.Duration += 2.f / MmoWorld::Units::TicksPerSecond;
		}
	}
	if (Live.IsEmpty())
	{
		Destroy();
		return;
	}
	const FVector Location = GetActorLocation();
	const FQuat Facing = GetActorQuat();
	double Reach = 0.0;
	for (const FLive& Item : Live)
	{
		if (Item.Layer.bGround)
		{
			Reach = FMath::Max(Reach, Item.Mesh->GetStaticMesh()->GetBounds().BoxExtent.X * FMath::Max(Item.Layer.StartScale.X, Item.Layer.EndScale.X));
		}
	}
	GroundTilt = Facing.Inverse() * AMmoTerrain::GroundTilt(Location.X, Location.Y, Reach, GroundLift) * Facing;
	if (InLight.Intensity > 0.0f)
	{
		Light = InLight;
		LightComponent = NewObject<UPointLightComponent>(this);
		LightComponent->SetMobility(EComponentMobility::Movable);
		LightComponent->SetIntensityUnits(ELightUnits::Unitless);
		LightComponent->bUseInverseSquaredFalloff = false;
		LightComponent->LightFalloffExponent = 2.0f;
		LightComponent->SetIntensity(0.0f);
		// 원색 빛은 풀밭을 통째로 형광색으로 물들인다. 색은 이펙트가 내고 땅에는 바랜 빛만 비춘다.
		LightComponent->SetLightColor(Light.Color.Desaturate(.42f));
		LightComponent->SetAttenuationRadius(Light.Radius * 100.0f);
		LightComponent->SetCastShadows(false);
		LightComponent->SetupAttachment(GetRootComponent());
		LightComponent->RegisterComponent();
	}
}

UStaticMeshComponent* AMmoFxActor::AttachShot(UStaticMesh* Mesh)
{
	SetActorTickEnabled(false);
	UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this);
	Part->SetStaticMesh(Mesh);
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part->SetGenerateOverlapEvents(false);
	Part->SetCastShadow(false);
	Part->SetReceivesDecals(false);
	Part->SetupAttachment(GetRootComponent());
	Part->RegisterComponent();
	return Part;
}

void AMmoFxActor::StartBolt(const FMmoFxLayer& Bolt)
{
	BoltBody = AttachShot(Bolt.Mesh.Get());
	BoltBody->SetMaterial(0, Bolt.Material.Get());
	BoltBody->SetRelativeScale3D(Bolt.StartScale);
	BoltBody->SetCustomPrimitiveDataVector4(0, FVector4(Bolt.Color.R, Bolt.Color.G, Bolt.Color.B, 1.));
}

void AMmoFxActor::StartArrow(UStaticMesh* Arrow, UStaticMesh* Trail, const FMmoFxLayer* Aura)
{
	AttachShot(Arrow);
	ArrowTrail = AttachShot(Trail);
	// 화살촉이 원점이다. 깃의 끝부분에 잔상의 시작을 고정해 청록색 깃을 가리지 않는다.
	ArrowTrail->SetRelativeLocation(FVector(Arrow->GetBoundingBox().Min.X * .94, 0., 0.));
	if (Aura && Aura->Mesh.IsValid() && Aura->Material.IsValid())
	{
		ArrowAura = AttachShot(Aura->Mesh.Get());
		ArrowAura->SetMaterial(0, Aura->Material.Get());
		ArrowAura->SetRelativeScale3D(Aura->StartScale);
		ArrowAura->SetCustomPrimitiveDataVector4(0, FVector4(Aura->Color.R, Aura->Color.G, Aura->Color.B, 1.));
	}
}

void AMmoFxActor::SetLaunchOffset(const FVector& Offset)
{
	if ((BoltBody || ArrowTrail) && !Offset.ContainsNaN() && Offset.SizeSquared() < FMath::Square(320.))
	{
		LaunchOffset = Offset;
	}
}

void AMmoFxActor::MoveHoming(const FVector& Position, const FVector& Target, double Travel)
{
	// 발사 자세의 화살촉은 몸 중심에서 앞쪽으로 약 65cm다. 도착할 때까지 이 차이를 줄여 판정과 맞춘다.
	const FVector ToTarget = Target - Position;
	const double Left = ToTarget.Size2D();
	const double Length = FMath::Max(Travel + Left, 1.);
	const FVector Offset = LaunchOffset.Get(ToTarget.GetSafeNormal() * FMath::Min(ArrowTrail ? 65. : 42., Length));
	const FVector Start = ArrowTrail && LaunchOffset.IsSet() ? MmoArrowFlight::Homing(Offset, Length) : Offset;
	const FVector Tip = Position + Start * (Left / Length);
	const double Trail = LaunchOffset.IsSet() ? Travel * (Target - Tip).Size() / FMath::Max(Left, 1.) : Travel;
	MoveFlight(Tip, Target - Tip, Trail, false);
}

void AMmoFxActor::MoveLine(const FVector& Position, const FVector& Direction, double Travel)
{
	// 직선 발사체는 첫 구간에서만 손과 궤적을 잇는다. 그 이후에는 서버의 직선 위에 그대로 둔다.
	if (LaunchOffset.IsSet())
	{
		const FVector Offset = LaunchOffset.GetValue();
		if (ArrowTrail)
		{
			const auto Path = MmoArrowFlight::Line(Offset, Direction, Travel);
			MoveFlight(Position + Path.Offset, Path.Tangent, Travel, true);
			return;
		}
		const double Distance = FMath::Max(200., Offset.Size() + 85.);
		if (Travel < Distance)
		{
			const double Remaining = 1. - Travel / Distance;
			MoveFlight(Position + Offset * Remaining, Direction * Distance - Offset, Travel, true);
			return;
		}
	}
	MoveFlight(Position, Direction, Travel, true);
}

void AMmoFxActor::MoveFlight(const FVector& Position, const FVector& Direction, double Travel, bool bLine)
{
	FRotator Aim = Direction.Rotation();
	if (BoltBody)
	{
		// 이동량을 기준으로 회전과 잔상의 길이를 맞춰 프레임 속도와 무관하게 한다.
		Aim.Roll = Travel * 1.45;
		BoltBody->SetCustomPrimitiveDataFloat(4, static_cast<float>(Travel * .01));
		SetActorLocationAndRotation(Position, Aim);
		return;
	}
	SetActorLocationAndRotation(Position, Aim);
	const double Length = ArrowTrail->GetStaticMesh()->GetBoundingBox().GetSize().X;
	// 직선 스킬에는 금빛 중심 바깥에 가느다란 녹색 빛을 두르고, 기본 공격보다 길게 남긴다.
	const double Width = bLine ? 1.22 : 1.;
	ArrowTrail->SetCustomPrimitiveDataVector4(0, FVector4(4.1, 1.88, .19, bLine ? 1.7 : 1.));
	ArrowTrail->SetCustomPrimitiveDataFloat(4, static_cast<float>(Travel * .01));
	if (ArrowAura)
	{
		ArrowAura->SetCustomPrimitiveDataFloat(4, static_cast<float>(Travel * .01));
	}
	ArrowTrail->SetRelativeScale3D(FVector(FMath::Clamp(Travel / Length, .001, bLine ? 1.38 : 1.), Width, Width));
}

bool AMmoFxActor::LeadingSphere(FVector& Center, double& Radius) const
{
	if (Live.IsEmpty() || !Live[0].Mesh->IsVisible())
	{
		return false;
	}
	const FBoxSphereBounds& Bounds = Live[0].Mesh->Bounds;
	Center = Bounds.Origin;
	Radius = Bounds.SphereRadius;
	return Radius > 0.;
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
		Item.Mesh->SetRelativeLocation(FMath::Lerp(Layer.From, Layer.To, T * T) + FVector(0.0, 0.0, Layer.bGround ? GroundLift : 0.0) + (Layer.bImpact ? ImpactShift : FVector::ZeroVector));
		const FQuat Turn(FRotator(Layer.Rotation.Pitch, Layer.Rotation.Yaw + Layer.Spin * Local, Layer.Rotation.Roll));
		Item.Mesh->SetRelativeRotation(Layer.bGround ? GroundTilt * Turn : Turn);
		// 땅의 판은 위로 솟는 불과 연기보다 먼저 그린다.
		Item.Mesh->SetTranslucentSortPriority(Layer.bGround ? -1 : 0);
		Item.Mesh->SetRelativeScale3D(FMath::Lerp(Layer.StartScale, Layer.EndScale, Grow));
		Item.Mesh->SetCustomPrimitiveDataVector4(0, FVector4(Layer.Color.R, Layer.Color.G, Layer.Color.B, Opacity));
		Item.Mesh->SetCustomPrimitiveDataFloat(4, T);
	}
	if (!bAny)
	{
		Destroy();
	}
}
