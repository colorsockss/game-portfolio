// 클라이언트의 모델 전부(World/ClientState)를 UE 없이 본다: 패킷을 반영하는 차례와 비우는 목록. run.mjs가 빌드하고 실행한다.
#include <cstdio>
#include <cstdlib>
#include <utility>

#include "World/ClientState.h"

namespace
{
	using portfolio::mmo::Packet;

	int Failures = 0;

	void Expect(bool bCondition, const char* What)
	{
		if (!bCondition)
		{
			std::printf("FAIL: %s\n", What);
			++Failures;
		}
	}

	/** 보스(템플릿 10)와 등장 알림의 글. */
	struct FScene
	{
		MmoData::FGameData Data;
		MmoData::FStrings Strings;
		MmoWorld::FClientState State;

		FScene()
		{
			portfolio::mmo::data::MonstersRow* Boss = Data.Monsters.add_rows();
			Boss->set_id(10);
			Boss->set_kind(portfolio::mmo::data::MONSTER_KIND_BOSS);
			Boss->set_name_key("monster.stoneGiant");
			portfolio::mmo::data::Strings Table;
			for (const auto& [Key, Text] : { std::pair<const char*, const char*>{ "monster.stoneGiant", "Stone Giant" }, { "notice.bossAppeared", "{0} appeared." } })
			{
				portfolio::mmo::data::StringsRow* Row = Table.add_rows();
				Row->set_id(Key);
				Row->set_ko(Text);
				Row->set_en(Text);
			}
			Strings.Load(Table);
		}

		void Apply(const Packet& Packet)
		{
			State.Apply(Packet, 0.0, nullptr, Data, Strings);
		}

		/** 보스가 나타나고, 가방에 아이템과 골드가 들고, 강화의 결과와 파티의 초대가 온다. */
		void Fill()
		{
			Packet Notice;
			Notice.mutable_field_notice()->set_kind(portfolio::mmo::FIELD_NOTICE_KIND_BOSS_APPEARED);
			Notice.mutable_field_notice()->set_template_id(10);
			Apply(Notice);
			Packet Bag;
			portfolio::mmo::ItemSlot* Slot = Bag.mutable_inventory_changed()->add_slots();
			Slot->set_index(0);
			Slot->set_item_id(1001);
			Slot->set_count(3);
			Bag.mutable_inventory_changed()->set_gold(50);
			Apply(Bag);
			Packet Enchant;
			Enchant.mutable_enchant_result();
			Apply(Enchant);
		}
	};

	/** 패킷 하나가 여러 모델에 닿는다: 보스의 등장은 보스 목록과 채팅의 시스템 줄 둘 다에 남는다. */
	void OnePacketReachesEveryModel()
	{
		FScene Scene;
		Scene.Fill();
		Expect(Scene.State.Bosses.Bosses().size() == 1, "a boss notice marks the boss as present");
		Expect(Scene.State.Chat.Lines().size() == 1, "the same notice adds a system line to the chat");
		Expect(Scene.State.Inventory.Slots().size() == 1 && Scene.State.Inventory.Gold() == 50, "the bag takes its items and gold");
	}

	/** 비우기는 한 목록이다: 캐릭터 선택으로 갈 때(채팅은 남김)도 보스와 강화의 결과까지 비운다. */
	void ResetClearsEveryModel()
	{
		FScene Scene;
		Scene.Fill();
		Scene.State.Reset(false);
		Expect(Scene.State.Bosses.Bosses().empty(), "reset clears the bosses");
		Expect(Scene.State.Inventory.Slots().empty() && Scene.State.Inventory.Gold() == 0, "reset clears the bag");
		Expect(Scene.State.Inventory.TakeEnchantResults().empty(), "reset drops enchant results nobody took");
		Expect(Scene.State.Chat.Lines().size() == 1, "reset keeps the chat unless asked");
		Scene.State.Reset(true);
		Expect(Scene.State.Chat.Lines().empty(), "reset clears the chat when asked");
	}
}

int main()
{
	OnePacketReachesEveryModel();
	ResetClearsEveryModel();
	if (Failures > 0)
	{
		return EXIT_FAILURE;
	}
	std::printf("Client state tests passed\n");
	return EXIT_SUCCESS;
}
