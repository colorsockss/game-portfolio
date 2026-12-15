// Screen/TradeViews(상점과 강화 창에서 고른 것으로 할 수 있는 일)를 UE 없이 컴파일해 확인한다. run.mjs가 빌드하고 실행한다.
#include <cstdio>
#include <cstdlib>

#include "Data/GameData.h"
#include "Screen/TradeViews.h"
#include "World/Inventory.h"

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

	constexpr uint32_t Potion = 2001;
	constexpr uint32_t Sword = 1001;
	constexpr uint32_t Scroll = 2006;
	constexpr uint32_t Keepsake = 3001;

	/** 물약(겹침, 10골드에 사고 4골드에 팖), 검(장비, 100골드), 주문서, 팔 수 없는 물건. 강화는 +1이 확실하고 +2가 절반이며 +2가 끝이다. */
	MmoData::FGameData Data()
	{
		MmoData::FGameData Result;
		const auto Item = [&Result](uint32_t Id, bool bStackable, uint32_t SellPrice, portfolio::mmo::data::ItemKind Kind)
		{
			portfolio::mmo::data::ItemsRow* Row = Result.Items.add_rows();
			Row->set_id(Id);
			Row->set_stackable(bStackable);
			Row->set_sell_price(SellPrice);
			Row->set_kind(Kind);
		};
		Item(Potion, true, 4, portfolio::mmo::data::ITEM_KIND_CONSUMABLE);
		Item(Sword, false, 30, portfolio::mmo::data::ITEM_KIND_EQUIPMENT);
		Item(Scroll, true, 1, portfolio::mmo::data::ITEM_KIND_CONSUMABLE);
		Item(Keepsake, false, 0, portfolio::mmo::data::ITEM_KIND_MATERIAL);
		const auto Shop = [&Result](uint32_t ItemId, uint32_t Price)
		{
			portfolio::mmo::data::ShopsRow* Row = Result.Shops.add_rows();
			Row->set_item_id(ItemId);
			Row->set_price(Price);
		};
		Shop(Potion, 10);
		Shop(Sword, 100);
		const auto Step = [&Result](uint32_t Id, double Chance)
		{
			portfolio::mmo::data::EnchantsRow* Row = Result.Enchants.add_rows();
			Row->set_id(Id);
			Row->set_chance(Chance);
		};
		Step(1, 1.0);
		Step(2, 0.5);
		return Result;
	}

	void Put(MmoWorld::FInventory& Inventory, portfolio::mmo::ItemPlace Place, uint32_t Index, uint32_t ItemId, uint32_t Count, uint32_t Enchant, uint64_t Gold)
	{
		portfolio::mmo::Packet Packet;
		portfolio::mmo::ItemSlot* Slot = Packet.mutable_inventory_changed()->add_slots();
		Slot->set_place(Place);
		Slot->set_index(Index);
		Slot->set_item_id(ItemId);
		Slot->set_count(Count);
		Slot->set_enchant(Enchant);
		Packet.mutable_inventory_changed()->set_gold(Gold);
		Inventory.Apply(Packet);
	}

	/** 사기: 겹치는 것은 골드가 닿는 만큼, 장비는 하나씩, 골드가 모자라면 못 산다. 팔기: 칸의 수만큼, 값이 0이면 못 판다. */
	void TheShopLimitsTheCount()
	{
		const MmoData::FGameData Tables = Data();
		MmoWorld::FInventory Bag;
		Put(Bag, portfolio::mmo::ITEM_PLACE_INVENTORY, 0, Potion, 7, 0, 250);
		Put(Bag, portfolio::mmo::ITEM_PLACE_INVENTORY, 1, Keepsake, 1, 0, 250);

		const MmoScreen::FShopChoice Potions = MmoScreen::ShopBuy(Tables, Bag, Potion);
		Expect(Potions.Item && Potions.Price == 10 && Potions.Max == 25, "stackable items are bought up to the gold");
		Expect(MmoScreen::ShopBuy(Tables, Bag, Sword).Max == 1, "equipment is bought one at a time");
		Expect(!MmoScreen::ShopBuy(Tables, Bag, Keepsake).Item, "an item the shop does not list is not a choice");

		MmoWorld::FInventory Poor;
		Put(Poor, portfolio::mmo::ITEM_PLACE_INVENTORY, 0, Potion, 1, 0, 9);
		const MmoScreen::FShopChoice TooDear = MmoScreen::ShopBuy(Tables, Poor, Potion);
		Expect(TooDear.Item && TooDear.Max == 0, "without the gold the item shows but cannot be bought");

		const MmoScreen::FShopChoice Selling = MmoScreen::ShopSell(Tables, Bag, 0);
		Expect(Selling.Item && Selling.Price == 4 && Selling.Max == 7, "a stack sells up to its count");
		const MmoScreen::FShopChoice Worthless = MmoScreen::ShopSell(Tables, Bag, 1);
		Expect(Worthless.Item && Worthless.Max == 0, "an item without a sell price cannot be sold");
		Expect(!MmoScreen::ShopSell(Tables, Bag, 5).Item, "an empty slot is not a choice");
	}

	/** 강화: 대상은 입은 장비 먼저 그 뒤 가방의 장비뿐. 주문서가 있고 다음 단계가 있을 때만 누를 수 있고, 확률이 1보다 낮으면 위험하다. */
	void EnchantNeedsAScrollAndANextStep()
	{
		const MmoData::FGameData Tables = Data();
		MmoWorld::FInventory Bag;
		Put(Bag, portfolio::mmo::ITEM_PLACE_INVENTORY, 0, Potion, 3, 0, 0);
		Put(Bag, portfolio::mmo::ITEM_PLACE_INVENTORY, 2, Sword, 1, 1, 0);
		Put(Bag, portfolio::mmo::ITEM_PLACE_INVENTORY, 3, Sword, 1, 2, 0);
		Put(Bag, portfolio::mmo::ITEM_PLACE_EQUIPMENT, 1, Sword, 1, 0, 0);

		const std::vector<MmoScreen::FEnchantTarget> Targets = MmoScreen::EnchantTargets(Tables, Bag);
		Expect(Targets.size() == 3 && Targets[0].bWorn && Targets[0].Index == 1 && !Targets[1].bWorn && Targets[1].Index == 2 && Targets[2].Index == 3,
			"only equipment is a target, worn first");

		const MmoScreen::FEnchantChoice NoScroll = MmoScreen::EnchantChoice(Tables, Bag, Scroll, Targets[0]);
		Expect(NoScroll.bFound && NoScroll.Chance && !NoScroll.bCanGo, "without a scroll the step shows but cannot start");

		Put(Bag, portfolio::mmo::ITEM_PLACE_INVENTORY, 4, Scroll, 2, 0, 0);
		const MmoScreen::FEnchantChoice Safe = MmoScreen::EnchantChoice(Tables, Bag, Scroll, Targets[0]);
		Expect(Safe.Scrolls == 2 && Safe.bCanGo && !Safe.bRisky && Safe.Enchant == 0, "a certain step starts without a warning");
		const MmoScreen::FEnchantChoice Risky = MmoScreen::EnchantChoice(Tables, Bag, Scroll, Targets[1]);
		Expect(Risky.bCanGo && Risky.bRisky && Risky.Enchant == 1, "a step that can fail is risky");
		const MmoScreen::FEnchantChoice Maxed = MmoScreen::EnchantChoice(Tables, Bag, Scroll, Targets[2]);
		Expect(Maxed.bFound && !Maxed.Chance && !Maxed.bCanGo, "the last step cannot go further");
		Expect(!MmoScreen::EnchantChoice(Tables, Bag, Scroll, std::nullopt).bFound, "nothing picked");
		Expect(!MmoScreen::EnchantChoice(Tables, Bag, Scroll, MmoScreen::FEnchantTarget{ 9, false }).bFound, "a target that broke is gone");
	}
}

int main()
{
	TheShopLimitsTheCount();
	EnchantNeedsAScrollAndANextStep();
	if (Failures == 0)
	{
		std::printf("Trade view tests passed\n");
	}
	return Failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
