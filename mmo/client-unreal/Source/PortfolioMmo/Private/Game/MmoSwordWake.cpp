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
	// 잔상의 색과 길이를 스킬의 참격 이펙트에 맞춘다.
	Color = SkillId == 105 ? FLinearColor(6.f, 0.f, .34f) : SkillId == 104 ? FLinearColor(5.8f, .9f, 0.f) : FLinearColor(5.8f, 1.35f, 0.f);
	Reach = bSlashing ? 1.42 : 1.26;
	// 기본 공격은 준비가 끝난 뒤 오른손 내려베기 한 번만 따라간다. 검을 거두기 전에 궤적을 고정한다.
	if (!bSlashing)
	{
		Start = 11.f / 30.f;
		TraceEnd = 15.f / 30.f;
		End = 17.5f / 30.f;
	}
	else if (SkillId == 104)
	{
		// 한 바퀴를 도는 내내 따라간다.
		Start = 6.5f / 30.f;
		TraceEnd = End = 24.f / 30.f;
	}
	else
	{
		// 101 베기, 102 강타, 105 절단: 0.28초에 맞는 한 번의 휘두름이다. 멈춰 버티는 동안 궤적만 흐려진다.
		// 절단은 왼쪽에서 오른쪽 뒤까지 넓게 훑어 먼저 시작하고 늦게 끝난다.
		Start = (SkillId == 105 ? 6.f : 6.5f) / 30.f;
		TraceEnd = (SkillId == 102 ? 10.f : SkillId == 105 ? 12.f : 11.5f) / 30.f;
		End = 16.5f / 30.f;
	}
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
	if (Time < 0.f || Time > End || !Body->IsVisible() || !Body->WasRecentlyRendered(.18f))
	{
		StopSwing();
		return;
	}
	if (Time < Start - .08f)
	{
		return;
	}
	// 검이 돌아올 때 호가 거꾸로 그려지지 않도록 마지막 궤적의 밝기만 줄인다.
	if (TraceEnd < End && History.Num() >= 2 && History.Last().Time >= TraceEnd)
	{
		SetCustomPrimitiveDataFloat(3, 1.f - FMath::SmoothStep(TraceEnd, End, Time));
		return;
	}
	static const FName Grip(TEXT("Weapon_R"));
	const FVector Tip = Body->GetSocketLocation(UMmoEntityVisuals::SwordPoint);
	const FVector Root = FMath::Lerp(Body->GetSocketLocation(Grip), Tip, .24);
	const FVector BodyLocation = Body->GetComponentLocation();
	// 프레임이 크게 벌어지거나 순간 이동했을 때 두 지점을 잇지 않는다.
	if (!History.IsEmpty())
	{
		const FPair& Previous = History.Last();
		if (Time == Previous.Time)
		{
			return;
		}
		// 한손 내려베기는 30fps에서 검끝만 한 프레임에 2m 이상 이동한다.
		// 본체 이동으로 순간이동을 판정하고 스킬의 기존 검끝 제한은 유지한다.
		const bool bJump = FVector::DistSquared(BodyLocation, Previous.BodyLocation) > FMath::Square(152.)
			|| (bSlashing && FVector::DistSquared(Tip, Previous.Tip) > FMath::Square(152.));
		if (Time < Previous.Time || Time - Previous.Time > .11f || bJump)
		{
			History.Reset();
			SetVisibility(false);
		}
	}
	History.Add({Root, Tip, BodyLocation, Time});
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
	const FVector Center = BodyLocation + FVector(0., 0., 127.);
	SetWorldLocation(Center);
	const float FadeStart = bSlashing ? End - .096f : TraceEnd;
	const float Gain = FMath::SmoothStep(Start, Start + .05f, Time) * (1.f - FMath::SmoothStep(FadeStart, End, Time));
	const FLinearColor& Light = Color;
	TArray<float, TInlineAllocator<36>> Points;
	Points.Append({ Light.R, Light.G, Light.B, Gain });
	int32 Newer = History.Num() - 1;
	const float TraceTime = bSlashing ? Time : FMath::Min(Time, TraceEnd);
	for (int32 Line = 0; Line < 4; ++Line)
	{
		// 휘두르기 시작할 때는 지나온 구간만 고르게 나눈다. 한 점에 겹치면 꼬리가 네모나게 잘린다.
		const float At = FMath::Max(Start, TraceTime - Line * FMath::Min(Step, (TraceTime - Start) / 3.f));
		while (Newer > 1 && History[Newer - 1].Time > At)
		{
			--Newer;
		}
		const FPair& A = History[Newer - 1];
		const FPair& B = History[Newer];
		const float T = FMath::Clamp((At - A.Time) / (B.Time - A.Time), 0.f, 1.f);
		const FVector Inner = FMath::Lerp(A.Root, B.Root, T);
		FVector Outer = FMath::Lerp(A.Tip, B.Tip, T);
		if (!bSlashing)
		{
			// 빠른 회전 중에도 잔상 바깥쪽이 검 안쪽으로 수축하지 않게 한다.
			const FVector Axis = (Outer - Inner).GetSafeNormal();
			const double Length = FMath::Lerp((A.Tip - A.Root).Size(), (B.Tip - B.Root).Size(), T);
			Outer = Inner + Axis * Length;
		}
		Outer = Inner + (Outer - Inner) * Reach;
		for (FVector Point : { Inner, Outer })
		{
			const FVector3f P(Point - Center);
			Points.Append({P.X, P.Y, P.Z, 0.f});
		}
	}
	SetCustomPrimitiveDataFloatArray(0, MakeArrayView(Points));
	SetVisibility(true);
}
