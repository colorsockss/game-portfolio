#pragma once

#include "CoreMinimal.h"

/** 상점과 의뢰인의 대기 방향. 순찰 중인 경비병은 전투·이동 방향을 유지한다. */
namespace MmoNpcFacing
{
	inline double Goal(const FVector& Desk, const FVector& Visitor, double ActorYaw)
	{
		// 양쪽 가판에서 광장 통로를 본다. 통로 가까이서 다가오는 손님에게 몸을 돌린다.
		const double Aisle = Desk.Y < 0. ? 107. : -107.;
		const FVector Delta = Visitor - Desk;
		const double Range = Delta.Size2D();
		const double Offset = FMath::FindDeltaAngleDegrees(Aisle, Delta.Rotation().Yaw);
		// 등이 진열대를 향하도록 한다. 뒤로 돌아가거나 몸이 포개지면 한 바퀴 돌지 않고 제자리로 돌아온다.
		const double Weight = FMath::SmoothStep(22., 78., Range) * (1. - FMath::SmoothStep(310., 510., Range))
			* (1. - FMath::SmoothStep(115., 173., FMath::Abs(Offset)));
		return FMath::FindDeltaAngleDegrees(ActorYaw, Aisle + FMath::Clamp(Offset, -98., 98.) * Weight);
	}

	inline float Turn(float Current, float Target, float DeltaTime)
	{
		// ±180도 경계를 지날 때도 가까운 쪽으로 돌고, 멈춘 손님의 미세한 이동은 무시한다.
		const float Delta = FMath::FindDeltaAngleDegrees(Current, Target);
		const float Limit = 125.f * FMath::Min(DeltaTime, .08f);
		return FMath::Abs(Delta) < 1.5f ? Current :
			FMath::UnwindDegrees(Current + FMath::Clamp(Delta * (1.f - FMath::Exp(-6.5f * DeltaTime)), -Limit, Limit));
	}
}
