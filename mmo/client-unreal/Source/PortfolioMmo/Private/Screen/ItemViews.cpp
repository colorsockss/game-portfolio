#include "Screen/ItemViews.h"

#include <algorithm>

#include <map>

namespace MmoScreen
{
	namespace
	{
		bool IsPotion(const portfolio::mmo::data::ItemsRow& Item)
		{
			return Item.use() == portfolio::mmo::data::ITEM_USE_HEAL_HP || Item.use() == portfolio::mmo::data::ITEM_USE_HEAL_MP;
		}
	}

	FItemSlotView SlotView(const MmoData::FGameData& Data, uint32_t ItemId, uint32_t Count, uint32_t Enchant)
	{
		const portfolio::mmo::data::ItemsRow* Item = ItemId != 0 ? Data.Item(ItemId) : nullptr;
		if (!Item)
		{
			return {};
		}
		return { Item, Item->stackable() ? Count : 0, Enchant, Item->use() == portfolio::mmo::data::ITEM_USE_LEARN_SKILL ? Item->use_value() : 0 };
	}

	FItemDetailView DescribeItem(const MmoData::FGameData& Data, const MmoWorld::FInventory& Inventory, const MmoWorld::FEntity* Me, const portfolio::mmo::data::ItemsRow& Item, uint32_t Enchant, bool bWorn)
	{
		FItemDetailView View;
		View.Item = &Item;
		View.Enchant = Enchant;
		const portfolio::mmo::data::SkillsRow* Taught = Item.use() == portfolio::mmo::data::ITEM_USE_LEARN_SKILL ? Data.Skill(Item.use_value()) : nullptr;
		if (Taught)
		{
			View.Level = Taught->level();
			View.Class = Taught->class_();
		}
		else
		{
			View.Level = Item.has_level() ? std::optional<uint32_t>(Item.level()) : std::nullopt;
			View.Class = Item.has_class_() ? std::optional<uint32_t>(Item.class_()) : std::nullopt;
		}
		View.bUsable = !bWorn && (IsPotion(Item) || Item.use() == portfolio::mmo::data::ITEM_USE_RECALL || Item.use() == portfolio::mmo::data::ITEM_USE_LEARN_SKILL
			|| Item.use() == portfolio::mmo::data::ITEM_USE_GET_PET);
		View.bQuickslot = !bWorn && IsPotion(Item);
		View.bDroppable = !bWorn;
		View.bEnchant = Item.use() == portfolio::mmo::data::ITEM_USE_ENCHANT;
		View.bGear = Item.kind() == portfolio::mmo::data::ITEM_KIND_EQUIPMENT;
		View.bWorn = bWorn;
		if (View.bGear)
		{
			View.bCompared = !bWorn && (!Me || !Item.has_class_() || static_cast<uint32_t>(Item.class_()) == static_cast<uint32_t>(Me->Info.character_class()));
			View.Stats = StatLines(MmoWorld::FInventory::GearStats(Data, Item, Enchant), View.bCompared ? Inventory.Compare(Data, Item, Enchant) : MmoWorld::FStatDelta{});
			if (!bWorn && Me)
			{
				View.EquipFail = MmoWorld::FInventory::CanEquip(Item, static_cast<uint32_t>(Me->Info.character_class()), Me->Info.level());
			}
		}
		return View;
	}

	FItemSource ItemSource(const MmoData::FGameData& Data, uint32_t ItemId)
	{
		FItemSource Result;
		for (const portfolio::mmo::data::GatherNodesRow& Node : Data.GatherNodes.rows())
		{
			if (Node.item_id() == ItemId && (!Result.Node || Node.level() < Result.Node->level()))
			{
				Result.Node = &Node;
			}
		}
		Result.bShop = !Result.Node && Data.ShopItem(ItemId);
		if (Result.Node || Result.bShop)
		{
			return Result;
		}
		for (const portfolio::mmo::data::MonstersRow& Monster : Data.Monsters.rows())
		{
			const auto Group = std::find_if(Data.DropGroups.rows().begin(), Data.DropGroups.rows().end(), [&Monster](const auto& Row) { return Row.id() == Monster.drop_group(); });
			if (Group != Data.DropGroups.rows().end() && std::find(Group->items().begin(), Group->items().end(), ItemId) != Group->items().end()
				&& (!Result.Monster || Monster.level() < Result.Monster->level()))
			{
				Result.Monster = &Monster;
			}
		}
		return Result;
	}

	FItemSource SkillBookSource(const MmoData::FGameData& Data, uint32_t SkillId)
	{
		const auto Book = std::find_if(Data.Items.rows().begin(), Data.Items.rows().end(),
			[SkillId](const auto& Row) { return Row.use() == portfolio::mmo::data::ITEM_USE_LEARN_SKILL && Row.use_value() == SkillId; });
		return Book != Data.Items.rows().end() ? ItemSource(Data, Book->id()) : FItemSource();
	}

	std::vector<FItemStatLine> StatLines(const MmoWorld::FStatDelta& Values, const MmoWorld::FStatDelta& Changes)
	{
		std::vector<FItemStatLine> Lines;
		for (const FItemStatLine& Line : {
			FItemStatLine{ "detail.stat.attack", Values.Attack, Changes.Attack },
			FItemStatLine{ "detail.stat.defense", Values.Defense, Changes.Defense },
			FItemStatLine{ "detail.stat.maxHp", Values.MaxHp, Changes.MaxHp },
			FItemStatLine{ "detail.stat.maxMp", Values.MaxMp, Changes.MaxMp } })
		{
			if (Line.Value != 0 || Line.Change != 0)
			{
				Lines.push_back(Line);
			}
		}
		return Lines;
	}

	std::optional<FItemDetailView> ItemDetail(const MmoData::FGameData& Data, const MmoWorld::FInventory& Inventory, const MmoWorld::FEntity* Me, uint32_t Slot, bool bEquipment)
	{
		const std::map<uint32_t, portfolio::mmo::ItemSlot>& Place = bEquipment ? Inventory.Worn() : Inventory.Slots();
		const auto Found = Place.find(Slot);
		const portfolio::mmo::data::ItemsRow* Item = Found != Place.end() ? Data.Item(Found->second.item_id()) : nullptr;
		if (!Item)
		{
			return std::nullopt;
		}
		return DescribeItem(Data, Inventory, Me, *Item, Found->second.enchant(), bEquipment);
	}
}
