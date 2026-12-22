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

	// 시작과 끝에서 활의 보정 속도가 0이 되게 한다. 궤적의 접선으로 화살촉과 깃 방향을 함께 정한다.
	inline FPath Line(const FVector& Launch, const FVector& Direction, double Travel)
	{
		const double Distance = FMath::Max(475., 2. * Launch.Size());
		const double T = FMath::Clamp(Travel / Distance, 0., 1.);
		return {Launch * (1. - T * T * (3. - 2. * T)), Direction - Launch * (6. * T * (1. - T) / Distance)};
	}

	// 별빛 관통의 두 고리 중심은 로컬 X축의 0 cm와 100 cm다. 투사체가 활을 떠나 처음 두 고리를
	// 통과하는 위치를 본체와 같은 보간으로 구한다. 쏜 뒤에는 표적을 따라가지 않는다.
	inline FTransform Lens(const FVector& Start, const FVector& Launch, const FVector& Direction)
	{
		const FVector First = Direction * 31. + Line(Launch, Direction, 31.).Offset;
		const FVector Second = Direction * 96. + Line(Launch, Direction, 96.).Offset;
		const FVector Axis = Second - First;
		return FTransform(Axis.Rotation(), Start + First, FVector(Axis.Size() / 100., 1., 1.));
	}

	// 화살비 전용 동작은 30fps로 12번째 자세에서 놓고 16번째 자세에서 첫 화살이 떨어진다.
	// 시위에서 화살촉까지의 메시 공간 벡터다. 블렌더에서 잰 m 단위를 cm로 바꾸고 전방 축을 반전한다.
	inline const FVector RainDraw(-.031, 33.902, 63.557);
	inline constexpr double RiseSeconds = 4. / 30.;
	inline FPath Rise(const FVector& Aim, double Elapsed)
	{
		const double T = FMath::Clamp(Elapsed, 0., RiseSeconds);
		// 발사 자세의 시위 방향으로 첫 낙하 전까지 약 5.1m 올라간다.
		const FVector Velocity = Aim.GetSafeNormal() * 4510.;
		return { Velocity * T - FVector::UpVector * (490. * T * T), Velocity - FVector::UpVector * (980. * T) };
	}

	// 바로 앞에 있는 적에게는 활이 목표를 지나치거나 화살이 거꾸로 날지 않게 한다.
	inline FVector Homing(const FVector& Launch, double Length)
	{
		return Launch.GetClampedToMaxSize(Length * .75);
	}
}
