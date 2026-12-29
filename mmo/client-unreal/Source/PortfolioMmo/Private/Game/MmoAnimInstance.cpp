#include "Game/MmoAnimInstance.h"

#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequenceBase.h"

const FName UMmoAnimInstance::SlotName(TEXT("DefaultSlot"));
const FName UMmoAnimInstance::UpperSlotName(TEXT("UpperBody"));
const FName UMmoAnimInstance::UpperBodyBone(TEXT("Abdomen"));

void UMmoAnimInstance::PlayAction(UAnimSequenceBase* Sequence, bool bLoop, float EntrySeconds, float From, const MmoStrikes::FPace& Pace)
{
	if (Sequence && !DeathMontage)
	{
		FullBodyEntrySeconds = bLoop ? 0.f : EntrySeconds;
		bActionFullBody = FullBodyEntrySeconds > 0.f || Speed < StandingSpeed;
		bActionLoop = bLoop;
		bAreaAction = false;
		ActionSequence = Sequence;
		WindupSeconds = Pace.Ready;
		RecoveryRate = Pace.Recovery;
		ActionRate = From < Pace.Ready ? Pace.Rate : Pace.Recovery;
		ActionMontage = PlaySlotAnimationAsDynamicMontage(Sequence, bActionFullBody ? SlotName : UpperSlotName, 0.1f / ActionRate, 0.15f, ActionRate, bLoop ? MAX_int32 : 1, -1.f, From);
	}
}

float UMmoAnimInstance::ActionTime(const UAnimSequenceBase* Sequence) const
{
	return Sequence && ActionSequence == Sequence && ActionMontage && Montage_IsPlaying(ActionMontage)
		? Montage_GetPosition(ActionMontage) : -1.f;
}

void UMmoAnimInstance::PrepareAreaStrike(UAnimSequenceBase* Sequence, float Remaining)
{
	if (!Sequence || DeathMontage || Remaining < .1f ||
		(bAreaAction && ActionSequence == Sequence && ActionMontage && Montage_IsPlaying(ActionMontage)))
	{
		return;
	}
	const float Position = Sequence->GetPlayLength() * .5f - Remaining;
	if (Position < 0.f)
	{
		return;
	}
	PlayAction(Sequence);
	if (ActionMontage)
	{
		bAreaAction = true;
		Montage_SetPosition(ActionMontage, Position);
		UE_LOG(LogTemp, Verbose, TEXT("Area action %s starts %.3fs before impact"), *Sequence->GetName(), Remaining);
	}
}

bool UMmoAnimInstance::IsStrikingArea() const
{
	return bAreaAction && ActionMontage && Montage_IsPlaying(ActionMontage) &&
		Montage_GetPosition(ActionMontage) < ActionMontage->GetPlayLength() * .5f + .085f;
}

void UMmoAnimInstance::SetCharge(float Amount)
{
	if (Amount > 0.f || bCharging)
	{
		// M_CharacterPBR의 0번(출현·퇴장)은 유지한다. 마지막 프레임에는 반드시 0으로 돌린다.
		if (USkeletalMeshComponent* Body = GetSkelMeshComponent())
		{
			Body->SetCustomPrimitiveDataFloat(1, Amount);
		}
		bCharging = Amount > 0.f;
	}
}

void UMmoAnimInstance::NativeUninitializeAnimation()
{
	SetCharge(0.f);
	Super::NativeUninitializeAnimation();
}

void UMmoAnimInstance::StopAction()
{
	if (!DeathMontage)
	{
		StopSlotAnimation(0.15f, UpperSlotName);
		StopSlotAnimation(0.15f, SlotName);
	}
	ActionMontage = nullptr;
	ActionSequence = nullptr;
}

namespace
{
	/** 이미 쓰러진 채 들어온 몸이 시작하는 곳: 끝에서 이만큼 앞(초). */
	constexpr float HoldBeforeEnd = 0.05f;
}

void UMmoAnimInstance::PlayDeath(UAnimSequenceBase* Sequence, bool bAlreadyDown)
{
	if (!Sequence)
	{
		return;
	}
	DeathMontage = PlaySlotAnimationAsDynamicMontage(Sequence, SlotName, bAlreadyDown ? 0.0f : 0.1f, 0.0f);
	if (FAnimMontageInstance* Playing = DeathMontage ? GetActiveInstanceForMontage(DeathMontage) : nullptr)
	{
		// 끝나면 마지막 자세로 멈춘다. 멀리 있는 몸은 애니메이션을 몇 프레임에 한 번만 갱신하므로 끝나기 직전에 직접 멈추려 하면 놓치고 일어선다.
		Playing->bEnableAutoBlendOut = false;
	}
	if (DeathMontage && bAlreadyDown)
	{
		Montage_SetPosition(DeathMontage, DeathMontage->GetPlayLength() - HoldBeforeEnd);
	}
}

void UMmoAnimInstance::StandUp()
{
	if (DeathMontage)
	{
		Montage_Stop(0.2f, DeathMontage);
		DeathMontage = nullptr;
	}
}

void UMmoAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);
	if (const USkeletalMeshComponent* Body = GetSkelMeshComponent())
	{
		// 들여온 메시는 컴포넌트의 오른쪽(Y)이 얼굴 쪽이다.
		const FVector Location = Body->GetComponentLocation();
		StrideRate = Speed > StandingSpeed && ((Location - LastLocation) | Body->GetRightVector()) < 0. ? -1.f : 1.f;
		LastLocation = Location;
	}
	if (bAreaAction && !DeathMontage && ActionMontage && Montage_IsPlaying(ActionMontage))
	{
		// 양팔이 올라간 뒤 밝아졌다가 지면의 균열에 빛을 넘긴다. 평타로 전환되면 바로 끈다.
		const float T = Montage_GetPosition(ActionMontage) / ActionMontage->GetPlayLength();
		SetCharge(FMath::SmoothStep(.035f, .32f, T) * (1.f - FMath::SmoothStep(.475f, .595f, T)));
	}
	else if (bCharging)
	{
		SetCharge(0.f);
	}
	if (ActionRate != RecoveryRate && ActionMontage && Montage_IsPlaying(ActionMontage) && Montage_GetPosition(ActionMontage) >= WindupSeconds)
	{
		ActionRate = RecoveryRate;
		Montage_SetPlayRate(ActionMontage, ActionRate);
	}
	// 온몸으로 트는 동작 중에 움직이기 시작하면 다리가 미끄러지지 않게 같은 자리부터 상체 슬롯으로 넘긴다(한 그룹이라 온몸의 것은 섞여 꺼짐).
	// 정지할 때는 더 낮은 기준으로 되돌려 보간 오차로 두 슬롯을 반복 전환하지 않는다.
	const bool bWantsFullBody = Speed < (bActionFullBody ? StandingSpeed : StandingSpeed * .45f);
	if (bWantsFullBody != bActionFullBody && !DeathMontage && ActionMontage && ActionSequence && Montage_IsPlaying(ActionMontage))
	{
		const float Position = Montage_GetPosition(ActionMontage);
		// 발을 디디는 구간만 보존하고, 계속 이동하면 이후에는 하체를 이동 동작에 넘긴다.
		if (Position >= FullBodyEntrySeconds && (bActionLoop || ActionMontage->GetPlayLength() - Position > .16f))
		{
			bActionFullBody = bWantsFullBody;
			ActionMontage = PlaySlotAnimationAsDynamicMontage(ActionSequence, bActionFullBody ? SlotName : UpperSlotName,
				.1f, .15f, ActionRate, bActionLoop ? MAX_int32 : 1, -1.f, Position);
		}
	}
}
