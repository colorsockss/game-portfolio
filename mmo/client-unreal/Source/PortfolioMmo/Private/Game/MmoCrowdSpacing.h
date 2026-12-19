#pragma once

#include "CoreMinimal.h"

/** 가까운 적은 원호 위에서 나누고 플레이어와 겹친 네발 짐승은 뒤로 물린다. 모두 cm 단위다. */
namespace MmoCrowdSpacing
{
	constexpr int32 MaxBodies = 16;
	constexpr double MaxShift = 74.;
	constexpr double BroadArc = 170.;
	constexpr double MaxReach = 165.;
	constexpr double MaxRetreat = 124.;
	constexpr double Range = 850.;

	struct FBody
	{
		uint32 Id;
		FVector Point;
		FVector Previous;
		double Radius;
		double Reach = 0.;
		double Arc = MaxShift;
		FVector Goal = FVector::ZeroVector;
	};

	inline FVector OnArc(const FVector& Delta, const FVector& Shift)
	{
		const double Distance = Delta.Size2D();
		const FVector Current(Delta.X, Delta.Y, 0.);
		const FVector Offset = Shift.GetClampedToMaxSize(FMath::Min(MaxShift, Distance * .54));
		return ((Current + Offset).GetSafeNormal2D() * Distance - Current).GetClampedToMaxSize(MaxShift);
	}

	/** 몸이 넓은 근접 몬스터는 접선에 투영하는 대신 실제 호의 길이만큼 돈다. */
	inline FVector BroadShift(const FVector& Delta, double Distance, double Slide)
	{
		if (Distance <= UE_KINDA_SMALL_NUMBER)
		{
			return FVector::ZeroVector;
		}
		// 발밑에서는 이동 폭을 함께 줄이고 원래 위치에서 42도 이상 돌지 않는다.
		const double Angle = FMath::Clamp(Slide / Distance, -.73, .73);
		double Sin, Cos;
		FMath::SinCos(&Sin, &Cos, Angle);
		return FVector(Delta.X * (Cos - 1.) - Delta.Y * Sin, Delta.Y * (Cos - 1.) + Delta.X * Sin, 0.);
	}

	/** 머리와 앞발이 몸 중심보다 앞으로 나가는 거리와 플레이어 반경을 합친다. */
	inline double AnimalSpacing(double Front)
	{
		return FMath::Min(Front + 38., MaxReach);
	}

	inline void Separate(TArrayView<FBody> Bodies, const FVector& Focus, const FVector& CameraForward)
	{
		// 같은 좌표와 같은 시점이면 맵 순회 순서에 상관없이 같은 쪽을 택한다.
		Bodies.Sort([](const FBody& A, const FBody& B) { return A.Id < B.Id; });
		// 원의 접선에서 왼쪽과 오른쪽으로 비켜야 할 최소 간격을 한 번만 구한다.
		struct FGap
		{
			int32 Left;
			int32 Right;
			double Needed;
		};
		TArray<FGap, TInlineAllocator<MaxBodies * (MaxBodies - 1) / 2>> Gaps;
		check(Bodies.Num() <= MaxBodies);
		for (int32 I = 0; I < Bodies.Num(); ++I)
		{
			const FBody& A = Bodies[I];
			for (int32 J = I + 1; J < Bodies.Num(); ++J)
			{
				const FBody& B = Bodies[J];
				const FVector Between = B.Point - A.Point;
				const double Space = A.Radius + B.Radius;
				if (Between.SizeSquared2D() >= Space * Space)
				{
					continue;
				}
				const FVector Ray = ((A.Point + B.Point) * .5 - Focus).GetSafeNormal2D();
				const FVector Side(-Ray.Y, Ray.X, 0.);
				const double Depth = FVector::DotProduct(Between, Ray);
				const double Across = FVector::DotProduct(Between, Side);
				const double Last = FVector::DotProduct(B.Previous - A.Previous, Side);
				double Sign = Across < 0. ? -1. : 1.;
				// 같은 경로에 거의 포개지면 앞에서 작은 적을 가리지 않게 한다.
				// 방향 차가 작을 때는 직전 방향을 유지해 카메라의 미세한 변화로 자리가 뒤집히지 않는다.
				const double Back = FVector::DotProduct(Side, CameraForward);
				if (FMath::Abs(Across) < 25. && FMath::Abs(Back) > .65 && FMath::Abs(B.Radius - A.Radius) > 7.)
				{
					Sign = FMath::Sign(Back * (B.Radius - A.Radius));
				}
				else if (FMath::Abs(Across) < 41. && FMath::Abs(Last) > 4.)
				{
					Sign = FMath::Sign(Last);
				}
				const double Width = FMath::Sqrt(FMath::Max(0., Space * Space - Depth * Depth));
				Gaps.Add(FGap{ Sign > 0. ? I : J, Sign > 0. ? J : I, Width - Sign * Across });
			}
		}

		// 양쪽에서 가장 좁은 틈을 동시에 넓힌다. 순서대로 한 쌍씩 밀면 마지막 쌍이 앞의 간격을 다시 좁힌다.
		double Slide[MaxBodies]{};
		for (int32 Pass = 0; Pass < 5 && !Gaps.IsEmpty(); ++Pass)
		{
			double Left[MaxBodies]{};
			double Right[MaxBodies]{};
			for (const FGap& Gap : Gaps)
			{
				const double Missing = Gap.Needed + Slide[Gap.Left] - Slide[Gap.Right];
				Left[Gap.Left] = FMath::Max(Left[Gap.Left], Missing);
				Right[Gap.Right] = FMath::Max(Right[Gap.Right], Missing);
			}
			bool Changed = false;
			for (int32 I = 0; I < Bodies.Num(); ++I)
			{
				const double Next = FMath::Clamp(Slide[I] + .5 * (Right[I] - Left[I]), -Bodies[I].Arc, Bodies[I].Arc);
				Changed |= FMath::Abs(Next - Slide[I]) > .1;
				Slide[I] = Next;
			}
			if (!Changed)
			{
				break;
			}
		}
		for (int32 I = 0; I < Bodies.Num(); ++I)
		{
			FBody& Body = Bodies[I];
			const FVector Delta = Body.Point - Focus;
			const double Distance = Delta.Size2D();
			const double Weight = 1. - FMath::SmoothStep(575., Range, Distance);
			const double Shift = Slide[I] * Weight;
			if (Body.Arc > MaxShift)
			{
				Body.Goal = BroadShift(Delta, Distance, Shift);
			}
			else
			{
				const FVector Side = FVector(-Delta.Y, Delta.X, 0.).GetSafeNormal2D();
				Body.Goal = Shift != 0. ? OnArc(Delta, Side * Shift) : FVector::ZeroVector;
			}
			if (Body.Reach > Distance)
			{
				// 중심을 가로질러 뛰어갈 때 보정 방향이 반전되지 않도록 중심에서 0까지 줄인다.
				const double Push = (Body.Reach - Distance) * FMath::SmoothStep(5., 30., Distance);
				const FVector Away = (Delta + Body.Goal).GetSafeNormal2D();
				// 앞뒤 공간이 부족할 때만 일반 밀집 보정보다 더 물러선다. 옆으로 비키는 폭은 늘리지 않는다.
				const double Retreat = FMath::Min(Push, MaxRetreat);
				Body.Goal = (Body.Goal + Away * Retreat).GetClampedToMaxSize(MaxRetreat);
			}
		}
	}

	/** 유도탄의 출발과 도착 위치만 맞추고 원래 비행 시간과 진행률은 유지한다. */
	inline FVector ShotShift(const FVector& Source, const FVector& Target, double Travel, double Remaining)
	{
		const double Total = Travel + Remaining;
		return Total > 0. ? FMath::Lerp(Source, Target, FMath::Clamp(Travel / Total, 0., 1.)) : Target;
	}

	inline FVector Ease(const FVector& Last, const FVector& Goal, float Seconds, TFunctionRef<bool(const FVector&)> Clear)
	{
		// 적이 벽 너머로 보이지 않도록 최종 위치와 이동 중 위치 모두 통행 가능한지 확인한다.
		FVector Target = Goal;
		if (!Goal.IsZero() && !Clear(Target))
		{
			Target = Clear(Goal * .5) ? Goal * .5 : FVector::ZeroVector;
		}
		// 첫 프레임의 로딩 지연을 한 번에 따라잡느라 반대편으로 튀지 않게 한다.
		const bool Wide = FMath::Max(Last.SizeSquared2D(), Target.SizeSquared2D()) > FMath::Square(MaxShift);
		const float Step = Wide ? FMath::Min(Seconds, 1.f / 15.f) : Seconds;
		const FVector Next = FMath::VInterpConstantTo(Last, Target, Step, 310.f);
		return Next.IsZero() || Next == Target || Clear(Next) ? Next : FVector::ZeroVector;
	}
}

