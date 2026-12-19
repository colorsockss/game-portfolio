#include "Game/MmoEntityActor.h"

#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Game/MmoCharacterLook.h"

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

void AMmoEntityActor::FitLootPick()
{
	// 낮은 전리품의 선택 영역이 뒤쪽 캐릭터나 이웃 주머니의 중심까지 덮지 않게 한다.
	Pick->SetCapsuleSize(32.f, 32.f, false);
	Pick->SetRelativeLocation(FVector(0., 0., 27.));
}
