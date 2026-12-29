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
	bDrawn = Draws(SkillId);
	// 잔상의 색과 길이를 스킬의 참격 이펙트에 맞춘다.
	Color = SkillId == 105 ? FLinearColor(9.f, .8f, .7f) : SkillId == 104 ? FLinearColor(9.f, 2.4f, .9f) : FLinearColor(10.f, 3.5f, 1.6f);
	Reach = SkillId == 104 ? 1.3 : bSlashing ? 1.42 : 1.26;
	// 기본 공격은 준비가 끝난 뒤 오른손 내려베기 한 번만 따라간다. 검을 거두기 전에 궤적을 고정한다.
	if (!bSlashing)
	{
		Start = 11.f / 30.f;
		TraceEnd = 15.f / 30.f;
		End = 21.f / 30.f;
		Contact = 12.5f / 30.f;
	}
	else if (SkillId == 104)
	{
		// 한 바퀴를 도는 내내 따라간다.
		Start = 6.5f / 30.f;
		TraceEnd = End = Contact = 24.f / 30.f;
	}
	else
	{
		// 101 베기, 102 강타, 105 절단: 0.28초에 맞는 한 번의 휘두름이다. 멈춰 버티는 동안 궤적만 흐려진다.
		// 절단은 왼쪽에서 오른쪽 뒤까지 넓게 훑어 먼저 시작하고 늦게 끝난다.
		Start = (SkillId == 105 ? 6.f : 6.5f) / 30.f;
		TraceEnd = (SkillId == 102 ? 10.f : SkillId == 105 ? 12.f : 11.5f) / 30.f;
		End = 16.5f / 30.f;
		Contact = .28f;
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

bool UMmoSwordWake::Blade(FTransform& Out, bool bContact) const
{
	if (History.Num() < 2)
	{
		return false;
	}
	int32 Last = History.Num() - 1;
	// 아직 닿지 않았다. 칼을 치켜들던 방향을 벤 방향으로 돌려주지 않는다.
	if (bContact && Contact < End && History[Last].Time < Contact)
	{
		return false;
	}
	// 피해 소식은 서버의 틱만큼 늦게 온다. 그 사이 칼은 되돌아가므로 닿던 때의 방향을 찾는다.
	while (bContact && Last > 1 && History[Last - 1].Time >= Contact)
	{
		--Last;
	}
	const FPair& Now = History[Last];
	// 고주사율에서는 두 표본이 붙어 방향이 흔들린다. 20 cm를 지나온 곳부터 잰다.
	int32 Before = Last - 1;
	while (Before > 0 && FVector::DistSquared(History[Before].Tip, Now.Tip) < FMath::Square(20.))
	{
		--Before;
	}
	const FVector Path = Now.Tip - History[Before].Tip;
	if (Path.IsNearlyZero())
	{
		return false;
	}
	Out = FTransform(FRotationMatrix::MakeFromXY(Path, Now.Tip - Now.Root).ToQuat(), Now.Tip);
	return true;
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
		// 검끝은 30fps에서 한 프레임에 2m 넘게 움직이므로 순간이동은 본체의 이동으로 가린다.
		const bool bJump = FVector::DistSquared(BodyLocation, Previous.BodyLocation) > FMath::Square(152.);
		if (Time < Previous.Time || Time - Previous.Time > .2f || bJump)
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
	// 스킬의 호는 길게 남긴다. 스킬의 참격은 이 띠가 전부다.
	const float Longest = bSlashing ? .062f : .047f;
	const float Step = FMath::Lerp(.026f, Longest, FMath::SmoothStep(Start, Start + .147f, Time));
	while (History.Num() > 2 && History[1].Time < Time - Longest * 3.f)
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
	SetVisibility(bDrawn);
}
