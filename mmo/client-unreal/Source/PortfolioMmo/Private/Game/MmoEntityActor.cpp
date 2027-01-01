#include "Game/MmoEntityActor.h"

#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Game/MmoCharacterLook.h"
#include "Game/MmoFxActor.h"
#include "Materials/MaterialInterface.h"

AMmoEntityActor::AMmoEntityActor()
{
	PrimaryActorTick.bCanEverTick = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	Body = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(GetRootComponent());
	MmoCharacterLook::SetUpBody(*Body, FVector::ZeroVector);
	Body->SetCanEverAffectNavigation(false);
	// 화면에 보이지 않는 캐릭터는 포즈를 계산하지 않는다(시야 안의 캐릭터가 수백일 수 있다).
	Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
	// 내 캐릭터와 선택 미리보기는 이 액터를 쓰지 않는다. 작은 원거리 개체만 갱신을 건너뛴다.
	Body->bEnableUpdateRateOptimizations = true;
	Pick = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Pick"));
	Pick->SetupAttachment(GetRootComponent());
	Pick->InitCapsuleSize(40.0f, 90.0f);
	Pick->SetRelativeLocation(FVector(0.0, 0.0, 90.0));
	Pick->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Pick->SetCollisionResponseToAllChannels(ECR_Ignore);
	Pick->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	Pick->SetCanEverAffectNavigation(false);
	Placeholder = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Placeholder"));
	Placeholder->SetupAttachment(GetRootComponent());
	// 루트가 지면이라 원기둥의 가운데는 0.9 m 위다.
	MmoCharacterLook::SetUpPlaceholder(*Placeholder, FVector(0.0, 0.0, 90.0));
}

void AMmoEntityActor::SetPickable(bool bPickable)
{
	Pick->SetCollisionEnabled(bPickable ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
}

void AMmoEntityActor::FitLootPick()
{
	// 낮은 전리품의 선택 영역이 뒤쪽 캐릭터나 이웃 주머니의 중심까지 덮지 않게 한다.
	Pick->SetCapsuleSize(32.f, 32.f, false);
	Pick->SetRelativeLocation(FVector(0., 0., 27.));
}

UStaticMeshComponent* AMmoEntityActor::Wrap(const TCHAR* Model, const TCHAR* Path, const FLinearColor& Color, float Phase)
{
	UStaticMesh* Shape = LoadObject<UStaticMesh>(nullptr, Model);
	UMaterialInterface* Surface = LoadObject<UMaterialInterface>(nullptr, Path);
	if (!Shape || !Surface)
	{
		return nullptr;
	}
	UStaticMeshComponent* Glow = NewObject<UStaticMeshComponent>(this);
	Glow->SetupAttachment(GetRootComponent());
	Glow->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Glow->SetCanEverAffectNavigation(false);
	Glow->SetCastShadow(false);
	Glow->SetCullDistance(5200.f);
	Glow->SetStaticMesh(Shape);
	Glow->SetMaterial(0, Surface);
	Glow->RegisterComponent();
	Glow->SetCustomPrimitiveDataVector3(0, FVector(Color.R, Color.G, Color.B));
	Glow->SetCustomPrimitiveDataFloat(4, Phase);
	Glow->SetCustomPrimitiveDataFloat(AMmoFxActor::GlareIndex, AMmoFxActor::Glare(*this));
	return Glow;
}

void AMmoEntityActor::Gleam(const FLinearColor& Color, int32 Rank)
{
	// 정수부는 등급의 순서, 소수부는 물체마다 어긋나는 시차다.
	Wrap(TEXT("/Game/Effects/SM_VfxDots.SM_VfxDots"), TEXT("/Game/Effects/M_VfxLoot.M_VfxLoot"), Color, FMath::Frac(EntityId * .618f) * .98f + Rank);
}

void AMmoEntityActor::Loom(bool bOn)
{
	if (bOn && !Aura)
	{
		// 초록이 이보다 적으면 번지는 빛이 불이 아니라 분홍 네온이 된다.
		const FLinearColor Blaze(1.f, .45f, .09f);
		Aura = Wrap(TEXT("/Game/Effects/SM_VfxStrands.SM_VfxStrands"), TEXT("/Game/Effects/M_VfxMenace.M_VfxMenace"), Blaze, 0.f);
		UStaticMeshComponent* Embers = Wrap(TEXT("/Game/Effects/SM_VfxDots.SM_VfxDots"), TEXT("/Game/Effects/M_VfxMenaceEmber.M_VfxMenaceEmber"), Blaze, 0.f);
		if (!Aura || !Embers)
		{
			return;
		}
		Embers->AttachToComponent(Aura, FAttachmentTransformRules::KeepRelativeTransform);
		UPointLightComponent* Light = NewObject<UPointLightComponent>(this);
		Light->SetMobility(EComponentMobility::Movable);
		Light->SetIntensityUnits(ELightUnits::Unitless);
		Light->bUseInverseSquaredFalloff = false;
		Light->LightFalloffExponent = 2.f;
		Light->SetIntensity(11.f);
		Light->SetLightColor(FLinearColor(1.f, .10f, .04f));
		Light->SetAttenuationRadius(860.f);
		Light->SetCastShadows(false);
		Light->SetRelativeLocation(FVector(0., 0., 110.));
		Light->SetupAttachment(Aura);
		Light->RegisterComponent();
	}
	if (Aura)
	{
		Aura->SetVisibility(bOn, true);
	}
}
