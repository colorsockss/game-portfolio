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
}

void UMmoSwordWake::BeginSwing(UAnimSequenceBase* Sequence, uint32 SkillId)
{
	StopSwing();
	Motion = Sequence;
	// 기본 공격은 준비가 끝난 뒤 오른손 내려베기 한 번만 잰다.
	if (SkillId == 0)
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
		// 101 베기, 102 강타, 105 절단: 0.28초에 맞는 한 번의 휘두름이다.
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

bool UMmoSwordWake::Held(FTransform& Out) const
{
	const USceneComponent* Body = GetAttachParent();
	if (!Body || !IsComponentTickEnabled())
	{
		return false;
	}
	// 칼은 손 소켓에 붙어 있어, 소켓의 Z가 언제나 날이 서는 쪽이다.
	const FTransform Hand = Body->GetSocketTransform(TEXT("Weapon_R"));
	const FVector Edge = Hand.GetUnitAxis(EAxis::Z);
	Out = FTransform(FRotationMatrix::MakeFromYX(Body->GetSocketLocation(UMmoEntityVisuals::SwordPoint) - Hand.GetLocation(), Edge).ToQuat(), Hand.GetLocation());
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
	// 검이 돌아올 때의 방향을 벤 방향으로 돌려주지 않게 마지막 표본에서 멈춘다.
	if (TraceEnd < End && History.Num() >= 2 && History.Last().Time >= TraceEnd)
	{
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
		}
	}
	History.Add({Root, Tip, BodyLocation, Time});
	while (History.Num() > 2 && History[1].Time < Time - .186f)
	{
		History.RemoveAt(0, 1, EAllowShrinking::No);
	}
}
