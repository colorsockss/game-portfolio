#include "Game/MmoSwordWake.h"

#include "Animation/AnimSequenceBase.h"
#include "Components/SkeletalMeshComponent.h"
#include "Game/MmoAnimInstance.h"
#include "Game/MmoEntityVisuals.h"

UMmoSwordWake::UMmoSwordWake()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
	SetMobility(EComponentMobility::Movable);
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetGenerateOverlapEvents(false);
	SetCanEverAffectNavigation(false);
	SetCastShadow(false);
	SetVisibility(false);
	SetAbsolute(true, true, true);
}

void UMmoSwordWake::BeginSwing(UAnimSequenceBase* Sequence, uint32 SkillId)
{
	StopSwing();
	Motion = Sequence;
	bSlashing = SkillId != 0;
	// 회전 베기는 칼을 수평으로 뻗은 채 한 바퀴 돌고 감속할 때까지 기록한다.
	End = (SkillId == 104 ? 22.f : bSlashing ? 14.f : 19.f) / 30.f;
	SetComponentTickEnabled(true);
}

void UMmoSwordWake::StopSwing()
{
	Motion.Reset();
	History.Reset();
	SetVisibility(false);
	SetComponentTickEnabled(false);
}

void UMmoSwordWake::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction)
{
	Super::TickComponent(DeltaTime, TickType, TickFunction);
	USkeletalMeshComponent* Body = Cast<USkeletalMeshComponent>(GetAttachParent());
	const UMmoAnimInstance* Anim = Body ? Cast<UMmoAnimInstance>(Body->GetAnimInstance()) : nullptr;
	const float Time = Anim ? Anim->ActionTime(Motion.Get()) : -1.f;
	// 원본 30fps. 검을 들어 올리는 준비 동작을 지나 내려치는 구간에서만 빛난다.
	const float Start = (bSlashing ? 5.f : 9.f) / 30.f;
	if (Time < 0.f || Time > End || !Body->IsVisible() || !Body->WasRecentlyRendered(.18f))
	{
		StopSwing();
		return;
	}
	if (Time < Start - .08f)
	{
		return;
	}
	static const FName Grip(TEXT("Weapon_R"));
	const FVector Tip = Body->GetSocketLocation(UMmoEntityVisuals::SwordPoint);
	const FVector Root = FMath::Lerp(Body->GetSocketLocation(Grip), Tip, .24);
	// 프레임이 크게 벌어지거나 순간 이동했을 때 두 지점을 잇지 않는다.
	if (!History.IsEmpty())
	{
		const FPair& Previous = History.Last();
		if (Time == Previous.Time)
		{
			return;
		}
		if (Time < Previous.Time || Time - Previous.Time > .11f || FVector::DistSquared(Tip, Previous.Tip) > FMath::Square(152.))
		{
			History.Reset();
			SetVisibility(false);
		}
	}
	History.Add({Root, Tip, Time});
	if (History.Num() < 2 || Time <= Start)
	{
		return;
	}
	// 시간 기준으로 보간해 고주사율에서도 잔상의 길이를 유지한다. 앞뒤 두 점씩 네 줄을 한 번에 보낸다.
	// 검 끝이 정점을 지날 때에는 짧게, 베고 지나간 직후에는 직전 네 프레임의 호를 남긴다.
	const float Step = FMath::Lerp(.026f, .047f, FMath::SmoothStep(Start, Start + .147f, Time));
	while (History.Num() > 2 && History[1].Time < Time - .047f * 3.f)
	{
		History.RemoveAt(0, 1, EAllowShrinking::No);
	}
	const FVector Center = Body->GetComponentLocation() + FVector(0., 0., 127.);
	SetWorldLocation(Center);
	const float Gain = FMath::SmoothStep(Start, Start + .05f, Time) * (1.f - FMath::SmoothStep(End - .096f, End, Time));
	const FLinearColor Light = bSlashing ? FLinearColor(5.3f, .83f, .14f) : FLinearColor(4.4f, 1.82f, .32f);
	TArray<float, TInlineAllocator<36>> Points;
	Points.Append({ Light.R, Light.G, Light.B, Gain });
	int32 Newer = History.Num() - 1;
	for (int32 Line = 0; Line < 4; ++Line)
	{
		const float At = FMath::Max(Start, Time - Line * Step);
		while (Newer > 1 && History[Newer - 1].Time > At)
		{
			--Newer;
		}
		const FPair& A = History[Newer - 1];
		const FPair& B = History[Newer];
		const float T = FMath::Clamp((At - A.Time) / (B.Time - A.Time), 0.f, 1.f);
		for (FVector Point : { FMath::Lerp(A.Root, B.Root, T), FMath::Lerp(A.Tip, B.Tip, T) })
		{
			const FVector3f P(Point - Center);
			Points.Append({P.X, P.Y, P.Z, 0.f});
		}
	}
	SetCustomPrimitiveDataFloatArray(0, MakeArrayView(Points));
	SetVisibility(true);
}
