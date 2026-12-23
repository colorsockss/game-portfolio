// Screen/ItemViews(아이템 칸과 상세 창에 보일 것)를 UE 없이 컴파일해 확인한다. run.mjs가 빌드하고 실행한다.
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "Data/GameData.h"
#include "Screen/ItemViews.h"
#include "World/Inventory.h"
#include "World/WorldState.h"

namespace
{
	int Failures = 0;

	void Expect(bool bCondition, const char* What)
	{
		if (!bCondition)
		{
			std::printf("FAIL: %s\n", What);
			++Failures;
		}
	}

	portfolio::mmo::data::ItemsRow* AddItem(MmoData::FGameData& Data, uint32_t Id)
	{
		portfolio::mmo::data::ItemsRow* Row = Data.Items.add_rows();
		Row->set_id(Id);
		return Row;
	}

	void Put(MmoWorld::FInventory& Inventory, portfolio::mmo::ItemPlace Place, uint32_t Index, uint32_t ItemId, uint32_t Count)
	{
		portfolio::mmo::Packet Packet;
		portfolio::mmo::ItemSlot* Slot = Packet.mutable_inventory_changed()->add_slots();
		Slot->set_place(Place);
		Slot->set_index(Index);
		Slot->set_item_id(ItemId);
		Slot->set_count(Count);
		Inventory.Apply(Packet);
	}

	/** 칸: 겹치는 아이템만 수를 쓰고, 빈 칸과 테이블에 없는 아이템은 빈 칸이다. */
	void SlotsShowACountOnlyForStackables()
	{
		MmoData::FGameData Data;
		AddItem(Data, 2001)->set_stackable(true);
		AddItem(Data, 1001);
		Expect(MmoScreen::SlotView(Data, 2001, 3).Item && MmoScreen::SlotView(Data, 2001, 3).Count == 3, "a stackable item shows its count");
		Expect(MmoScreen::SlotView(Data, 1001, 1).Item && MmoScreen::SlotView(Data, 1001, 1).Count == 0, "a single item shows no count");
		portfolio::mmo::data::ItemsRow* Book = AddItem(Data, 2101);
		Book->set_use(portfolio::mmo::data::ITEM_USE_LEARN_SKILL);
		Book->set_use_value(12);
		Expect(MmoScreen::SlotView(Data, 1001, 1, 9).Enchant == 9 && MmoScreen::SlotView(Data, 1001, 1).SkillId == 0, "an enchanted item shows its step");
		Expect(MmoScreen::SlotView(Data, 2101, 1).SkillId == 12, "a skill book shows the skill it teaches");
		Expect(!MmoScreen::SlotView(Data, 0, 0).Item && !MmoScreen::SlotView(Data, 9999, 1).Item, "an empty slot and an unknown item are empty");
	}

	/** 상세 창의 버튼: 물약은 쓰기·퀵슬롯·떨어뜨리기, 주문서는 강화, 스킬북은 가르치는 스킬의 레벨과 직업. 빈 칸은 없다. */
	void ButtonsFollowTheKindOfItem()
	{
		MmoData::FGameData Data;
		AddItem(Data, 2001)->set_use(portfolio::mmo::data::ITEM_USE_HEAL_HP);
		AddItem(Data, 2006)->set_use(portfolio::mmo::data::ITEM_USE_ENCHANT);
		AddItem(Data, 2301)->set_use(portfolio::mmo::data::ITEM_USE_GET_PET);
		portfolio::mmo::data::ItemsRow* Book = AddItem(Data, 2101);
		Book->set_use(portfolio::mmo::data::ITEM_USE_LEARN_SKILL);
		Book->set_use_value(12);
		Book->set_level(1);
		portfolio::mmo::data::SkillsRow* Skill = Data.Skills.add_rows();
		Skill->set_id(12);
		Skill->set_level(20);
		Skill->set_class_(2);
		MmoWorld::FInventory Inventory;
		Put(Inventory, portfolio::mmo::ITEM_PLACE_INVENTORY, 0, 2001, 5);
		Put(Inventory, portfolio::mmo::ITEM_PLACE_INVENTORY, 1, 2006, 1);
		Put(Inventory, portfolio::mmo::ITEM_PLACE_INVENTORY, 2, 2101, 1);
		Put(Inventory, portfolio::mmo::ITEM_PLACE_INVENTORY, 3, 2301, 1);

		const std::optional<MmoScreen::FItemDetailView> Potion = MmoScreen::ItemDetail(Data, Inventory, nullptr, 0, false);
		Expect(Potion && Potion->bUsable && Potion->bQuickslot && Potion->bDroppable && !Potion->bEnchant && !Potion->bGear, "a potion can be used, slotted and dropped");
		const std::optional<MmoScreen::FItemDetailView> Scroll = MmoScreen::ItemDetail(Data, Inventory, nullptr, 1, false);
		Expect(Scroll && Scroll->bEnchant && !Scroll->bUsable && !Scroll->bQuickslot, "an enchant scroll opens the enchant window only");
		const std::optional<MmoScreen::FItemDetailView> Taught = MmoScreen::ItemDetail(Data, Inventory, nullptr, 2, false);
		Expect(Taught && Taught->bUsable && Taught->Level == 20u && Taught->Class == 2u, "a skill book shows the level and class of its skill");
		const std::optional<MmoScreen::FItemDetailView> Pet = MmoScreen::ItemDetail(Data, Inventory, nullptr, 3, false);
		Expect(Pet && Pet->bUsable && !Pet->bQuickslot, "a pet item can be used but not slotted");
		Expect(!MmoScreen::ItemDetail(Data, Inventory, nullptr, 7, false), "an empty slot has no detail");
		Expect(!MmoScreen::ItemDetail(Data, Inventory, nullptr, 0, true), "an empty equipment slot has no detail");
	}

	/** 스킬북을 얻는 곳: 상점에 있으면 상점, 아니면 떨어뜨리는 몬스터 가운데 레벨이 가장 낮은 것. */
	void ASkillBookComesFromTheShopOrTheWeakestDropper()
	{
		MmoData::FGameData Data;
		for (const uint32_t Skill : { 11u, 12u })
		{
			portfolio::mmo::data::ItemsRow* Book = AddItem(Data, 2100 + Skill);
			Book->set_use(portfolio::mmo::data::ITEM_USE_LEARN_SKILL);
			Book->set_use_value(Skill);
		}
		Data.Shops.add_rows()->set_item_id(2111);
		portfolio::mmo::data::DropGroupsRow* Drops = Data.DropGroups.add_rows();
		Drops->set_id(3);
		Drops->add_items(2111);
		Drops->add_items(2112);
		for (const uint32_t Level : { 30u, 12u })
		{
			portfolio::mmo::data::MonstersRow* Monster = Data.Monsters.add_rows();
			Monster->set_id(Level);
			Monster->set_level(Level);
			Monster->set_drop_group(3);
		}
		Expect(MmoScreen::SkillBookSource(Data, 11).bShop, "the shop comes first");
		const MmoScreen::FItemSource Dropped = MmoScreen::SkillBookSource(Data, 12);
		Expect(!Dropped.bShop && Dropped.Monster && Dropped.Monster->level() == 12, "then the weakest monster that drops it");
		Expect(!MmoScreen::SkillBookSource(Data, 99).bShop && !MmoScreen::SkillBookSource(Data, 99).Monster, "a skill without a book has no source");
		for (const uint32_t Level : { 15u, 1u })
		{
			portfolio::mmo::data::GatherNodesRow* Node = Data.GatherNodes.add_rows();
			Node->set_item_id(2112);
			Node->set_level(Level);
		}
		const MmoScreen::FItemSource Gathered = MmoScreen::ItemSource(Data, 2112);
		Expect(Gathered.Node && Gathered.Node->level() == 1 && !Gathered.Monster, "gathering comes before monsters");
	}

	/** 장비: 입지 않은 것은 입은 것과의 차이와 입을 수 없는 까닭을, 입은 것은 값만 보이고 떨어뜨릴 수 없다. 0인 줄은 뺀다. */
	void GearComparesWithWhatIsWorn()
	{
		MmoData::FGameData Data;
		for (const auto& [Id, Level, Attack] : { std::tuple<uint32_t, uint32_t, uint32_t>{ 1011, 1, 6 }, { 1021, 10, 16 } })
		{
			portfolio::mmo::data::ItemsRow* Row = AddItem(Data, Id);
			Row->set_kind(portfolio::mmo::data::ITEM_KIND_EQUIPMENT);
			Row->set_slot(portfolio::mmo::data::EQUIP_SLOT_WEAPON);
			Row->set_level(Level);
			Row->set_class_(1);
			Row->set_attack(Attack);
		}
		MmoWorld::FInventory Inventory;
		Put(Inventory, portfolio::mmo::ITEM_PLACE_EQUIPMENT, 0, 1011, 1);
		Put(Inventory, portfolio::mmo::ITEM_PLACE_INVENTORY, 0, 1021, 1);
		MmoWorld::FEntity Me;
		Me.Info.set_character_class(portfolio::mmo::CHARACTER_CLASS_KNIGHT);
		Me.Info.set_level(9);

		const std::optional<MmoScreen::FItemDetailView> New = MmoScreen::ItemDetail(Data, Inventory, &Me, 0, false);
		Expect(New && New->bGear && !New->bWorn && New->bDroppable, "gear in the bag can be dropped");
		Expect(New && New->Stats.size() == 1 && std::strcmp(New->Stats[0].Key, "detail.stat.attack") == 0 && New->Stats[0].Value == 16 && New->Stats[0].Change == 10,
			"only the stats the piece has are listed, with the difference from the worn piece");
		Expect(New && New->EquipFail == portfolio::mmo::FAIL_REASON_LEVEL_TOO_LOW, "the reason it cannot be worn is given");
		Me.Info.set_level(10);
		Expect(MmoScreen::ItemDetail(Data, Inventory, &Me, 0, false)->EquipFail == portfolio::mmo::FAIL_REASON_NONE, "a matching piece can be worn");
		Expect(MmoScreen::ItemDetail(Data, Inventory, nullptr, 0, false)->EquipFail == portfolio::mmo::FAIL_REASON_NONE, "without my character nothing is checked");

		const std::optional<MmoScreen::FItemDetailView> Worn = MmoScreen::ItemDetail(Data, Inventory, &Me, 0, true);
		Expect(Worn && Worn->bWorn && !Worn->bDroppable && !Worn->bUsable, "worn gear cannot be dropped or used");
		Expect(Worn && Worn->Stats.size() == 1 && Worn->Stats[0].Value == 6 && Worn->Stats[0].Change == 0 && Worn->EquipFail == portfolio::mmo::FAIL_REASON_NONE,
			"worn gear shows its own stats without a comparison");
		Expect(New && New->bCompared && Worn && !Worn->bCompared, "only gear in the bag is compared");
		Me.Info.set_character_class(portfolio::mmo::CHARACTER_CLASS_MAGE);
		const std::optional<MmoScreen::FItemDetailView> Other = MmoScreen::ItemDetail(Data, Inventory, &Me, 0, false);
		Expect(Other && !Other->bCompared && Other->Stats.size() == 1 && Other->Stats[0].Value == 16 && Other->Stats[0].Change == 0, "gear of another class is not compared");
	}
}

int main()
{
	SlotsShowACountOnlyForStackables();
	ButtonsFollowTheKindOfItem();
	ASkillBookComesFromTheShopOrTheWeakestDropper();
	GearComparesWithWhatIsWorn();
	if (Failures > 0)
	{
		return EXIT_FAILURE;
	}
	std::printf("Item view tests passed\n");
	return EXIT_SUCCESS;
}
