#pragma once

#include "CoreMinimal.h"

/** 한 개체의 공격과 스킬 동작이 겹칠 때 무엇을 트는지 정한다. 서버는 스킬 직후에도 평타를 시작하므로, 맞기 전에 덮으면 칼이 오지 않은 자리에서 이펙트만 터진다. */
namespace MmoStrikes
{
	/** 맞은 뒤에도 칼이 지나가도록 덮지 않는 시간(초). */
	inline constexpr double FollowThrough = .09;
	/** 강화 스킬은 맞는 때가 없어 자세를 다 잡고 빛이 터지는 때(초)까지 지킨다. */
	inline constexpr double Gesture = .4;
	/** 도중부터 이어 틀 때 맞기까지 남아야 하는 시간(초). 이보다 짧으면 팔이 튄다. */
	inline constexpr double Windup = .1;

	enum class EJoin { Now, Wait, Skip };

	/** Strike는 지금 동작이 맞는 때, Busy는 덮어도 되는 때, Next는 새 동작이 맞는 때다. 기다린 동작은 제때 맞도록 지난 만큼 건너뛰어 튼다. */
	inline EJoin Order(double Now, double Strike, double Busy, double Next, bool bSkill)
	{
		if (Now >= Busy || (bSkill && Next < Strike))
		{
			return EJoin::Now;
		}
		if (Next - Busy >= Windup)
		{
			return EJoin::Wait;
		}
		return bSkill ? EJoin::Now : EJoin::Skip;
	}
}
