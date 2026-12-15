#include "World/ClientState.h"

namespace MmoWorld
{
	std::optional<portfolio::mmo::Packet> FClientState::Apply(const portfolio::mmo::Packet& Packet, double NowSeconds, const FFieldMap* Field, const MmoData::FGameData& Data,
		const MmoData::FStrings& Strings)
	{
		World.Apply(Packet, NowSeconds, Field);
		Inventory.Apply(Packet);
		Storage.Apply(Packet);
		Skills.Apply(Packet);
		Chat.Apply(Packet, World);
		Party.Apply(Packet);
		Quests.Apply(Packet);
		Bosses.Apply(Packet, World.Clock().Now(NowSeconds), Chat, Data, Strings);
		return Combat.Apply(Packet, World, Data, NowSeconds);
	}

	void FClientState::Reset(bool bChat)
	{
		World.Reset();
		Combat.Reset();
		Inventory.Reset();
		Storage.Reset();
		Skills.Reset();
		if (bChat)
		{
			Chat.Reset();
		}
		Party.Reset();
		Quests.Reset();
		Bosses.Reset();
	}
}
