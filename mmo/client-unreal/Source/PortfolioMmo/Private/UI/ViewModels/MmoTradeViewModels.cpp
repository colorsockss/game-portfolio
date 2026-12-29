#include "UI/ViewModels/MmoTradeViewModels.h"

#include "Game/MmoCues.h"
#include "Net/MmoSession.h"
#include "Screen/TradeViews.h"
#include "UI/MmoIcons.h"
#include "UI/MmoItemText.h"
#include "UI/MmoText.h"
#include "UI/MmoUiFlow.h"
#include "UiScreenManager.h"
#include "UI/ViewModels/MmoItemSlotViewModel.h"
#include "World/Crafting.h"
#include "World/FailMessages.h"

#include <algorithm>

namespace
{
	/** 모자란 것과 실패, 넉넉한 것, 눈에 띄지 않는 글, 강화 성공의 색. */
	const FLinearColor ShortColor(1.0f, 0.4f, 0.35f);
	const FLinearColor EnoughColor(0.45f, 0.9f, 0.55f);
	const FLinearColor QuietColor(0.46f, 0.45f, 0.43f);
	const FLinearColor GoldColor(1.0f, 0.79f, 0.43f);

	/** 확률(0–1)을 소수 한 자리까지의 백분율로. */
	FString Percent(double Chance)
	{
		return FString::SanitizeFloat(FMath::RoundToDouble(Chance * 1000.0) / 10.0, 0);
	}

	FString Number(uint64 Value)
	{
		return FText::AsNumber(Value).ToString();
	}

	/** 아이템의 큰 그림. 그림이 없으면 아무것도 그리지 않는다. */
	FSlateBrush PictureOf(uint32 ItemId)
	{
		const UMmoIcons* Icons = LoadObject<UMmoIcons>(nullptr, UMmoIcons::Path);
		UTexture2D* Texture = ItemId != 0 && Icons ? Icons->Load(EMmoIconKind::Item, static_cast<int32>(ItemId)) : nullptr;
		FSlateBrush Brush;
		Brush.SetResourceObject(Texture);
		Brush.DrawAs = Texture ? ESlateBrushDrawType::Image : ESlateBrushDrawType::NoDrawType;
		return Brush;
	}

	int32 QuantityMax(uint32 Count)
	{
		return static_cast<int32>(FMath::Min<uint32>(Count, MAX_int32));
	}
}

void UMmoBandViewModel::Show(const FText& InText, const FLinearColor& InColor, const FSlateBrush& InBroken)
{
	Broken = InBroken;
	UI_SET_TEXT(Text, InText);
	UI_SET(Color, FSlateColor(InColor));
	ShownAt = FPlatformTime::Seconds();
}

void UMmoBandViewModel::Hide()
{
	ShownAt = -100.0;
}

void UMmoBandViewModel::Refresh(UMmoSession&)
{
	UI_SET(Age, static_cast<float>(FMath::Min(FPlatformTime::Seconds() - ShownAt, 100.0)));
	UI_SET(Opacity, FMath::Min(FMath::Clamp(Age / 0.08f, 0.0f, 1.0f), FMath::Clamp((2.2f - Age) / 0.4f, 0.0f, 1.0f)));
	UI_SET(Scale, 1.0f + 0.35f * FMath::Square(1.0f - FMath::Clamp(Age / 0.18f, 0.0f, 1.0f)));
}

void UMmoStorageViewModel::RefreshView(UMmoSession& InSession)
{
	if (Slots.IsEmpty())
	{
		for (int32 Index = 0; Index < static_cast<int32>(InSession.Data().Constants.storage_slots()); ++Index)
		{
			UMmoItemSlotViewModel* Entry = NewObject<UMmoItemSlotViewModel>(this);
			Entry->SlotIndex = Index;
			Entry->bStorage = true;
			Slots.Add(Entry);
		}
	}
	if (InSession.Storage().Version() != ShownVersion || InSession.Strings().Version() != ShownLanguage)
	{
		ShownVersion = InSession.Storage().Version();
		ShownLanguage = InSession.Strings().Version();
		UMmoItemSlotViewModel::RefreshAll(Slots, InSession);
	}
}

void UMmoStorageViewModel::Open()
{
	ForgetRequest();
}

void UMmoStorageViewModel::Move(bool bWithdraw, uint32 Slot)
{
	UMmoSession& Net = Session();
	const auto& Place = bWithdraw ? Net.Storage().Slots() : Net.Inventory().Slots();
	const auto Found = Place.find(Slot);
	if (Found == Place.end() || IsWaiting())
	{
		return;
	}
	// 둘 이상 겹친 칸은 수량을 묻는다.
	AskCount(MmoText::Get(&Net, bWithdraw ? TEXT("storage.withdrawCount") : TEXT("storage.depositCount")), Found->second.count(), [this, bWithdraw, Slot](uint32 Count)
	{
		Request([&](MmoWorld::FInventory& Bag) { return bWithdraw ? Bag.Withdraw(Slot, Count) : Bag.Deposit(Slot, Count); });
	});
}

UMmoShopViewModel::UMmoShopViewModel()
{
	Picture = CreateDefaultSubobject<UMmoItemSlotViewModel>(TEXT("Picture"));
}

void UMmoShopViewModel::RefreshView(UMmoSession& InSession)
{
	if (BuyEntries.IsEmpty())
	{
		for (int32 Index = 0; Index < InSession.Data().Shops.rows_size(); ++Index)
		{
			BuyEntries.Add(NewObject<UMmoItemSlotViewModel>(this));
			BuyEntries[Index]->ItemId = InSession.Data().Shops.rows(Index).item_id();
		}
		for (int32 Index = 0; Index < static_cast<int32>(InSession.Data().Constants.inventory_slots()); ++Index)
		{
			SellEntries.Add(NewObject<UMmoItemSlotViewModel>(this));
			SellEntries[Index]->SlotIndex = Index;
		}
	}
	UI_SET(bActWaiting, IsWaiting());
	const MmoWorld::FInventory& Inventory = InSession.Inventory();
	if (Inventory.Version() == ShownVersion && InSession.Strings().Version() == ShownLanguage)
	{
		return;
	}
	ShownVersion = Inventory.Version();
	ShownLanguage = InSession.Strings().Version();
	UMmoItemSlotViewModel::RefreshAll(BuyEntries, InSession);
	UMmoItemSlotViewModel::RefreshAll(SellEntries, InSession);
	for (UMmoItemSlotViewModel* Entry : BuyEntries)
	{
		Entry->SetPicked(bBuying && Entry->ItemId == Selected);
		if (const portfolio::mmo::data::ItemsRow* Item = InSession.Data().Item(Entry->ItemId))
		{
			const uint32 Price = MmoScreen::ShopBuy(InSession.Data(), Inventory, Entry->ItemId).Price;
			Entry->SetRow(MmoText::Get(&InSession, Item->name_key()), FText::AsNumber(Price), Price > Inventory.Gold() ? ShortColor : GoldColor);
		}
	}
	for (UMmoItemSlotViewModel* Entry : SellEntries)
	{
		Entry->SetPicked(!bBuying && Entry->SlotIndex == Selected && Entry->ShownItem() != 0);
	}
	UI_SET_TEXT(Gold, MmoText::Format(&InSession, TEXT("shop.gold"), { Number(Inventory.Gold()) }));
	UI_SET_TEXT(ActLabel, MmoText::Get(&InSession, bBuying ? TEXT("shop.buy") : TEXT("shop.sell")));

	const MmoScreen::FShopChoice Choice = Selected < 0 ? MmoScreen::FShopChoice()
		: bBuying ? MmoScreen::ShopBuy(InSession.Data(), Inventory, static_cast<uint32>(Selected))
		: MmoScreen::ShopSell(InSession.Data(), Inventory, static_cast<uint32>(Selected));
	UI_SET(bActAllowed, Choice.Max > 0);
	// 고르지 않았거나 판 칸이 비었으면 빈 칸으로 둔다.
	Picture->ItemId = bBuying && Choice.Item ? Choice.Item->id() : 0;
	Picture->SlotIndex = !bBuying && Choice.Item ? static_cast<int32>(Selected) : -1;
	Picture->Refresh(InSession);
	if (!Choice.Item)
	{
		UI_SET_TEXT(Name, MmoText::Get(&InSession, bBuying ? TEXT("shop.pickBuy") : TEXT("shop.pickSell")));
		UI_SET(NameColor, FSlateColor(FLinearColor::White));
		UI_SET_TEXT(Info, FText::GetEmpty());
		return;
	}
	const uint32 Enchant = bBuying ? 0 : Inventory.Slots().at(static_cast<uint32>(Selected)).enchant();
	const MmoScreen::FItemDetailView View = MmoScreen::DescribeItem(InSession.Data(), Inventory, InSession.World().SelfEntity(), *Choice.Item, Enchant);
	UI_SET_TEXT(Name, MmoItemText::Name(InSession, *Choice.Item, Enchant));
	UI_SET(NameColor, FSlateColor(UMmoItemSlotViewModel::GradeColor(Choice.Item->grade())));
	TArray<FString> Lines = { FString::Join(MmoItemText::Facts(InSession, View), TEXT(" · ")) };
	if (View.bGear)
	{
		Lines.Add(MmoItemText::Stats(InSession, View).ToString());
	}
	Lines.Add(MmoItemText::Description(InSession, *Choice.Item).ToString());
	Lines.Add(MmoText::Format(&InSession, bBuying ? TEXT("shop.price") : TEXT("detail.sell"), { Number(Choice.Price) }).ToString());
	UI_SET_TEXT(Info, FText::FromString(FString::Join(Lines, TEXT("\n"))));
}

void UMmoShopViewModel::Open()
{
	UMmoSession& Net = Session();
	const MmoWorld::FEntity* Me = Net.World().SelfEntity();
	const std::vector<MmoScreen::FShopGoods> Goods = MmoScreen::ShopGoods(Net.Data(), Me ? static_cast<uint32>(Me->Info.character_class()) : 0);
	for (int32 Index = 0; Index < BuyEntries.Num(); ++Index)
	{
		BuyEntries[Index]->ItemId = Goods[Index].ItemId;
		BuyEntries[Index]->SetDimmed(Goods[Index].bOther);
	}
	PickBuy(BuyEntries.IsEmpty() ? 0 : BuyEntries[0]->ItemId);
	ForgetRequest();
}

void UMmoShopViewModel::PickBuy(uint32 ItemId)
{
	bBuying = true;
	Selected = ItemId;
	ShownVersion = MAX_uint32;
}

void UMmoShopViewModel::PickSell(uint32 Slot)
{
	bBuying = false;
	Selected = Slot;
	ShownVersion = MAX_uint32;
}

void UMmoShopViewModel::Act()
{
	UMmoSession& Net = Session();
	if (Selected < 0 || IsWaiting())
	{
		return;
	}
	const MmoScreen::FShopChoice Choice = bBuying ? MmoScreen::ShopBuy(Net.Data(), Net.Inventory(), static_cast<uint32>(Selected))
		: MmoScreen::ShopSell(Net.Data(), Net.Inventory(), static_cast<uint32>(Selected));
	if (Choice.bAsk && Choice.Max > 0)
	{
		const uint32 Enchant = Net.Inventory().Slots().at(static_cast<uint32>(Selected)).enchant();
		TWeakObjectPtr<UMmoShopViewModel> Self(this);
		Flow().Confirm(MmoText::Format(&Net, TEXT("shop.sellQuestion"), { MmoItemText::Name(Net, *Choice.Item, Enchant).ToString(), Number(Choice.Price) }), [Self]
		{
			if (Self.IsValid())
			{
				Self->Send(1);
			}
		});
		return;
	}
	// 여럿을 고를 수 있으면(겹치는 아이템을 둘 이상 살 골드가 있거나, 둘 이상 겹친 칸) 수량 입력을 거친다.
	AskCount(MmoText::Get(&Net, bBuying ? TEXT("shop.buyCount") : TEXT("shop.sellCount")), Choice.Max, [this](uint32 Count) { Send(Count); }, Choice.Price);
}

void UMmoShopViewModel::Send(uint32 Count)
{
	Request([&](MmoWorld::FInventory& Bag) { return bBuying ? Bag.Buy(static_cast<uint32>(Selected), Count) : Bag.Sell(static_cast<uint32>(Selected), Count); });
}

void UMmoCraftViewModel::Start()
{
	Session().OnPacket.AddUObject(this, &UMmoCraftViewModel::HandlePacket);
}

void UMmoCraftViewModel::HandlePacket(const portfolio::mmo::Packet& Packet)
{
	if (Packet.body_case() == portfolio::mmo::Packet::kInventoryChanged)
	{
		for (const portfolio::mmo::Gain& Gain : Packet.inventory_changed().gains())
		{
			if (Gain.reason() == portfolio::mmo::GAIN_REASON_CRAFT)
			{
				// 그만두기를 누른 뒤에 끝난 것도 결과는 보인다.
				Remaining = FMath::Max(0, Remaining - 1);
				bNextDue = Remaining > 0;
				Shown.Reset();
				const portfolio::mmo::data::ItemsRow* Made = Session().Data().Item(Gain.item().item_id());
				if (Made)
				{
					Band->Show(MmoText::Format(&Session(), TEXT("craft.done"), { MmoText::Get(&Session(), Made->name_key()).ToString() }), UMmoItemSlotViewModel::GradeColor(Made->grade()));
				}
			}
		}
	}
	else if (Packet.body_case() == portfolio::mmo::Packet::kEnterWorldResult // 다시 접속하면 만들던 묶음은 끝났다.
		|| (Packet.body_case() == portfolio::mmo::Packet::kProgressCancelled && Packet.progress_cancelled().id() == Session().World().SelfId())
		|| (Packet.body_case() == portfolio::mmo::Packet::kRequestResult && IsWaitingFor(Packet.request_result().request_id())
			&& Packet.request_result().result() != portfolio::mmo::FAIL_REASON_NONE))
	{
		Remaining = 0;
		bNextDue = false;
		Shown.Reset();
	}
}

void UMmoCraftViewModel::RefreshView(UMmoSession& InSession)
{
	Band->Refresh(InSession);
	const MmoData::FGameData& Data = InSession.Data();
	if (Entries.IsEmpty())
	{
		for (int32 Index = 0; Index < Data.Recipes.rows_size(); ++Index)
		{
			const portfolio::mmo::data::ItemsRow* Item = Data.RecipeItem(Data.Recipes.rows(Index));
			UMmoItemSlotViewModel* Entry = NewObject<UMmoItemSlotViewModel>(this);
			Entry->ItemId = Item ? Item->id() : 0;
			Entry->SlotIndex = Index;
			Entries.Add(Entry);
		}
	}
	UI_SET(bActWaiting, IsWaiting());

	const MmoWorld::FEntity* Me = InSession.World().SelfEntity();
	const bool bBusy = Me && Me->Info.progress().kind() == portfolio::mmo::PROGRESS_KIND_CRAFT;
	const uint32 MyLevel = Me ? Me->Info.level() : 0;
	if (!Me)
	{
		Remaining = 0;
		bNextDue = false;
	}
	if (bNextDue && !bBusy && !IsWaiting())
	{
		Send();
	}
	const std::optional<double> Work = bBusy ? InSession.World().ProgressRatio(*Me, Data, FPlatformTime::Seconds()) : std::nullopt;
	UI_SET(WorkVisibility, Work ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	UI_SET(WorkPercent, Work ? static_cast<float>(*Work) : 0.0f);
	const TArray<uint32> Now = { InSession.Inventory().Version(), InSession.Strings().Version(), MyLevel, bBusy ? 1u : 0u, IsWaiting() ? 1u : 0u, static_cast<uint32>(Remaining) };
	if (Now == Shown)
	{
		return;
	}
	Shown = Now;
	const auto NameOf = [&](uint32 ItemId)
	{
		const portfolio::mmo::data::ItemsRow* Item = Data.Item(ItemId);
		return Item ? MmoText::Get(&InSession, Item->name_key()) : FText::GetEmpty();
	};

	// 목록: 줄은 그대로 두고 거른 결과의 구성이 달라졌을 때만 목록 위젯에 알린다.
	const std::vector<MmoScreen::FRecipeRow> Rows = MmoScreen::RecipeRows(Data, InSession.Inventory(), MyLevel, static_cast<MmoScreen::ERecipeTab>(Tab), bReadyOnly,
		bMineOnly && Me ? static_cast<uint32>(Me->Info.character_class()) : 0);
	// 갈래를 바꿔 고른 것이 목록에서 빠지면 새 목록의 것을 고른다. 재료가 떨어져 빠질 때는 그대로 둔다(다른 것을 이어서 만들지 않게).
	if (bPickFirst && !Rows.empty() && std::none_of(Rows.begin(), Rows.end(), [this](const MmoScreen::FRecipeRow& Row) { return Row.Index == Selected; }))
	{
		const auto Ready = std::find_if(Rows.begin(), Rows.end(), [](const MmoScreen::FRecipeRow& Row) { return Row.Times > 0; });
		Selected = (Ready != Rows.end() ? *Ready : Rows.front()).Index;
		UI_SET(Count, 1);
	}
	bPickFirst = false;
	TArray<TObjectPtr<UObject>> List;
	for (const MmoScreen::FRecipeRow& Row : Rows)
	{
		UMmoItemSlotViewModel* Entry = Entries[Row.Index];
		const uint32 Needed = Data.Recipes.rows(Row.Index).level();
		Entry->Refresh(InSession);
		Entry->SetPicked(Row.Index == Selected);
		Entry->SetDimmed(Row.Times == 0);
		Entry->SetRow(NameOf(Entry->ItemId), Row.Times > 0 ? MmoText::Format(&InSession, TEXT("craft.times"), { Number(Row.Times) })
			: MyLevel < Needed ? MmoText::Format(&InSession, TEXT("craft.level"), { FString::FromInt(Needed) }) : MmoText::Get(&InSession, TEXT("craft.short")),
			Row.Times > 0 ? EnoughColor : QuietColor);
		List.Add(Entry);
	}
	if (List != Recipes)
	{
		Recipes = List;
		UI_NOTIFY(Recipes);
	}
	UI_SET_TEXT(Empty, Rows.empty() ? MmoText::Get(&InSession, TEXT("craft.none")) : FText::GetEmpty());
	UI_SET_TEXT(Gold, MmoText::Format(&InSession, TEXT("inventory.gold"), { Number(InSession.Inventory().Gold()) }));
	UI_SET_TEXT(ActLabel, Remaining > 0 ? MmoText::Format(&InSession, TEXT("craft.stop"), { FString::FromInt(Remaining) }) : MmoText::Get(&InSession, TEXT("craft.make")));
	if (Selected < 0 || Selected >= Data.Recipes.rows_size())
	{
		UI_SET(bActAllowed, false);
		return;
	}

	const portfolio::mmo::data::RecipesRow& Recipe = Data.Recipes.rows(Selected);
	const MmoWorld::FCraftCheck Check = MmoWorld::CheckCraft(Recipe, InSession.Inventory(), Data, MyLevel);
	UI_SET(Count, FMath::Clamp(Count, 1, FMath::Max(1, QuantityMax(Check.bLevel ? Check.Times : 0))));
	const uint32 Batch = static_cast<uint32>(Count);
	const bool bItem = Recipe.kind() == portfolio::mmo::data::RECIPE_KIND_ITEM;
	if (const portfolio::mmo::data::ItemsRow* Made = Data.RecipeItem(Recipe))
	{
		// 만드는 장비의 등급은 정해져 있지 않아 일반 등급의 것을 보인다.
		const MmoScreen::FItemDetailView View = MmoScreen::DescribeItem(Data, InSession.Inventory(), Me, *Made);
		UI_SET(Picture, PictureOf(Made->id()));
		UI_SET_TEXT(Result, bItem && Recipe.count() > 1 ? MmoText::Format(&InSession, TEXT("craft.result"), { NameOf(Made->id()).ToString(), FString::FromInt(Recipe.count()) }) : NameOf(Made->id()));
		// 등급은 확률로 따로 보인다.
		TArray<FString> Facts = MmoItemText::Facts(InSession, View);
		Facts.RemoveAt(0);
		UI_SET_TEXT(Detail, FText::FromString(FString::Join(Facts, TEXT("  ·  "))));
		UI_SET_TEXT(Stats, View.bGear ? MmoItemText::Stats(InSession, View) : MmoItemText::Description(InSession, *Made));
	}
	TArray<FText> Chances;
	if (!bItem && Recipe.grade_chances_size() == 4)
	{
		static const TCHAR* const Names[] = { TEXT("grade.common"), TEXT("grade.uncommon"), TEXT("grade.rare"), TEXT("grade.epic") };
		for (int32 Index = 0; Index < 4; ++Index)
		{
			Chances.Add(MmoText::Format(&InSession, TEXT("craft.grade"), { MmoText::Get(&InSession, Names[Index]).ToString(), Percent(Recipe.grade_chances(Index)) }));
		}
	}
	Grades = Chances;
	UI_NOTIFY(Grades);

	// 재료: 정한 수량에 드는 만큼과 견주고, 모자라면 얻는 곳을 붙인다.
	TArray<TObjectPtr<UObject>> Cards;
	for (int32 Index = 0; Index < Recipe.materials_size(); ++Index)
	{
		if (!MaterialPool.IsValidIndex(Index))
		{
			MaterialPool.Add(NewObject<UMmoItemSlotViewModel>(this));
		}
		const uint32 Need = (Index < Recipe.material_counts_size() ? Recipe.material_counts(Index) : 0) * Batch;
		const bool bEnough = Check.Have[Index] >= Need;
		const FString Have = MmoText::Format(&InSession, TEXT("common.quantity"), { Number(Check.Have[Index]), Number(Need) }).ToString();
		const FString Source = bEnough ? FString() : MmoItemText::Source(InSession, Recipe.materials(Index)).ToString();
		MaterialPool[Index]->ItemId = Recipe.materials(Index);
		MaterialPool[Index]->Refresh(InSession);
		MaterialPool[Index]->SetRow(NameOf(Recipe.materials(Index)), FText::FromString(Source.IsEmpty() ? Have : Have + TEXT("  ·  ") + Source), bEnough ? EnoughColor : ShortColor);
		Cards.Add(MaterialPool[Index]);
	}
	if (Cards != Materials)
	{
		Materials = Cards;
		UI_NOTIFY(Materials);
	}
	UI_SET_TEXT(Cost, MmoText::Format(&InSession, TEXT("craft.cost"), { Number(static_cast<uint64>(Recipe.gold()) * Batch) }));
	UI_SET(CostColor, FSlateColor(Check.bGold ? FLinearColor::White : ShortColor));
	UI_SET_TEXT(Time, MmoText::Format(&InSession, TEXT("craft.time"), { FString::SanitizeFloat(Recipe.craft_ms() / 1000.0 * Batch, 0) }));
	const portfolio::mmo::FailReason Reason = Check.Reason();
	UI_SET_TEXT(Notice, bBusy || Check.CanCraft() ? FText::GetEmpty()
		: Reason == portfolio::mmo::FAIL_REASON_LEVEL_TOO_LOW ? MmoText::Format(&InSession, TEXT("craft.level"), { FString::FromInt(Recipe.level()) })
		: MmoText::Get(&InSession, UTF8_TO_TCHAR(MmoWorld::FailKey(Reason))));
	UI_SET(bActAllowed, Remaining > 0 || (Check.CanCraft() && !IsWaiting() && !bBusy));
}

UMmoCraftViewModel::UMmoCraftViewModel()
{
	Band = CreateDefaultSubobject<UMmoBandViewModel>(TEXT("Band"));
}

void UMmoCraftViewModel::Open()
{
	Selected = Remaining > 0 ? Making : -1;
	bPickFirst = Remaining == 0;
	Band->Hide();
	if (Remaining == 0)
	{
		ForgetRequest();
		UI_SET(Count, 1);
	}
	Shown.Reset();
}

void UMmoCraftViewModel::Pick(int32 Index)
{
	Selected = Index;
	UI_SET(Count, 1);
	Shown.Reset();
}

void UMmoCraftViewModel::PickTab(int32 InTab)
{
	UI_SET(Tab, InTab);
	bPickFirst = true;
	Shown.Reset();
}

void UMmoCraftViewModel::ToggleReady()
{
	UI_SET(bReadyOnly, !bReadyOnly);
	bPickFirst = true;
	Shown.Reset();
}

void UMmoCraftViewModel::ToggleMine()
{
	UI_SET(bMineOnly, !bMineOnly);
	bPickFirst = true;
	Shown.Reset();
}

int32 UMmoCraftViewModel::Times() const
{
	UMmoSession& Net = Session();
	const MmoWorld::FEntity* Me = Net.World().SelfEntity();
	return Selected < 0 || Selected >= Net.Data().Recipes.rows_size() ? 0
		: QuantityMax(MmoWorld::CheckCraft(Net.Data().Recipes.rows(Selected), Net.Inventory(), Net.Data(), Me ? Me->Info.level() : 0).Times);
}

void UMmoCraftViewModel::AddCount(int32 By)
{
	UI_SET(Count, FMath::Clamp(Count + By, 1, FMath::Max(1, Times())));
	Shown.Reset();
}

void UMmoCraftViewModel::MaxCount()
{
	UI_SET(Count, FMath::Max(1, Times()));
	Shown.Reset();
}

void UMmoCraftViewModel::Act()
{
	if (Remaining > 0)
	{
		// 이미 시작한 것은 끝까지 만들고 다음을 보내지 않는다.
		Remaining = 0;
		bNextDue = false;
		return;
	}
	if (Selected < 0 || Selected >= Session().Data().Recipes.rows_size() || IsWaiting())
	{
		return;
	}
	Making = Selected;
	Remaining = Count;
	Send();
}

void UMmoCraftViewModel::Send()
{
	bNextDue = false;
	Request([this](MmoWorld::FInventory& Bag) { return Bag.Craft(Session().Data().Recipes.rows(Making).id()); });
}

UMmoEnchantViewModel::UMmoEnchantViewModel()
{
	Band = CreateDefaultSubobject<UMmoBandViewModel>(TEXT("Band"));
}

MmoScreen::FEnchantChoice UMmoEnchantViewModel::Choose(UMmoSession& Net) const
{
	return MmoScreen::EnchantChoice(Net.Data(), Net.Inventory(), ScrollItemId,
		SelectedIndex >= 0 ? std::optional<MmoScreen::FEnchantTarget>({ static_cast<uint32_t>(SelectedIndex), bSelectedWorn }) : std::nullopt);
}

void UMmoEnchantViewModel::RefreshView(UMmoSession& InSession)
{
	Band->Refresh(InSession);
	const MmoWorld::FInventory& Inventory = InSession.Inventory();
	const double Now = FPlatformTime::Seconds();
	for (const portfolio::mmo::EnchantResult& Outcome : InSession.Inventory().TakeEnchantResults())
	{
		Band->Show(Outcome.success() ? MmoText::Format(&InSession, TEXT("enchant.success"), { FString::FromInt(Outcome.enchant()) })
			: MmoText::Get(&InSession, TEXT("enchant.failure")), Outcome.success() ? GoldColor : ShortColor, Outcome.success() ? FSlateNoResource() : Picture);
		PlayUi(Outcome.success() ? EMmoCue::UiEnchantSuccess : EMmoCue::UiEnchantFailure);
		bRunning = bRunning && Outcome.success() && Outcome.enchant() < Goal;
		RunningEnchant = Outcome.enchant();
		// 결과를 보고 멈출 틈을 둔다.
		NextAt = Now + 0.9;
		if (!Outcome.success())
		{
			SelectedIndex = -1;
			Goal = 0;
		}
		ShownVersion = MAX_uint32;
	}
	if (bRunning && !IsWaiting())
	{
		// 결과는 NextAt을 정한다. 기다림이 풀렸는데 NextAt이 0이면 결과 없이 답이 온 것, 곧 거절된 것이다.
		if (NextAt == 0.0)
		{
			bRunning = false;
		}
		else if (Now >= NextAt)
		{
			Send();
		}
	}
	if (Inventory.Version() == ShownVersion && InSession.Strings().Version() == ShownLanguage)
	{
		return;
	}
	ShownVersion = Inventory.Version();
	ShownLanguage = InSession.Strings().Version();

	// 대상 목록: 항목을 다시 쓰고, 대상의 수가 달라졌을 때만 목록 위젯에 알린다(칸의 내용은 항목이 스스로 알림).
	const std::vector<MmoScreen::FEnchantTarget> Gear = MmoScreen::EnchantTargets(InSession.Data(), Inventory);
	if (bPickFirst && SelectedIndex < 0 && !Gear.empty())
	{
		// 막 열었을 때만 첫 장비를 골라 둔다. 실패로 사라진 뒤에 저절로 고르면 다음 장비를 잘못 강화할 수 있다.
		SelectedIndex = static_cast<int32>(Gear[0].Index);
		bSelectedWorn = Gear[0].bWorn;
	}
	bPickFirst = false;
	for (int32 Index = 0; Index < static_cast<int32>(Gear.size()); ++Index)
	{
		if (!Pool.IsValidIndex(Index))
		{
			Pool.Add(NewObject<UMmoItemSlotViewModel>(this));
		}
		Pool[Index]->SlotIndex = static_cast<int32>(Gear[Index].Index);
		Pool[Index]->bEquipment = Gear[Index].bWorn;
		Pool[Index]->Refresh(InSession);
		Pool[Index]->SetPicked(Pool[Index]->SlotIndex == SelectedIndex && Gear[Index].bWorn == bSelectedWorn);
		Pool[Index]->SetTag(Gear[Index].bWorn ? MmoText::Get(&InSession, TEXT("enchant.worn")) : FText::GetEmpty());
	}
	if (Targets.Num() != static_cast<int32>(Gear.size()))
	{
		Targets.Reset();
		for (int32 Index = 0; Index < static_cast<int32>(Gear.size()); ++Index)
		{
			Targets.Add(Pool[Index]);
		}
		UI_NOTIFY(Targets);
	}

	const MmoScreen::FEnchantChoice Choice = Choose(InSession);
	const bool bPicked = Choice.bFound && Choice.Item;
	bool bStoppable = false;
	Goal = FMath::Clamp(Goal, Choice.Enchant + 1, FMath::Max(Choice.Enchant + 1, Choice.Enchant + Choice.Scrolls));
	UI_SET(Picture, PictureOf(bPicked ? Choice.Item->id() : 0));
	UI_SET(ScrollPicture, PictureOf(ScrollItemId));
	UI_SET_TEXT(Scrolls, FText::FromString(Number(Choice.Scrolls)));
	UI_SET(ScrollsColor, FSlateColor(Choice.Scrolls > 0 ? FLinearColor::White : ShortColor));
	UI_SET_TEXT(Name, bPicked ? MmoText::Get(&InSession, Choice.Item->name_key()) : MmoText::Get(&InSession, TEXT("enchant.pick")));
	UI_SET(Level, static_cast<int32>(Choice.Enchant));
	UI_SET(ChoiceVisibility, bPicked ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Hidden);
	if (bPicked)
	{
		UI_SET_TEXT(Step, Choice.Chance ? MmoText::Format(&InSession, TEXT("enchant.step"), { FString::FromInt(Choice.Enchant), FString::FromInt(Choice.Enchant + 1) })
			: FText::FromString(FString::Printf(TEXT("+%u"), Choice.Enchant)));
		FString Names, Values, Nexts;
		for (const MmoScreen::FItemStatLine& Line : Choice.Stats)
		{
			const TCHAR* Break = Names.IsEmpty() ? TEXT("") : TEXT("\n");
			Names += Break + MmoText::Format(&InSession, UTF8_TO_TCHAR(Line.Key), { FString() }).ToString().TrimStartAndEnd();
			Values += Break + FString::FromInt(Line.Value);
			Nexts += Break + (Line.Change > 0 ? FString::Printf(TEXT("›  %d"), Line.Value + Line.Change) : FString());
		}
		UI_SET_TEXT(StatNames, FText::FromString(Names));
		UI_SET_TEXT(StatsNow, FText::FromString(Values));
		UI_SET_TEXT(StatsNext, FText::FromString(Nexts));
		const bool bFar = Goal > Choice.Enchant + 1;
		const double Chain = MmoScreen::EnchantChain(InSession.Data(), Choice.Enchant, Goal);
		UI_SET_TEXT(Chance, !Choice.Chance ? MmoText::Get(&InSession, TEXT("enchant.max"))
			: bFar ? MmoText::Format(&InSession, TEXT("enchant.chain"), { Percent(*Choice.Chance), FString::FromInt(Goal), Percent(Chain) })
			: MmoText::Format(&InSession, TEXT("enchant.chance"), { Percent(*Choice.Chance) }));
		UI_SET_TEXT(Risk, Choice.Chance && Chain < 1.0 ? MmoText::Get(&InSession, TEXT("enchant.risk")) : FText::GetEmpty());
		UI_SET_TEXT(GoalText, Choice.Chance ? FText::FromString(FString::Printf(TEXT("+%u"), Goal)) : FText::GetEmpty());
		// 한 단계만 하는 동안에는 멈출 것이 없다.
		bStoppable = bRunning && (bFar || NextAt > 0.0);
		UI_SET_TEXT(GoLabel, bStoppable ? MmoText::Get(&InSession, TEXT("enchant.stop")) : Choice.Chance && Choice.Scrolls == 0 ? MmoText::Get(&InSession, TEXT("enchant.noScroll"))
			: bFar ? MmoText::Format(&InSession, TEXT("enchant.goTo"), { FString::FromInt(Goal) }) : MmoText::Get(&InSession, TEXT("enchant.go")));
	}
	else
	{
		UI_SET_TEXT(GoLabel, MmoText::Get(&InSession, TEXT("enchant.go")));
	}
	UI_SET(bGoAllowed, bStoppable || (Choice.bCanGo && !bRunning && !IsWaiting()));
}

void UMmoEnchantViewModel::Open(uint32 InScrollItemId)
{
	ScrollItemId = InScrollItemId;
	SelectedIndex = -1;
	bPickFirst = true;
	Goal = 0;
	ForgetRequest();
	Band->Hide();
	Stop();
}

void UMmoEnchantViewModel::OnSettled()
{
	ShownVersion = MAX_uint32;
}

void UMmoEnchantViewModel::Pick(const UMmoItemSlotViewModel& Entry)
{
	SelectedIndex = Entry.SlotIndex;
	bSelectedWorn = Entry.bEquipment;
	Goal = 0;
	Stop();
}

void UMmoEnchantViewModel::AddGoal(int32 By)
{
	const MmoScreen::FEnchantChoice Choice = Choose(Session());
	const uint32 Next = Goal + By;
	if (!bRunning && Next > Choice.Enchant && Next <= Choice.Enchant + Choice.Scrolls && Session().Data().Enchant(Next))
	{
		Goal = Next;
		ShownVersion = MAX_uint32;
	}
}

void UMmoEnchantViewModel::Stop()
{
	bRunning = false;
	ShownVersion = MAX_uint32;
}

void UMmoEnchantViewModel::Go()
{
	if (bRunning)
	{
		Stop();
		return;
	}
	UMmoSession& Net = Session();
	const MmoScreen::FEnchantChoice Choice = Choose(Net);
	if (!Choice.bCanGo || IsWaiting())
	{
		return;
	}
	RunningItem = Choice.Item->id();
	RunningEnchant = Choice.Enchant;
	const double Chain = MmoScreen::EnchantChain(Net.Data(), Choice.Enchant, Goal);
	if (Chain >= 1.0)
	{
		bRunning = true;
		Send();
		return;
	}
	// 깨질 수 있으면 시작할 때 한 번 묻는다.
	const FString Target = MmoText::Get(&Net, Choice.Item->name_key()).ToString();
	TWeakObjectPtr<UMmoEnchantViewModel> Self(this);
	Flow().Confirm(Goal > Choice.Enchant + 1 ? MmoText::Format(&Net, TEXT("enchant.questionGoal"), { Target, FString::FromInt(Goal), Percent(Chain) })
		: MmoText::Format(&Net, TEXT("enchant.question"), { Target }), [Self]
	{
		if (Self.IsValid())
		{
			Self->bRunning = true;
			Self->Send();
		}
	});
}

void UMmoEnchantViewModel::Send()
{
	UMmoSession& Net = Session();
	NextAt = 0.0;
	ShownVersion = MAX_uint32;
	const std::optional<uint32_t> Scroll = Net.Inventory().FirstSlotOf(ScrollItemId);
	const MmoScreen::FEnchantChoice Choice = Choose(Net);
	if (!Scroll || !Choice.bCanGo || Choice.Item->id() != RunningItem || Choice.Enchant != RunningEnchant)
	{
		bRunning = false;
		return;
	}
	Request([&](MmoWorld::FInventory& Bag)
	{
		return Bag.Enchant(bSelectedWorn ? portfolio::mmo::ITEM_PLACE_EQUIPMENT : portfolio::mmo::ITEM_PLACE_INVENTORY, static_cast<uint32>(SelectedIndex), *Scroll);
	});
}
