#include "UI/ViewModels/MmoTradeViewModels.h"

#include "Game/MmoCues.h"
#include "Net/MmoSession.h"
#include "Screen/TradeViews.h"
#include "UI/MmoIcons.h"
#include "UI/MmoText.h"
#include "UI/MmoUiManager.h"
#include "UI/ViewModels/MmoItemSlotViewModel.h"
#include "World/Crafting.h"

namespace
{
	/** 모자란 줄의 색. */
	const FLinearColor ShortColor(1.0f, 0.4f, 0.35f);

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

void UMmoLineViewModel::Show(const FText& InText, bool bGood)
{
	MMO_SET_TEXT(Text, InText);
	MMO_SET(Color, FSlateColor(bGood ? FLinearColor::White : ShortColor));
	MMO_SET(Visibility, ESlateVisibility::HitTestInvisible);
}

void UMmoLineViewModel::Hide()
{
	MMO_SET(Visibility, ESlateVisibility::Collapsed);
}

void UMmoStorageViewModel::Refresh(UMmoSession& InSession)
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
	if (PendingRequest != 0 && !InSession.Inventory().IsWaiting(PendingRequest))
	{
		PendingRequest = 0;
	}
	if (InSession.Storage().Version() != ShownVersion)
	{
		ShownVersion = InSession.Storage().Version();
		UMmoItemSlotViewModel::RefreshAll(Slots, InSession);
	}
}

void UMmoStorageViewModel::Open()
{
	PendingRequest = 0;
}

void UMmoStorageViewModel::Move(bool bWithdraw, uint32 Slot)
{
	UMmoSession& Net = Session();
	const auto& Place = bWithdraw ? Net.Storage().Slots() : Net.Inventory().Slots();
	const auto Found = Place.find(Slot);
	if (Found == Place.end() || PendingRequest != 0)
	{
		return;
	}
	TWeakObjectPtr<UMmoStorageViewModel> Self(this);
	const auto Send = [Self, bWithdraw, Slot](int32 Chosen)
	{
		if (Self.IsValid() && Chosen > 0)
		{
			UMmoSession& Session = Self->Session();
			Session.Send(bWithdraw ? Session.Inventory().Withdraw(Slot, static_cast<uint32>(Chosen)) : Session.Inventory().Deposit(Slot, static_cast<uint32>(Chosen)));
			Self->PendingRequest = Session.Inventory().RequestId();
		}
	};
	// 둘 이상 겹친 칸은 수량을 묻는다.
	if (Found->second.count() <= 1)
	{
		Send(1);
		return;
	}
	Ui().Quantity(MmoText::Get(&Net, bWithdraw ? TEXT("storage.withdrawCount") : TEXT("storage.depositCount")), QuantityMax(Found->second.count()), Send);
}

void UMmoShopViewModel::Refresh(UMmoSession& InSession)
{
	if (BuyEntries.IsEmpty())
	{
		for (const portfolio::mmo::data::ShopsRow& Row : InSession.Data().Shops.rows())
		{
			UMmoItemSlotViewModel* Entry = NewObject<UMmoItemSlotViewModel>(this);
			Entry->ItemId = Row.item_id();
			BuyEntries.Add(Entry);
		}
	}
	if (PendingRequest != 0 && !InSession.Inventory().IsWaiting(PendingRequest))
	{
		PendingRequest = 0;
	}
	MMO_SET(bActWaiting, PendingRequest != 0);
	if (InSession.Inventory().Version() == ShownVersion && InSession.Strings().Version() == ShownLanguage)
	{
		return;
	}
	ShownVersion = InSession.Inventory().Version();
	ShownLanguage = InSession.Strings().Version();
	UMmoItemSlotViewModel::RefreshAll(BuyEntries, InSession);
	MMO_SET_TEXT(Gold, MmoText::Format(&InSession, TEXT("shop.gold"), { Number(InSession.Inventory().Gold()) }));

	const MmoScreen::FShopChoice Choice = Selected < 0 ? MmoScreen::FShopChoice()
		: bBuying ? MmoScreen::ShopBuy(InSession.Data(), InSession.Inventory(), static_cast<uint32>(Selected))
		: MmoScreen::ShopSell(InSession.Data(), InSession.Inventory(), static_cast<uint32>(Selected));
	MMO_SET_TEXT(Info, Choice.Item
		? MmoText::Format(&InSession, bBuying ? TEXT("shop.price") : TEXT("shop.sellPrice"), { Named(InSession, Choice.Item->name_key()).ToString(), Number(Choice.Price) })
		: MmoText::Get(&InSession, bBuying ? TEXT("shop.pickBuy") : TEXT("shop.pickSell")));
	MMO_SET_TEXT(ActLabel, MmoText::Get(&InSession, bBuying ? TEXT("shop.buy") : TEXT("shop.sell")));
	MMO_SET(bActAllowed, Choice.Max > 0);
}

void UMmoShopViewModel::Open()
{
	bBuying = true;
	Selected = BuyEntries.IsEmpty() ? -1 : static_cast<int64>(BuyEntries[0]->ItemId);
	PendingRequest = 0;
	ShownVersion = MAX_uint32;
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
	if (Selected < 0 || PendingRequest != 0)
	{
		return;
	}
	const uint32 Max = (bBuying ? MmoScreen::ShopBuy(Net.Data(), Net.Inventory(), static_cast<uint32>(Selected))
		: MmoScreen::ShopSell(Net.Data(), Net.Inventory(), static_cast<uint32>(Selected))).Max;
	if (Max <= 1)
	{
		Send(Max);
		return;
	}
	// 여럿을 고를 수 있으면(겹치는 아이템을 둘 이상 살 골드가 있거나, 둘 이상 겹친 칸) 수량 입력을 거친다.
	TWeakObjectPtr<UMmoShopViewModel> Self(this);
	Ui().Quantity(MmoText::Get(&Net, bBuying ? TEXT("shop.buyCount") : TEXT("shop.sellCount")), QuantityMax(Max), [Self](int32 Chosen)
	{
		if (Self.IsValid() && Chosen > 0)
		{
			Self->Send(static_cast<uint32>(Chosen));
		}
	});
}

void UMmoShopViewModel::Send(uint32 Count)
{
	if (Count == 0)
	{
		return;
	}
	UMmoSession& Net = Session();
	Net.Send(bBuying ? Net.Inventory().Buy(static_cast<uint32>(Selected), Count) : Net.Inventory().Sell(static_cast<uint32>(Selected), Count));
	PendingRequest = Net.Inventory().RequestId();
}

void UMmoCraftViewModel::Refresh(UMmoSession& InSession)
{
	const MmoData::FGameData& Data = InSession.Data();
	if (Lines.IsEmpty())
	{
		for (int32 Index = 0; Index < Data.Recipes.rows_size(); ++Index)
		{
			const portfolio::mmo::data::ItemsRow* Item = Data.RecipeItem(Data.Recipes.rows(Index));
			UMmoItemSlotViewModel* Entry = NewObject<UMmoItemSlotViewModel>(this);
			Entry->ItemId = Item ? Item->id() : 0;
			Entry->SlotIndex = Index;
			Entries.Add(Entry);
		}
		for (int32 Index = 0; Index < LineCount; ++Index)
		{
			Lines.Add(NewObject<UMmoLineViewModel>(this));
		}
	}
	if (PendingRequest != 0 && !InSession.Inventory().IsWaiting(PendingRequest))
	{
		PendingRequest = 0;
	}
	MMO_SET(bActWaiting, PendingRequest != 0);

	const MmoWorld::FEntity* Me = InSession.World().SelfEntity();
	const bool bBusy = Me && Me->Info.progress().kind() == portfolio::mmo::PROGRESS_KIND_CRAFT;
	const uint32 MyLevel = Me ? Me->Info.level() : 0;
	const TArray<uint32> Now = { InSession.Inventory().Version(), InSession.Strings().Version(), MyLevel, bBusy ? 1u : 0u, PendingRequest };
	if (Now == Shown)
	{
		return;
	}
	Shown = Now;
	UMmoItemSlotViewModel::RefreshAll(Entries, InSession);
	for (UMmoLineViewModel* Line : Lines)
	{
		Line->Hide();
	}
	if (Selected < 0 || Selected >= Data.Recipes.rows_size())
	{
		MMO_SET_TEXT(Result, MmoText::Get(&InSession, TEXT("craft.pick")));
		MMO_SET(Picture, PictureOf(0));
		MMO_SET(bActAllowed, false);
		return;
	}

	const portfolio::mmo::data::RecipesRow& Recipe = Data.Recipes.rows(Selected);
	const MmoWorld::FCraftCheck Check = MmoWorld::CheckCraft(Recipe, InSession.Inventory(), Data, MyLevel);
	const auto NameOf = [&](uint32 ItemId)
	{
		const portfolio::mmo::data::ItemsRow* Item = Data.Item(ItemId);
		return Item ? Named(InSession, Item->name_key()).ToString() : FString();
	};
	const portfolio::mmo::data::ItemsRow* Made = Data.RecipeItem(Recipe);
	MMO_SET(Picture, PictureOf(Made ? Made->id() : 0));
	MMO_SET_TEXT(Result, MmoText::Format(&InSession, TEXT("craft.result"), { Made ? NameOf(Made->id()) : FString(),
		FString::FromInt(Recipe.kind() == portfolio::mmo::data::RECIPE_KIND_ITEM ? Recipe.count() : 1) }));
	Lines[Level]->Show(MmoText::Format(&InSession, TEXT("craft.level"), { FString::FromInt(Recipe.level()) }), Check.bLevel);
	for (int32 Index = 0; Index < FMath::Min(Recipe.materials_size(), 3); ++Index)
	{
		Lines[Material0 + Index]->Show(MmoText::Format(&InSession, TEXT("craft.material"), { NameOf(Recipe.materials(Index)), FString::FromInt(Check.Have[Index]),
			FString::FromInt(Index < Recipe.material_counts_size() ? Recipe.material_counts(Index) : 0) }), Check.Materials[Index]);
	}
	Lines[GoldLine]->Show(MmoText::Format(&InSession, TEXT("craft.gold"), { Number(InSession.Inventory().Gold()), Number(Recipe.gold()) }), Check.bGold);
	if (Recipe.kind() == portfolio::mmo::data::RECIPE_KIND_EQUIPMENT && Recipe.grade_chances_size() == 4)
	{
		TArray<FString> Percents;
		for (const double Chance : Recipe.grade_chances())
		{
			Percents.Add(FString::SanitizeFloat(FMath::RoundToDouble(Chance * 1000.0) / 10.0, 0));
		}
		Lines[Grades]->Show(MmoText::Format(&InSession, TEXT("craft.grades"), { Percents[0], Percents[1], Percents[2], Percents[3] }));
	}
	if (!Check.bRoom)
	{
		Lines[Room]->Show(MmoText::Get(&InSession, TEXT("craft.noRoom")), false);
	}
	MMO_SET(bActAllowed, Check.CanCraft() && PendingRequest == 0 && !bBusy);
}

void UMmoCraftViewModel::Open()
{
	Selected = -1;
	PendingRequest = 0;
	Shown.Reset();
}

void UMmoCraftViewModel::Pick(int32 Index)
{
	Selected = Index;
	Shown.Reset();
}

void UMmoCraftViewModel::Act()
{
	UMmoSession& Net = Session();
	if (Selected < 0 || Selected >= Net.Data().Recipes.rows_size() || PendingRequest != 0)
	{
		return;
	}
	Net.Send(Net.Inventory().Craft(Net.Data().Recipes.rows(Selected).id()));
	PendingRequest = Net.Inventory().RequestId();
}

void UMmoEnchantViewModel::Refresh(UMmoSession& InSession)
{
	const MmoWorld::FInventory& Inventory = InSession.Inventory();
	for (const portfolio::mmo::EnchantResult& Outcome : InSession.Inventory().TakeEnchantResults())
	{
		MMO_SET_TEXT(Result, Outcome.success() ? MmoText::Format(&InSession, TEXT("enchant.success"), { FString::FromInt(Outcome.enchant()) })
			: MmoText::Get(&InSession, TEXT("enchant.failure")));
		PlayUi(Outcome.success() ? EMmoCue::UiEnchantSuccess : EMmoCue::UiEnchantFailure);
		if (!Outcome.success())
		{
			SelectedIndex = -1;
		}
		ShownVersion = MAX_uint32;
	}
	if (PendingRequest != 0 && !Inventory.IsWaiting(PendingRequest))
	{
		PendingRequest = 0;
		ShownVersion = MAX_uint32;
	}
	if (Inventory.Version() == ShownVersion && InSession.Strings().Version() == ShownLanguage)
	{
		return;
	}
	ShownVersion = Inventory.Version();
	ShownLanguage = InSession.Strings().Version();

	// 대상 목록: 항목을 다시 쓰고, 대상의 수가 달라졌을 때만 목록 위젯에 알린다(칸의 내용은 항목이 스스로 알림).
	const std::vector<MmoScreen::FEnchantTarget> Gear = MmoScreen::EnchantTargets(InSession.Data(), Inventory);
	for (int32 Index = 0; Index < static_cast<int32>(Gear.size()); ++Index)
	{
		if (!Pool.IsValidIndex(Index))
		{
			Pool.Add(NewObject<UMmoItemSlotViewModel>(this));
		}
		Pool[Index]->SlotIndex = static_cast<int32>(Gear[Index].Index);
		Pool[Index]->bEquipment = Gear[Index].bWorn;
		Pool[Index]->Refresh(InSession);
	}
	if (Targets.Num() != static_cast<int32>(Gear.size()))
	{
		Targets.Reset();
		for (int32 Index = 0; Index < static_cast<int32>(Gear.size()); ++Index)
		{
			Targets.Add(Pool[Index]);
		}
		MMO_NOTIFY(Targets);
	}

	const MmoScreen::FEnchantChoice Choice = MmoScreen::EnchantChoice(InSession.Data(), Inventory, ScrollItemId,
		SelectedIndex >= 0 ? std::optional<MmoScreen::FEnchantTarget>({ static_cast<uint32_t>(SelectedIndex), bSelectedWorn }) : std::nullopt);
	MMO_SET(Picture, PictureOf(Choice.bFound && Choice.Item ? Choice.Item->id() : ScrollItemId));
	FString Text = MmoText::Format(&InSession, TEXT("enchant.scrolls"), { FString::FromInt(Choice.Scrolls) }).ToString();
	if (!Choice.bFound)
	{
		Text += TEXT("\n") + MmoText::Get(&InSession, TEXT("enchant.pick")).ToString();
	}
	else
	{
		Text += TEXT("\n") + (Choice.Item ? Named(InSession, Choice.Item->name_key()).ToString() : FString()) + FString::Printf(TEXT(" +%u"), Choice.Enchant);
		Text += TEXT("\n") + (Choice.Chance
			? MmoText::Format(&InSession, TEXT("enchant.next"), { FString::FromInt(Choice.Enchant), FString::FromInt(Choice.Enchant + 1), FString::FromInt(FMath::RoundToInt(*Choice.Chance * 100.0)) })
			: MmoText::Get(&InSession, TEXT("enchant.max"))).ToString();
		if (Choice.bRisky)
		{
			Text += TEXT("\n") + MmoText::Get(&InSession, TEXT("enchant.risk")).ToString();
		}
	}
	MMO_SET_TEXT(Info, FText::FromString(Text));
	MMO_SET(bGoAllowed, Choice.bCanGo && PendingRequest == 0);
}

void UMmoEnchantViewModel::Open(uint32 InScrollItemId)
{
	ScrollItemId = InScrollItemId;
	SelectedIndex = -1;
	PendingRequest = 0;
	MMO_SET_TEXT(Result, FText::GetEmpty());
	ShownVersion = MAX_uint32;
}

void UMmoEnchantViewModel::Pick(const UMmoItemSlotViewModel& Entry)
{
	SelectedIndex = Entry.SlotIndex;
	bSelectedWorn = Entry.bEquipment;
	MMO_SET_TEXT(Result, FText::GetEmpty());
	ShownVersion = MAX_uint32;
}

void UMmoEnchantViewModel::Go()
{
	UMmoSession& Net = Session();
	const MmoScreen::FEnchantChoice Choice = MmoScreen::EnchantChoice(Net.Data(), Net.Inventory(), ScrollItemId,
		SelectedIndex >= 0 ? std::optional<MmoScreen::FEnchantTarget>({ static_cast<uint32_t>(SelectedIndex), bSelectedWorn }) : std::nullopt);
	if (!Choice.bFound || PendingRequest != 0)
	{
		return;
	}
	if (!Choice.bRisky)
	{
		Send();
		return;
	}
	// 깨질 수 있는 단계는 확인 팝업을 거친다.
	TWeakObjectPtr<UMmoEnchantViewModel> Self(this);
	Ui().Confirm(MmoText::Format(&Net, TEXT("enchant.question"), { Choice.Item ? Named(Net, Choice.Item->name_key()).ToString() : FString() }), [Self]
	{
		if (Self.IsValid())
		{
			Self->Send();
		}
	});
}

void UMmoEnchantViewModel::Send()
{
	UMmoSession& Net = Session();
	const std::optional<uint32_t> Scroll = Net.Inventory().FirstSlotOf(ScrollItemId);
	if (!Scroll || SelectedIndex < 0)
	{
		return;
	}
	Net.Send(Net.Inventory().Enchant(bSelectedWorn ? portfolio::mmo::ITEM_PLACE_EQUIPMENT : portfolio::mmo::ITEM_PLACE_INVENTORY, static_cast<uint32>(SelectedIndex), *Scroll));
	PendingRequest = Net.Inventory().RequestId();
	ShownVersion = MAX_uint32;
}
