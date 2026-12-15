#include "Screen/HudViews.h"

#include "World/BossWatch.h"

namespace MmoScreen
{
	FHudTargets HudTargets(const MmoWorld::FWorldState& World, const MmoData::FGameData& Data, const MmoWorld::FParty& Party, uint32_t TargetId)
	{
		FHudTargets Result;
		Result.Boss = MmoWorld::FBossWatch::BossInView(World, Data);
		const auto Found = World.Entities().find(TargetId);
		if (Found == World.Entities().end() || TargetId == Result.Boss)
		{
			return Result;
		}
		Result.Target = TargetId;
		Result.bWhisper = Found->second.Info.kind() == portfolio::mmo::ENTITY_KIND_PLAYER && TargetId != World.SelfId();
		Result.bInvite = Result.bWhisper && !Party.Contains(TargetId) && (Party.Id() == 0 || Party.LeaderId() == World.SelfId());
		return Result;
	}

	std::vector<const MmoWorld::FPartyMember*> OtherMembers(const MmoWorld::FParty& Party, uint32_t SelfId)
	{
		std::vector<const MmoWorld::FPartyMember*> Result;
		for (const MmoWorld::FPartyMember& Member : Party.Members())
		{
			if (Member.Id != SelfId)
			{
				Result.push_back(&Member);
			}
		}
		return Result;
	}

	float HpRatio(const MmoWorld::FPartyMember& Member)
	{
		return Member.bVitals && Member.MaxHp > 0 ? static_cast<float>(Member.Hp) / static_cast<float>(Member.MaxHp) : 1.0f;
	}
}
