#include "Screen/TradeViews.h"

namespace MmoScreen
{
	FShopChoice ShopBuy(const MmoData::FGameData& Data, const MmoWorld::FInventory& Inventory, uint32_t ItemId)
	{
		FShopChoice Result;
		const portfolio::mmo::data::ShopsRow* Row = Data.ShopItem(ItemId);
		Result.Item = Row ? Data.Item(Row->item_id()) : nullptr;
		if (Result.Item)
		{
			const uint32_t Affordable = Inventory.MaxBuy(Data, ItemId);
			Result.Price = Row->price();
			Result.Max = Result.Item->stackable() ? Affordable : std::min<uint32_t>(Affordable, 1);
		}
		return Result;
	}

	FShopChoice ShopSell(const MmoData::FGameData& Data, const MmoWorld::FInventory& Inventory, uint32_t Slot)
	{
		FShopChoice Result;
		const auto Found = Inventory.Slots().find(Slot);
		Result.Item = Found != Inventory.Slots().end() ? Data.Item(Found->second.item_id()) : nullptr;
		if (Result.Item)
		{
			Result.Price = Result.Item->sell_price();
			Result.Max = Result.Price > 0 ? Found->second.count() : 0;
		}
		return Result;
	}

	std::vector<FEnchantTarget> EnchantTargets(const MmoData::FGameData& Data, const MmoWorld::FInventory& Inventory)
	{
		std::vector<FEnchantTarget> Result;
		const auto Add = [&](const std::map<uint32_t, portfolio::mmo::ItemSlot>& Place, bool bWorn)
		{
			for (const auto& [Index, Slot] : Place)
			{
				const portfolio::mmo::data::ItemsRow* Item = Data.Item(Slot.item_id());
				if (Item && Item->kind() == portfolio::mmo::data::ITEM_KIND_EQUIPMENT)
				{
					Result.push_back({ Index, bWorn });
				}
			}
		};
		Add(Inventory.Worn(), true);
		Add(Inventory.Slots(), false);
		return Result;
	}

	FEnchantChoice EnchantChoice(const MmoData::FGameData& Data, const MmoWorld::FInventory& Inventory, uint32_t ScrollItemId, std::optional<FEnchantTarget> Target)
	{
		FEnchantChoice Result;
		Result.Scrolls = Inventory.CountOf(ScrollItemId);
		if (!Target)
		{
			return Result;
		}
		const std::map<uint32_t, portfolio::mmo::ItemSlot>& Place = Target->bWorn ? Inventory.Worn() : Inventory.Slots();
		const auto Found = Place.find(Target->Index);
		if (Found == Place.end())
		{
			return Result;
		}
		Result.bFound = true;
		Result.Item = Data.Item(Found->second.item_id());
		Result.Enchant = Found->second.enchant();
		Result.Chance = MmoWorld::FInventory::NextEnchantChance(Data, Result.Enchant);
		Result.bRisky = Result.Chance && *Result.Chance < 1.0;
		Result.bCanGo = Result.Chance && Result.Scrolls > 0;
		return Result;
	}
}
