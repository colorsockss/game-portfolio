#pragma once

#include <cstdint>
#include <vector>

#include "Data/GameData.h"
#include "World/Party.h"
#include "World/WorldState.h"

/**
 * HUD에 무엇을 보일지의 규칙. 엔진 없이 테스트하고 Unity로 그대로 옮긴다(글, 색, 그림은 뷰모델이 정함).
 */
namespace MmoScreen
{
	/** HUD의 위 가운데에 보일 개체: 내 대상과 시야 안의 보스. */
	struct FHudTargets
	{
		/** 보스 체력 바에 보일 보스(받은 개체 가운데 살아 있는 보스. 43). 없으면 0. */
		uint32_t Boss = 0;

		/** 대상 칸에 보일 개체. 대상이 없거나 받지 않은 개체이거나, 보스 바가 이미 보이는 그 보스면 0. */
		uint32_t Target = 0;

		/** 대상이 다른 플레이어다(귓속말 버튼. 41). */
		bool bWhisper = false;

		/** 그 플레이어를 파티에 초대할 수 있다(42): 내 파티원이 아니고, 내가 파티가 없거나 파티장이다. */
		bool bInvite = false;
	};

	FHudTargets HudTargets(const MmoWorld::FWorldState& World, const MmoData::FGameData& Data, const MmoWorld::FParty& Party, uint32_t TargetId);

	/** 파티원 칸에 차례로 보일 파티원: 나를 뺀 파티원을 들어온 차례로(42). */
	std::vector<const MmoWorld::FPartyMember*> OtherMembers(const MmoWorld::FParty& Party, uint32_t SelfId);

	/** 파티원 칸의 체력 비율. 체력은 1초마다의 PartyMemberVitals라 아직 받지 못했으면 가득이다. */
	float HpRatio(const MmoWorld::FPartyMember& Member);
}
