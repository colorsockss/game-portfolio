#pragma once

#include "CoreMinimal.h"

/** 한 개체의 공격과 스킬 동작이 겹칠 때 무엇을 트는지 정한다. 서버는 평타가 맞기 전에도 스킬을 시작하므로, 맞기 전에 덮으면 칼이 오지 않은 자리에서 이펙트만 터진다. */
namespace MmoStrikes
{
	/** 맞은 뒤에도 칼이 지나가도록 덮지 않는 시간(초). */
	inline constexpr double FollowThrough = .09;
	/** 강화 스킬은 맞는 때가 없어 자세를 다 잡고 빛이 터지는 때(초)까지 지킨다. */
	inline constexpr double Gesture = .3;
	/** 도중부터 이어 틀 때 맞기까지 남아야 하는 시간(초). 이보다 짧으면 팔이 튄다. */
	inline constexpr double Windup = .1;

	/** 동작을 만들 때의 맞는 때(초). 시전이 있는 주문은 발동하는 때다. 0이면 맞는 때가 없는 동작(강화)이다. */
	inline float Authored(uint32 Class, uint32 Skill)
	{
		switch (Skill)
		{
		case 0: return Class == 1 ? .43f : Class == 2 ? .4f : Class == 3 ? .5f : 0.f;
		case 101: case 102: case 104: case 105: return .28f;
		case 201: case 204: return .56f;
		case 202: return 1.5f;
		case 203: return 1.f;
		case 205: case 206: return 2.f;
		case 301: case 302: case 305: case 306: return .5f;
		case 304: return 11.f / 30.f;
		default: return 0.f;
		}
	}

	/** 손을 떠난 화살과 불덩이가 닿기까지의 시간(초). 데이터의 맞는 때에서 이만큼 앞이 놓는 때다. 서버가 옮기는 발사체는 따로 난다. */
	inline float Flight(uint32 Skill)
	{
		return Skill == 304 ? .7f : Skill == 205 ? .2f : Skill == 305 ? .15f : 0.f;
	}

	/** 동작의 치는 때가 놓는 때보다 늦은 만큼(초). 화염구는 지팡이를 내려치기 시작하는 높은 곳에서 놓는다. 내려친 끝에서 놓으면 불덩이가 땅으로 내려갔다가 날아간다. */
	inline float Throw(uint32 Skill)
	{
		return Skill == 205 ? .08f : 0.f;
	}

	/** 손에 모은 불이 지팡이를 더 따라가지 않는 자세(동작의 초). 소식이 늦어도 불덩이는 이 높이에서 떠난다. */
	inline constexpr float Release = 1.87f;

	/** 화살비의 연출은 맞기 이만큼(초) 앞에 시작한다. 땅에 그늘이 지고 화살이 떨어져, 첫 줄이 박힐 때 피해가 난다. */
	inline float Lead(uint32 Skill)
	{
		return Skill == 304 ? .3f : 0.f;
	}

	/** 피해의 소식이 맞는 때보다 이만큼(초. 서버의 한 틱)까지 일러도 그 스킬의 것으로 본다. */
	inline constexpr double Early = .05;

	/** 대상이 쓰러졌을 때 맞기까지 Remaining초 남은 스킬이 빗나가는가. 남이 쓰러뜨렸거나, 시전자가 쓰러뜨렸어도 이 스킬이 맞을 때가 아직이면(앞서 휘두른 평타) 서버는 결과를 버린다. */
	inline bool Misses(double Remaining, bool bByCaster)
	{
		return !bByCaster || Remaining > Early;
	}

	/** 동작을 트는 빠르기. Ready까지는 Rate로, 그 뒤는 Recovery로 튼다. */
	struct FPace
	{
		float Ready = 0.f;
		float Rate = 1.f;
		float Recovery = 1.f;

		/** 시작한 지 Seconds초에 보일 동작의 자리(초). */
		float At(float Seconds) const
		{
			return Seconds * Rate < Ready ? Seconds * Rate : Ready + (Seconds - Ready / Rate) * Recovery;
		}
	};

	/** 끝의 이만큼(초)은 대기 자세로 풀리는 때라, 그때 다음 스킬이 이어진다. */
	inline constexpr float Settle = .15f;

	/** 데이터의 맞는 때(Hit초)와 다음 스킬이 나가는 때(End초. 평타는 0)에 동작을 맞춘다. 평타의 회수는 그대로라 무게가 남는다. */
	inline FPace Pace(float Ready, float Length, float Hit, float End)
	{
		FPace Out;
		if (Ready > 0.f && Hit > 0.f)
		{
			Out.Ready = Ready;
			Out.Rate = Ready / Hit;
		}
		if (End > Hit)
		{
			Out.Recovery = (Length - Settle - Out.Ready) / (End - Hit);
		}
		return Out;
	}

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
