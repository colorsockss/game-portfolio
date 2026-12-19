#pragma once

#include "CoreMinimal.h"

/** 공격 자세를 월드 방향으로 추적한다. 이동으로 캡슐이 돌아도 같은 목표를 보도록 한다. */
namespace MmoCombatFacing
{
	// 한 번 움직인 사격의 자세는 멈추거나 원래 자리로 돌아와도 다시 잠그지 않는다.
	inline bool StayPlanted(TOptional<FVector2D>& Origin, uint32 AimedAt, uint32 Selected, FVector2D At, double Speed)
	{
		if (!AimedAt || AimedAt != Selected || Speed > 5. || !Origin.IsSet() ||
			FVector2D::DistSquared(At, Origin.GetValue()) > FMath::Square(3.))
		{
			Origin.Reset();
			return false;
		}
		return true;
	}

	inline float Turn(float Current, float Desired, float DeltaTime, bool bAiming)
	{
		// ±180도를 통과할 때도 짧은 호를 따르고, 조준을 풀 때는 이동 회전 속도까지만 허용한다.
		const float Elapsed = FMath::Clamp(DeltaTime, 0.f, .05f);
		const float Limit = (bAiming ? 960.f : 720.f) * Elapsed;
		const float Weight = 1.f - FMath::Exp(-(bAiming ? 25.f : 17.f) * Elapsed);
		const float Arc = FMath::FindDeltaAngleDegrees(Current, Desired);
		return FMath::UnwindDegrees(Current + FMath::Clamp(Arc * Weight, -Limit, Limit));
	}
}
