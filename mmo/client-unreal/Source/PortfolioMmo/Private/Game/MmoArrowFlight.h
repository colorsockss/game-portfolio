#pragma once

#include "CoreMinimal.h"

namespace MmoArrowFlight
{
	struct FPath
	{
		FVector Offset;
		FVector Tangent;
	};

	// 바람살의 두 번째 빛은 발사 9/60초 뒤에 나타나며 팔을 내리는 동안 사라진다.
	inline constexpr float EchoStart = .5f + 9.f / 60.f;
	inline constexpr float EchoDuration = .125f;
	inline double EchoTravel(float ActionTime, double Speed)
	{
		return Speed * FMath::Clamp(ActionTime - EchoStart, 0.f, EchoDuration);
	}

	// 활이나 지팡이의 끝(Launch)에서 닿을 곳까지 곧게 난다. Span은 그곳까지의 거리, Rise는 서버의 궤도(땅에서 1 m)보다 높은 만큼이다.
	// 처음 몇 m에서 높이를 맞추면 탄이 땅으로 내려갔다가 날아가는 것처럼 꺾인다.
	inline FPath Line(const FVector& Launch, const FVector& Direction, double Travel, double Span, double Rise)
	{
		// 바로 앞의 적에게도 화살이 거꾸로 날지 않게 한다.
		const double Distance = FMath::Max3(Span, 2. * Launch.Size(), 1.);
		const FVector Goal = FVector::UpVector * Rise;
		return { FMath::Lerp(Launch, Goal, FMath::Clamp(Travel / Distance, 0., 1.)), Direction + (Goal - Launch) / Distance };
	}

	// 내 동작은 누른 순간 시작하지만 서버의 탄은 틱과 왕복만큼, 맞았다는 소식은 틱 하나쯤 늦게 온다(초).
	inline constexpr double NewsDelay = .08;
	inline constexpr double HitDelay = .04;

	// 놓는 순간 띄운 탄이 남은 길을 남은 시간으로 나눠 고르게 난다. 제 속도로 나갔다가 서버를 기다리면 중간에 멈칫한다.
	inline double Close(double Flown, double Span, double SecondsLeft, double DeltaSeconds)
	{
		return Flown + FMath::Max(Span - Flown, 0.) * FMath::Clamp(DeltaSeconds / FMath::Max3(SecondsLeft, DeltaSeconds, .001), 0., 1.);
	}

	// 직선 화살이 앞을 막은 몸의 겉면까지 나아간 거리. 맞았다는 소식은 한두 틱 늦게 오므로 그때까지 겉면에 세워 둔다.
	inline double Stop(const FVector& Start, const FVector& Direction, const FVector& Body, double Radius, double Travel)
	{
		const FVector2D To(Body - Start), Way = FVector2D(Direction).GetSafeNormal();
		const double Along = To | Way, Half = Radius * Radius - (To.SizeSquared() - Along * Along);
		return Along <= 0. || Half < 0. ? Travel : FMath::Min(Travel, FMath::Max(Along - FMath::Sqrt(Half), 0.));
	}

	// 별빛 관통의 두 고리 중심은 로컬 X축의 0 cm와 100 cm다. 투사체가 활을 떠나 처음 두 고리를
	// 통과하는 위치를 본체와 같은 보간으로 구한다. 쏜 뒤에는 표적을 따라가지 않는다.
	inline FTransform Lens(const FVector& Start, const FVector& Launch, const FVector& Direction, double Span = 800., double Rise = 0.)
	{
		const FVector First = Direction * 31. + Line(Launch, Direction, 31., Span, Rise).Offset;
		const FVector Second = Direction * 96. + Line(Launch, Direction, 96., Span, Rise).Offset;
		const FVector Axis = Second - First;
		return FTransform(Axis.Rotation(), Start + First, FVector(Axis.Size() / 100., 1., 1.));
	}

	// 화살비 전용 동작은 11/30초의 자세에서 놓는다. 화살은 하늘로 사라지고, 한 박자 쉰 뒤에 비로 쏟아진다.
	// 시위에서 화살촉까지의 메시 공간 벡터다. 블렌더에서 잰 m 단위를 cm로 바꾸고 전방 축을 반전한다.
	inline const FVector RainDraw(-.031, 33.902, 63.557);
	inline constexpr double RiseSeconds = .2;
	inline FPath Rise(const FVector& Aim, double Elapsed)
	{
		const double T = FMath::Clamp(Elapsed, 0., RiseSeconds);
		// 발사 자세의 시위 방향으로 화면 위까지 약 13m 올라간다.
		const FVector Velocity = Aim.GetSafeNormal() * 7520.;
		return { Velocity * T - FVector::UpVector * (490. * T * T), Velocity - FVector::UpVector * (980. * T) };
	}

	// 바로 앞에 있는 적에게는 활이 목표를 지나치거나 화살이 거꾸로 날지 않게 한다.
	inline FVector Homing(const FVector& Launch, double Length)
	{
		return Launch.GetClampedToMaxSize(Length * .75);
	}
}
