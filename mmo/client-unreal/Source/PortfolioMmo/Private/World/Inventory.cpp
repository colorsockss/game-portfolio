#include "World/Inventory.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace MmoWorld
{
	void FInventory::Reset()
	{
		Filled.clear();
		Equipped.clear();
		Money = 0;
		++Changes;
		Waiting.clear();
		Done.clear();
		Gains.clear();
		Failures.clear();
		EnchantResults.clear();
	}

	void FInventory::Put(const portfolio::mmo::ItemSlot& Slot)
	{
		std::map<uint32_t, portfolio::mmo::ItemSlot>& Place = Slot.place() == portfolio::mmo::ITEM_PLACE_EQUIPMENT ? Equipped : Filled;
		if (Slot.item_id() == 0)
		{
			Place.erase(Slot.index());
		}
		else
		{
			Place[Slot.index()] = Slot;
		}
	}

	void FInventory::Apply(const portfolio::mmo::Packet& Packet)
	{
		if (bStorage)
		{
			if (Packet.body_case() == portfolio::mmo::Packet::kStorage)
			{
				Filled.clear();
			}
			if (Packet.body_case() == portfolio::mmo::Packet::kStorage || Packet.body_case() == portfolio::mmo::Packet::kStorageChanged)
			{
				for (const portfolio::mmo::ItemSlot& Slot : Packet.body_case() == portfolio::mmo::Packet::kStorage ? Packet.storage().slots() : Packet.storage_changed().slots())
				{
					Put(Slot);
				}
				++Changes;
			}
			return;
		}
		switch (Packet.body_case())
		{
		case portfolio::mmo::Packet::kInventory:
			Filled.clear();
			Equipped.clear();
			for (const portfolio::mmo::ItemSlot& Slot : Packet.inventory().slots())
			{
				Put(Slot);
			}
			Money = Packet.inventory().gold();
			// 전체를 다시 받으면(들어옴, 넘겨받기 46, 다시 연결 64) 기다리던 요청은 답이 오지 않으므로 모두 푼다. 번호는 0부터 다시 시작한다.
			Waiting.clear();
			NextRequest = 0;
			++Changes;
			break;
		case portfolio::mmo::Packet::kInventoryChanged:
			for (const portfolio::mmo::ItemSlot& Slot : Packet.inventory_changed().slots())
			{
				Put(Slot);
			}
			Money = Packet.inventory_changed().gold();
			++Changes;
			for (const portfolio::mmo::Gain& Gain : Packet.inventory_changed().gains())
			{
				Gains.push_back({ Gain.reason(), Gain.has_item() ? Gain.item().item_id() : 0, Gain.has_item() ? Gain.item().count() : 0, Gain.has_gold() ? Gain.gold() : 0 });
			}
			break;
		case portfolio::mmo::Packet::kEnchantResult:
			EnchantResults.push_back(Packet.enchant_result());
			break;
		case portfolio::mmo::Packet::kRequestResult:
			if (const auto Asked = Waiting.extract(Packet.request_result().request_id()); !Asked.empty() && Packet.request_result().result() == portfolio::mmo::FAIL_REASON_NONE)
			{
				Done.push_back(Asked.mapped());
			}
			if (Packet.request_result().result() != portfolio::mmo::FAIL_REASON_NONE)
			{
				Failures.push_back({ Packet.request_result().request_id(), Packet.request_result().result() });
			}
			break;
		default:
			break;
		}
	}

	uint32_t FInventory::CountOf(uint32_t ItemId) const
	{
		uint32_t Count = 0;
		for (const auto& [Index, Slot] : Filled)
		{
			Count += Slot.item_id() == ItemId ? Slot.count() : 0;
		}
		return Count;
	}

	std::optional<uint32_t> FInventory::FirstSlotOf(uint32_t ItemId) const
	{
		for (const auto& [Index, Slot] : Filled)
		{
			if (Slot.item_id() == ItemId)
			{
				return Index;
			}
		}
		return std::nullopt;
	}

	bool FInventory::HasRoom(const MmoData::FGameData& Data, uint32_t ItemId) const
	{
		const portfolio::mmo::data::ItemsRow* Item = Data.Item(ItemId);
		if (!Item)
		{
			return false;
		}
		if (Item->stackable() && FirstSlotOf(ItemId))
		{
			return true;
		}
		return Filled.size() < Data.Constants.inventory_slots();
	}

	portfolio::mmo::Packet FInventory::UseItem(uint32_t Slot)
	{
		portfolio::mmo::Packet Packet;
		Packet.mutable_use_item()->set_slot(Slot);
		Packet.mutable_use_item()->set_request_id(++NextRequest);
		Wait(Packet, Slot);
		return Packet;
	}

	portfolio::mmo::FailReason FInventory::CanEquip(const portfolio::mmo::data::ItemsRow& Item, uint32_t Class, uint32_t Level)
	{
		if (Item.kind() != portfolio::mmo::data::ITEM_KIND_EQUIPMENT)
		{
			return portfolio::mmo::FAIL_REASON_UNUSABLE_ITEM;
		}
		if (Item.has_level() && Level < Item.level())
		{
			return portfolio::mmo::FAIL_REASON_LEVEL_TOO_LOW;
		}
		if (Item.has_class_() && Item.class_() != Class)
		{
			return portfolio::mmo::FAIL_REASON_WRONG_CLASS;
		}
		return portfolio::mmo::FAIL_REASON_NONE;
	}

	FStatDelta FInventory::GearStats(const MmoData::FGameData& Data, const portfolio::mmo::data::ItemsRow& Item, uint32_t Enchant)
	{
		const portfolio::mmo::data::EnchantsRow* Step = Enchant > 0 ? Data.Enchant(Enchant) : nullptr;
		const double Rate = Step ? Step->stat_rate() : 1.0;
		const auto Scaled = [Rate](uint32_t Value) { return static_cast<int32_t>(std::floor(Value * Rate)); };
		return { Scaled(Item.attack()), Scaled(Item.defense()), Scaled(Item.max_hp()), Scaled(Item.max_mp()) };
	}

	FStatDelta FInventory::Compare(const MmoData::FGameData& Data, const portfolio::mmo::data::ItemsRow& Item, uint32_t Enchant) const
	{
		FStatDelta Delta = GearStats(Data, Item, Enchant);
		const auto Found = Equipped.find(static_cast<uint32_t>(Item.slot()) - 1);
		if (const portfolio::mmo::data::ItemsRow* Current = Found != Equipped.end() ? Data.Item(Found->second.item_id()) : nullptr)
		{
			const FStatDelta Worn = GearStats(Data, *Current, Found->second.enchant());
			Delta.Attack -= Worn.Attack;
			Delta.Defense -= Worn.Defense;
			Delta.MaxHp -= Worn.MaxHp;
			Delta.MaxMp -= Worn.MaxMp;
		}
		return Delta;
	}

	portfolio::mmo::Packet FInventory::Equip(uint32_t Slot)
	{
		portfolio::mmo::Packet Packet;
		Packet.mutable_equip()->set_slot(Slot);
		Packet.mutable_equip()->set_request_id(++NextRequest);
		Wait(Packet);
		return Packet;
	}

	portfolio::mmo::Packet FInventory::Unequip(uint32_t EquipSlot)
	{
		portfolio::mmo::Packet Packet;
		Packet.mutable_unequip()->set_equip_slot(EquipSlot);
		Packet.mutable_unequip()->set_request_id(++NextRequest);
		Wait(Packet);
		return Packet;
	}

	portfolio::mmo::Packet FInventory::Enchant(portfolio::mmo::ItemPlace Place, uint32_t Slot, uint32_t ScrollSlot)
	{
		portfolio::mmo::Packet Packet;
		Packet.mutable_enchant()->set_place(Place);
		Packet.mutable_enchant()->set_slot(Slot);
		Packet.mutable_enchant()->set_scroll_slot(ScrollSlot);
		Packet.mutable_enchant()->set_request_id(++NextRequest);
		Wait(Packet);
		return Packet;
	}

	std::optional<double> FInventory::NextEnchantChance(const MmoData::FGameData& Data, uint32_t Enchant)
	{
		const portfolio::mmo::data::EnchantsRow* Next = Data.Enchant(Enchant + 1);
		return Next ? std::optional<double>(Next->chance()) : std::nullopt;
	}

	std::vector<portfolio::mmo::EnchantResult> FInventory::TakeEnchantResults()
	{
		return std::exchange(EnchantResults, {});
	}

	portfolio::mmo::Packet FInventory::PickUp(uint32_t EntityId)
	{
		portfolio::mmo::Packet Packet;
		Packet.mutable_pick_up()->set_entity_id(EntityId);
		Packet.mutable_pick_up()->set_request_id(++NextRequest);
		Wait(Packet);
		return Packet;
	}

	portfolio::mmo::Packet FInventory::DropItem(uint32_t Slot, uint32_t Count)
	{
		portfolio::mmo::Packet Packet;
		Packet.mutable_drop_item()->set_slot(Slot);
		Packet.mutable_drop_item()->set_count(Count);
		Packet.mutable_drop_item()->set_request_id(++NextRequest);
		Wait(Packet);
		return Packet;
	}

	portfolio::mmo::Packet FInventory::Buy(uint32_t ItemId, uint32_t Count)
	{
		portfolio::mmo::Packet Packet;
		Packet.mutable_buy()->set_item_id(ItemId);
		Packet.mutable_buy()->set_count(Count);
		Packet.mutable_buy()->set_request_id(++NextRequest);
		Wait(Packet);
		return Packet;
	}

	portfolio::mmo::Packet FInventory::QuestAccept()
	{
		portfolio::mmo::Packet Packet;
		Packet.mutable_quest_accept()->set_request_id(++NextRequest);
		Wait(Packet);
		return Packet;
	}

	portfolio::mmo::Packet FInventory::QuestComplete()
	{
		portfolio::mmo::Packet Packet;
		Packet.mutable_quest_complete()->set_request_id(++NextRequest);
		Wait(Packet);
		return Packet;
	}

	portfolio::mmo::Packet FInventory::Craft(uint32_t RecipeId)
	{
		portfolio::mmo::Packet Packet;
		Packet.mutable_craft()->set_recipe_id(RecipeId);
		Packet.mutable_craft()->set_request_id(++NextRequest);
		Wait(Packet);
		return Packet;
	}

	portfolio::mmo::Packet FInventory::Deposit(uint32_t Slot, uint32_t Count)
	{
		portfolio::mmo::Packet Packet;
		Packet.mutable_storage_deposit()->set_slot(Slot);
		Packet.mutable_storage_deposit()->set_count(Count);
		Packet.mutable_storage_deposit()->set_request_id(++NextRequest);
		Wait(Packet);
		return Packet;
	}

	portfolio::mmo::Packet FInventory::Withdraw(uint32_t StorageSlot, uint32_t Count)
	{
		portfolio::mmo::Packet Packet;
		Packet.mutable_storage_withdraw()->set_slot(StorageSlot);
		Packet.mutable_storage_withdraw()->set_count(Count);
		Packet.mutable_storage_withdraw()->set_request_id(++NextRequest);
		Wait(Packet);
		return Packet;
	}

	portfolio::mmo::Packet FInventory::Sell(uint32_t Slot, uint32_t Count)
	{
		portfolio::mmo::Packet Packet;
		Packet.mutable_sell()->set_slot(Slot);
		Packet.mutable_sell()->set_count(Count);
		Packet.mutable_sell()->set_request_id(++NextRequest);
		Wait(Packet);
		return Packet;
	}

	uint32_t FInventory::MaxBuy(const MmoData::FGameData& Data, uint32_t ItemId) const
	{
		const portfolio::mmo::data::ShopsRow* Row = Data.ShopItem(ItemId);
		return Row && Row->price() > 0 ? static_cast<uint32_t>(std::min<uint64_t>(Money / Row->price(), UINT32_MAX)) : 0;
	}

	std::vector<FItemGain> FInventory::TakeGains()
	{
		return std::exchange(Gains, {});
	}

	void FInventory::Wait(const portfolio::mmo::Packet& Packet, uint32_t Slot)
	{
		const auto Used = Filled.find(Slot);
		Waiting[NextRequest] = { Packet.body_case(), Used != Filled.end() ? Used->second.item_id() : 0 };
	}

	std::vector<FRequestDone> FInventory::TakeDone()
	{
		return std::exchange(Done, {});
	}

	std::vector<FRequestFailure> FInventory::TakeFailures()
	{
		return std::exchange(Failures, {});
	}
}
