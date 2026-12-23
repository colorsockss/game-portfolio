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
		Result.Enchants.mutable_rows(0)->set_stat_rate(1.1);
		Result.Enchants.mutable_rows(1)->set_stat_rate(1.5);
		Result.Items.mutable_rows(1)->set_attack(20);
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
		Expect(!Selling.bAsk && MmoScreen::ShopSell(Tables, Bag, 1).bAsk, "only an item that cannot be stacked is asked about");
		const MmoScreen::FShopChoice Worthless = MmoScreen::ShopSell(Tables, Bag, 1);
		Expect(Worthless.Item && Worthless.Max == 0, "an item without a sell price cannot be sold");
		Expect(!MmoScreen::ShopSell(Tables, Bag, 5).Item, "an empty slot is not a choice");
	}

	/** 사기 목록: 다른 직업의 것은 뒤로 가고, 직업을 모르면 표의 차례 그대로다. */
	void OtherClassesGoodsComeLast()
	{
		MmoData::FGameData Tables = Data();
		Tables.Items.mutable_rows(0)->set_class_(2);
		const std::vector<MmoScreen::FShopGoods> Knight = MmoScreen::ShopGoods(Tables, 1);
		Expect(Knight.size() == 2 && Knight[0].ItemId == Sword && !Knight[0].bOther && Knight[1].ItemId == Potion && Knight[1].bOther, "another class's goods come last");
		const std::vector<MmoScreen::FShopGoods> Unknown = MmoScreen::ShopGoods(Tables, 0);
		Expect(Unknown[0].ItemId == Potion && !Unknown[0].bOther, "without a class the table order stays");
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
		Expect(Safe.Stats.size() == 1 && Safe.Stats[0].Value == 20 && Safe.Stats[0].Change == 2, "the next step shows what it adds");
		const MmoScreen::FEnchantChoice Risky = MmoScreen::EnchantChoice(Tables, Bag, Scroll, Targets[1]);
		Expect(Risky.bCanGo && Risky.bRisky && Risky.Enchant == 1, "a step that can fail is risky");
		const MmoScreen::FEnchantChoice Maxed = MmoScreen::EnchantChoice(Tables, Bag, Scroll, Targets[2]);
		Expect(Maxed.bFound && !Maxed.Chance && !Maxed.bCanGo, "the last step cannot go further");
		Expect(Maxed.Stats.size() == 1 && Maxed.Stats[0].Value == 30 && Maxed.Stats[0].Change == 0, "the last step adds nothing");
		Expect(!MmoScreen::EnchantChoice(Tables, Bag, Scroll, std::nullopt).bFound, "nothing picked");
		Expect(!MmoScreen::EnchantChoice(Tables, Bag, Scroll, MmoScreen::FEnchantTarget{ 9, false }).bFound, "a target that broke is gone");
	}

	/** 제작 목록: 갈래, 지금 만들 수 있는 것, 내 직업으로 거르고 차례는 표 그대로다. */
	void RecipesAreFiltered()
	{
		MmoData::FGameData Tables = Data();
		Tables.Constants.set_inventory_slots(10);
		Tables.Items.mutable_rows(1)->set_family(7);
		Tables.Items.mutable_rows(1)->set_grade(portfolio::mmo::data::ITEM_GRADE_COMMON);
		Tables.Items.mutable_rows(1)->set_slot(portfolio::mmo::data::EQUIP_SLOT_WEAPON);
		Tables.Items.mutable_rows(1)->set_class_(1);
		portfolio::mmo::data::RecipesRow* Brew = Tables.Recipes.add_rows();
		Brew->set_kind(portfolio::mmo::data::RECIPE_KIND_ITEM);
		Brew->set_item_id(Potion);
		Brew->set_level(1);
		Brew->add_materials(Scroll);
		Brew->add_material_counts(2);
		portfolio::mmo::data::RecipesRow* Forge = Tables.Recipes.add_rows();
		Forge->set_kind(portfolio::mmo::data::RECIPE_KIND_EQUIPMENT);
		Forge->set_family(7);
		Forge->set_level(20);
		MmoWorld::FInventory Bag;
		Put(Bag, portfolio::mmo::ITEM_PLACE_INVENTORY, 0, Scroll, 5, 0, 0);

		using MmoScreen::ERecipeTab;
		const std::vector<MmoScreen::FRecipeRow> All = MmoScreen::RecipeRows(Tables, Bag, 1, ERecipeTab::All, false, 0);
		Expect(All.size() == 2 && All[0].Times == 2 && All[1].Index == 1 && All[1].Times == 0, "every recipe shows how many times it can be made");
		const std::vector<MmoScreen::FRecipeRow> Weapons = MmoScreen::RecipeRows(Tables, Bag, 1, ERecipeTab::Weapon, false, 0);
		Expect(Weapons.size() == 1 && Weapons[0].Index == 1, "a tab keeps only its kind");
		const std::vector<MmoScreen::FRecipeRow> Ready = MmoScreen::RecipeRows(Tables, Bag, 1, ERecipeTab::All, true, 0);
		Expect(Ready.size() == 1 && Ready[0].Index == 0, "a recipe above my level is not ready");
		Expect(MmoScreen::RecipeRows(Tables, Bag, 20, ERecipeTab::All, false, 2).size() == 1, "another class's gear is left out, items for everyone stay");
	}

	/** 이어서 강화: 단계마다의 확률을 곱하고, 표에 없는 단계까지는 갈 수 없다. */
	void EnchantChainMultipliesTheSteps()
	{
		const MmoData::FGameData Tables = Data();
		Expect(MmoScreen::EnchantChain(Tables, 0, 1) == 1.0 && MmoScreen::EnchantChain(Tables, 0, 2) == 0.5, "the chances multiply");
		Expect(MmoScreen::EnchantChain(Tables, 1, 3) == 0.0, "a step beyond the table cannot be reached");
	}
}

int main()
{
	RecipesAreFiltered();
	EnchantChainMultipliesTheSteps();
	TheShopLimitsTheCount();
	OtherClassesGoodsComeLast();
	EnchantNeedsAScrollAndANextStep();
	if (Failures == 0)
	{
		std::printf("Trade view tests passed\n");
	}
	return Failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
