#include "Screen/TradeViews.h"

#include "World/Crafting.h"

#include <algorithm>

namespace MmoScreen
{
	std::vector<FShopGoods> ShopGoods(const MmoData::FGameData& Data, uint32_t Class)
	{
		std::vector<FShopGoods> Result;
		for (const portfolio::mmo::data::ShopsRow& Row : Data.Shops.rows())
		{
			const portfolio::mmo::data::ItemsRow* Item = Data.Item(Row.item_id());
			const std::optional<uint32_t> Needed = Item ? DescribeItem(Data, {}, nullptr, *Item).Class : std::nullopt;
			Result.push_back({ Row.item_id(), Class != 0 && Needed && *Needed != Class });
		}
		std::stable_partition(Result.begin(), Result.end(), [](const FShopGoods& Goods) { return !Goods.bOther; });
		return Result;
	}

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
			Result.bAsk = !Result.Item->stackable();
		}
		return Result;
	}

	std::vector<FRecipeRow> RecipeRows(const MmoData::FGameData& Data, const MmoWorld::FInventory& Inventory, uint32_t Level, ERecipeTab Tab, bool bReady, uint32_t Class)
	{
		std::vector<FRecipeRow> Rows;
		for (int Index = 0; Index < Data.Recipes.rows_size(); ++Index)
		{
			const portfolio::mmo::data::ItemsRow* Item = Data.RecipeItem(Data.Recipes.rows(Index));
			if (!Item || (Class != 0 && Item->has_class_() && Item->class_() != Class))
			{
				continue;
			}
			const ERecipeTab Kind = Item->kind() != portfolio::mmo::data::ITEM_KIND_EQUIPMENT ? ERecipeTab::Consumable
				: Item->slot() == portfolio::mmo::data::EQUIP_SLOT_WEAPON ? ERecipeTab::Weapon
				: Item->slot() == portfolio::mmo::data::EQUIP_SLOT_ACCESSORY ? ERecipeTab::Accessory : ERecipeTab::Armor;
			const MmoWorld::FCraftCheck Check = MmoWorld::CheckCraft(Data.Recipes.rows(Index), Inventory, Data, Level);
			const uint32_t Times = Check.bLevel ? Check.Times : 0;
			if ((Tab == ERecipeTab::All || Tab == Kind) && (!bReady || Times > 0))
			{
				Rows.push_back({ Index, Times });
			}
		}
		return Rows;
	}

	double EnchantChain(const MmoData::FGameData& Data, uint32_t From, uint32_t To)
	{
		double Chance = 1.0;
		for (uint32_t Step = From; Step < To; ++Step)
		{
			Chance *= MmoWorld::FInventory::NextEnchantChance(Data, Step).value_or(0.0);
		}
		return Chance;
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
		if (Result.Item)
		{
			const MmoWorld::FStatDelta Now = MmoWorld::FInventory::GearStats(Data, *Result.Item, Result.Enchant);
			const MmoWorld::FStatDelta Next = MmoWorld::FInventory::GearStats(Data, *Result.Item, Result.Enchant + (Result.Chance ? 1 : 0));
			Result.Stats = StatLines(Now, { Next.Attack - Now.Attack, Next.Defense - Now.Defense, Next.MaxHp - Now.MaxHp, Next.MaxMp - Now.MaxMp });
		}
		return Result;
	}
}
