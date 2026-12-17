#include "Screen/ItemViews.h"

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

	FItemSlotView SlotView(const MmoData::FGameData& Data, uint32_t ItemId, uint32_t Count)
	{
		const portfolio::mmo::data::ItemsRow* Item = ItemId != 0 ? Data.Item(ItemId) : nullptr;
		return { Item, Item && Item->stackable() ? Count : 0 };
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
		FItemDetailView View;
		View.Item = Item;
		const portfolio::mmo::data::SkillsRow* Taught = Item->use() == portfolio::mmo::data::ITEM_USE_LEARN_SKILL ? Data.Skill(Item->use_value()) : nullptr;
		if (Taught)
		{
			View.Level = Taught->level();
			View.Class = Taught->class_();
		}
		else
		{
			View.Level = Item->has_level() ? std::optional<uint32_t>(Item->level()) : std::nullopt;
			View.Class = Item->has_class_() ? std::optional<uint32_t>(Item->class_()) : std::nullopt;
		}
		View.bUsable = !bEquipment && (IsPotion(*Item) || Item->use() == portfolio::mmo::data::ITEM_USE_RECALL || Item->use() == portfolio::mmo::data::ITEM_USE_LEARN_SKILL
			|| Item->use() == portfolio::mmo::data::ITEM_USE_GET_PET);
		View.bQuickslot = !bEquipment && IsPotion(*Item);
		View.bDroppable = !bEquipment;
		View.bEnchant = Item->use() == portfolio::mmo::data::ITEM_USE_ENCHANT;
		View.bGear = Item->kind() == portfolio::mmo::data::ITEM_KIND_EQUIPMENT;
		View.bWorn = bEquipment;
		if (View.bGear)
		{
			const MmoWorld::FStatDelta Delta = bEquipment ? MmoWorld::FStatDelta{} : Inventory.Compare(Data, *Item);
			for (const FItemStatLine& Line : {
				FItemStatLine{ "detail.stat.attack", Item->attack(), Delta.Attack },
				FItemStatLine{ "detail.stat.defense", Item->defense(), Delta.Defense },
				FItemStatLine{ "detail.stat.maxHp", Item->max_hp(), Delta.MaxHp },
				FItemStatLine{ "detail.stat.maxMp", Item->max_mp(), Delta.MaxMp } })
			{
				if (Line.Value != 0 || Line.Change != 0)
				{
					View.Stats.push_back(Line);
				}
			}
			if (!bEquipment && Me)
			{
				View.EquipFail = MmoWorld::FInventory::CanEquip(*Item, static_cast<uint32_t>(Me->Info.character_class()), Me->Info.level());
			}
		}
		return View;
	}
}
