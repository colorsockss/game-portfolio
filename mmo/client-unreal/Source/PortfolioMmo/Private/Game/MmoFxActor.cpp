#include "Game/MmoFxActor.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Game/MmoTerrain.h"
#include "World/Units.h"
#include "Game/MmoArrowFlight.h"
#include "Game/MmoSwordWake.h"
#include "Materials/MaterialInterface.h"
#include "Engine/World.h"
#include "Interfaces/Interface_PostProcessVolume.h"

AMmoFxActor::AMmoFxActor()
{
	PrimaryActorTick.bCanEverTick = true;
	// 칼의 자취와 같은 때에 돈다. 먼저 돌면 휘두르는 칼보다 한 프레임 뒤처진다.
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

float AMmoFxActor::Glare(const AActor& Actor)
{
	// 초원의 블룸(field_light.py). 이펙트의 빛은 여기서 맞췄다.
	constexpr float Field = 4.f;
	float Bloom = Field;
	// 우선순위가 낮은 것부터 늘어서 있다. 뒤의 것이 앞의 것을 덮는다.
	for (IInterface_PostProcessVolume* const Volume : Actor.GetWorld()->PostProcessVolumes)
	{
		const FPostProcessVolumeProperties Zone = Volume->GetProperties();
		if (!Zone.bIsEnabled || !Zone.Settings->bOverride_BloomIntensity)
		{
			continue;
		}
		float Share = Zone.BlendWeight;
		if (!Zone.bIsUnbound)
		{
			float Away = 0.f;
			Volume->EncompassesPoint(Actor.GetActorLocation(), 0.f, &Away);
			Share *= Away < 0.f ? 0.f : 1.f - Away / FMath::Max(Zone.BlendRadius, 1.f);
		}
		Bloom = FMath::Lerp(Bloom, Zone.Settings->BloomIntensity, FMath::Clamp(Share, 0.f, 1.f));
	}
	// 모자란 만큼 그대로 곱하면(던전 6.7배) 심이 굵게 뭉갠다.
	return FMath::Pow(FMath::Clamp(Field / FMath::Max(Bloom, .1f), 1.f, 7.f), .6f) - 1.f;
}

void AMmoFxActor::Start(const TArray<FMmoFxLayer>& Layers, float Hold, const FMmoFxLight& InLight, bool bEndAtHold)
{
	const float Flare = Glare(*this);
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
		Component->SetTranslucentSortPriority(Layer.bBehind ? -1 : 0);
		Component->SetupAttachment(GetRootComponent());
		Component->SetVisibility(false);
		// 같은 연출을 되풀이해도 알갱이와 결의 무늬가 달라지게 하는 수.
		Component->SetCustomPrimitiveDataFloat(5, static_cast<float>(FMath::RandRange(0, 31)));
		Component->SetCustomPrimitiveDataFloat(GlareIndex, Flare);
		Component->RegisterComponent();
		Live.Add({ Layer, Layer.bHold ? FMath::Max(Layer.Duration, Hold - Layer.Delay) : Layer.Duration, Component });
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
	// 칼을 볼 수 없을 때에는 오른쪽 어깨 위에서 왼쪽 아래로 벤 것으로 본다.
	SwingTurn = Facing * FRotationMatrix::MakeFromX(FVector(.2, -.5, -.84)).ToQuat();
	GroundTilt = Facing.Inverse() * AMmoTerrain::GroundTilt(Location.X, Location.Y, Reach, GroundLift) * Facing;
	if (InLight.Intensity > 0.0f)
	{
		Light = InLight;
		LightComponent = NewObject<UPointLightComponent>(this);
		LightComponent->SetMobility(EComponentMobility::Movable);
		LightComponent->SetIntensityUnits(ELightUnits::Unitless);
		LightComponent->bUseInverseSquaredFalloff = false;
		// 빛은 이펙트 가까이에만 모은다. 완만하게 퍼지면 몇 미터 떨어진 풀밭까지 허옇게 바래 이펙트의 윤곽이 묻힌다.
		LightComponent->LightFalloffExponent = 6.0f;
		LightComponent->SetIntensity(0.0f);
		// 원색에 가까운 빛이라야 초록 풀밭이 스킬의 색으로 물든다. 조금 바래게 해 형광색을 피하고, 제곱해 약한 채널을 눌러 땅이 허옇게 뜨지 않게 한다.
		const FLinearColor Hue = Light.Color.Desaturate(.26f);
		LightComponent->SetLightColor(Hue * Hue);
		LightComponent->SetAttenuationRadius(Light.Radius * 100.0f);
		LightComponent->SetCastShadows(false);
		LightComponent->SetupAttachment(GetRootComponent());
		LightComponent->RegisterComponent();
	}
}

void AMmoFxActor::Grow(double Scale)
{
	SetActorScale3D(FVector(Scale));
	GroundScale = 1. / FMath::Max(Scale, 1.);
	for (FLive& Item : Live)
	{
		// 가닥과 알갱이의 굵기에서 셰이더가 덜어 낼 몫(MmoPlayerVfx.inl의 SwarmMotion).
		Item.Mesh->SetCustomPrimitiveDataFloat(6, static_cast<float>(1. - GroundScale));
	}
}

void AMmoFxActor::MoveImpact(const FVector& Place)
{
	ImpactShift = GetActorTransform().InverseTransformPosition(Place);
	// 빛은 맞은 자리에서 난다. 몸 가운데 두면 화면에서는 타격 아래의 땅만 물든다.
	if (LightComponent)
	{
		LightComponent->SetRelativeLocation(ImpactShift);
	}
}

void AMmoFxActor::Follow(const UMmoSwordWake* Wake, bool bHit)
{
	Sword = Wake;
	bAwaitsBlade = bHit && Wake && Wake->AboutToLand();
	if (Wake)
	{
		AddTickPrerequisiteComponent(const_cast<UMmoSwordWake*>(Wake));
	}
	FTransform Blade;
	if (Wake && Wake->Blade(Blade, true))
	{
		SwingTurn = Blade.GetRotation();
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
	Part->SetCustomPrimitiveDataFloat(GlareIndex, Glare(*this));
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

void AMmoFxActor::StartArrow(UStaticMesh* Arrow, UStaticMesh* Trail, const FMmoFxLayer* Aura, const FLinearColor& Hue)
{
	if (Hue.A > 0.f)
	{
		TrailColor = Hue * TrailColor.GetMax() * 1.6f;
	}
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

bool AMmoFxActor::LeadFrom(const FVector& Direction)
{
	if (!BoltBody || Forward.IsSet())
	{
		return false;
	}
	const FVector Offset = LaunchOffset.Get(FVector::ZeroVector);
	Forward = FMath::Max(Offset | Direction, 0.);
	LaunchOffset = Offset - Direction * Forward.GetValue();
	return true;
}

void AMmoFxActor::MoveLine(const FVector& Position, const FVector& Direction, double Travel)
{
	// 판정은 서버의 직선이 한다. 손과의 차이와 닿을 곳의 높이는 나는 내내 고르게 나눠, 놓은 곳에서 닿을 곳까지 곧게 보인다.
	if (LaunchOffset.IsSet())
	{
		const FVector2D End = Goal.Get(FVector2D(800., 0.));
		const auto Path = MmoArrowFlight::Line(LaunchOffset.GetValue(), Direction, Travel, End.X - Reach(), End.Y);
		MoveFlight(Position + Path.Offset, Path.Tangent, Travel, true);
		return;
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
	ArrowTrail->SetCustomPrimitiveDataVector4(0, FVector4(TrailColor.R, TrailColor.G, TrailColor.B, bLine ? 1.7 : 1.));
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

void AMmoFxActor::Extend(float Seconds)
{
	for (FLive& Item : Live)
	{
		if (Item.Layer.bHold)
		{
			Item.Duration = Age + Seconds - Item.Layer.Delay;
		}
	}
}

void AMmoFxActor::Finish()
{
	if (FinishedAt < 0.0f)
	{
		FinishedAt = Age;
	}
}

void AMmoFxActor::Land()
{
	if (WakeLength > 0.f)
	{
		return;
	}
	UStaticMeshComponent* Wake = ArrowAura ? ArrowAura.Get() : BoltBody.Get();
	// 식는 모양은 혜성 꼬리의 재질만 안다.
	if (!Wake || !Wake->GetMaterial(0) || Wake->GetMaterial(0)->GetName() != TEXT("M_VfxComet"))
	{
		Destroy();
		return;
	}
	const TArray<float>& Data = Wake->GetCustomPrimitiveData().Data;
	WakeLength = FMath::Max(FMath::CeilToFloat(Data.IsValidIndex(4) ? Data[4] : 1.f), 1.f);
	for (USceneComponent* Part : GetRootComponent()->GetAttachChildren())
	{
		Part->SetVisibility(Part == Wake);
	}
	Age = 0.f;
	SetLifeSpan(WakeSeconds);
	SetActorTickEnabled(true);
}

void AMmoFxActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bAwaitsBlade)
	{
		if (Sword.IsValid() && Sword->AboutToLand())
		{
			return;
		}
		Follow(Sword.Get());
	}
	Age += DeltaSeconds;
	if (WakeLength > 0.f)
	{
		// 음수의 정수부는 날아온 거리, 소수부는 식은 정도다(MmoPlayerVfx.inl의 Comet).
		(ArrowAura ? ArrowAura : BoltBody)->SetCustomPrimitiveDataFloat(4, -(WakeLength + FMath::Min(Age / WakeSeconds, .999f)));
		return;
	}
	const float Ending = FinishedAt < 0.0f ? 1.0f : 1.0f - (Age - FinishedAt) / FinishSeconds;
	bool bAny = false;
	if (LightComponent)
	{
		// 0.05초에 켜져 번쩍인 뒤, 낮은 빛이 남은 시간의 제곱으로 천천히 꺼진다.
		const float Local = Age - Light.Delay;
		const float Left = Local < 0.0f ? 0.0f : 1.0f - Local / Light.Duration;
		const float Glow = Left <= 0.0f ? 0.0f : FMath::Min(Local / 0.05f, 1.0f) * FMath::Square(Left) * (.42f + .58f * FMath::Exp(-8.f * Local)) * FMath::Max(Ending, 0.0f);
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
		const float Ease = 1.0f - FMath::Square(1.0f - T);
		const float Opacity = FMath::Clamp(FMath::Min(Layer.FadeIn > 0.0f ? Local / Layer.FadeIn : 1.0f,
			Layer.FadeOut > 0.0f ? (Item.Duration - Local) / Layer.FadeOut : 1.0f), 0.0f, 1.0f) * FMath::Max(Ending, 0.0f);
		FVector Place = FMath::Lerp(Layer.From, Layer.To, T * T);
		const FQuat Turn(FRotator(Layer.Rotation.Pitch, Layer.Rotation.Yaw + Layer.Spin * Local, Layer.Rotation.Roll));
		const FVector Scale = FMath::Lerp(Layer.StartScale, Layer.EndScale, Ease) * (Layer.bGround ? GroundScale : 1.);
		if (Layer.bHeld)
		{
			FTransform Held;
			const bool bHeld = Sword.IsValid() && Sword->Held(Held);
			if (bHeld)
			{
				Item.Mesh->SetWorldLocationAndRotation(Held.TransformPosition(Place), Held.GetRotation() * Turn);
			}
			Item.Mesh->SetVisibility(bHeld);
		}
		else if (Layer.bSwing && !Layer.bGround && !Layer.bImpact)
		{
			// 칼이 멈추면 마지막 자세로 남는다.
			FTransform Blade;
			const bool bBlade = Sword.IsValid() && Sword->Blade(Blade);
			if (bBlade)
			{
				Item.Mesh->SetWorldLocationAndRotation(Blade.TransformPosition(Place), Blade.GetRotation() * Turn);
			}
			Item.Mesh->SetVisibility(bBlade || Item.Mesh->IsVisible());
		}
		else
		{
			FQuat Aim = FQuat::Identity;
			if (Layer.bSwing)
			{
				Aim = GetActorQuat().Inverse() * SwingTurn;
				if (Layer.bGround)
				{
					Aim = FRotator(0., Aim.GetForwardVector().Rotation().Yaw, 0.).Quaternion();
				}
				Place = Aim.RotateVector(Place);
			}
			Item.Mesh->SetVisibility(true);
			// 자리, 회전, 크기를 따로 넣으면 월드 변환을 세 번 계산한다.
			Item.Mesh->SetRelativeTransform(FTransform(Layer.bGround ? GroundTilt * Aim * Turn : Aim * Turn,
				Place + FVector(0.0, 0.0, Layer.bGround ? GroundLift : 0.0) + (Layer.bImpact ? ImpactShift : FVector::ZeroVector), Scale));
		}
		// 땅의 판은 위로 솟는 불과 연기보다 먼저 그린다. 뒤에 까는 섬광(bBehind)도 어두운 장막이 다른 빛을 덮지 않게 먼저 그린다.
		Item.Mesh->SetTranslucentSortPriority(Layer.bGround || Layer.bBehind ? -1 : 0);
		Item.Mesh->SetRelativeScale3D(Scale);
		// 큰 몸에서 가늘어진 빛은 그만큼 더 뜨겁게 해 흰 심과 번짐을 지킨다. 1을 크게 넘지 않는 색은 흙과 연기라 그대로 둔다.
		const FLinearColor Color = Layer.Color.GetMax() > 2.f && !Layer.bGround ? Layer.Color * static_cast<float>(1. / GroundScale) : Layer.Color;
		Item.Mesh->SetCustomPrimitiveDataVector4(0, FVector4(Color.R, Color.G, Color.B, Opacity));
		Item.Mesh->SetCustomPrimitiveDataFloat(4, T);
	}
	if (!bAny)
	{
		Destroy();
	}
}
