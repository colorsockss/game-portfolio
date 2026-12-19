#pragma once

#include "CoreMinimal.h"
#include "Game/MmoEntityVisuals.h"

/** 회랑 카메라와 발밑 가림을 굽는 도구가 같은 배율, 회전, 채널을 쓴다. */
namespace MmoStage
{
	inline const FVector CameraOffset(-320., 82., 103.);
	inline constexpr float Width = 192.f;

	inline FRotator Facing(int32 Key)
	{
		return FRotator(0., Key == UMmoEntityVisuals::ArcherKey() ? 76. : Key == UMmoEntityVisuals::MageKey() ? 72. : 65., 0.);
	}

	inline FLinearColor Channel(int32 Key)
	{
		if (Key == UMmoEntityVisuals::KnightKey()) return FLinearColor::Red;
		if (Key == UMmoEntityVisuals::ArcherKey()) return FLinearColor::Green;
		if (Key == UMmoEntityVisuals::MageKey()) return FLinearColor::Blue;
		return FLinearColor::Black;
	}
}
