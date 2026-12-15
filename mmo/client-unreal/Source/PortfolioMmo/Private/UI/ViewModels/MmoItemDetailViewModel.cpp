#include "UI/ViewModels/MmoItemDetailViewModel.h"

#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Net/MmoSession.h"
#include "Screen/ItemViews.h"
#include "UI/MmoText.h"
#include "UI/MmoUiManager.h"
#include "UI/ViewModels/MmoItemSlotViewModel.h"
#include "World/FailMessages.h"

namespace
{
	const TCHAR* GradeKey(int32 Grade)
	{
		switch (Grade)
		{
		case portfolio::mmo::data::ITEM_GRADE_UNCOMMON: return TEXT("grade.uncommon");
		case portfolio::mmo::data::ITEM_GRADE_RARE: return TEXT("grade.rare");
		case portfolio::mmo::data::ITEM_GRADE_EPIC: return TEXT("grade.epic");
		default: return TEXT("grade.common");
		}
	}

	ESlateVisibility Shown(bool bShown, ESlateVisibility Visible = ESlateVisibility::Visible)
	{
		return bShown ? Visible : ESlateVisibility::Collapsed;
	}
}

bool UMmoItemDetailViewModel::Show(UMmoSession& InSession, uint32 InSlotIndex, bool bInEquipment)
{
	const std::optional<MmoScreen::FItemDetailView> View = MmoScreen::ItemDetail(InSession.Data(), InSession.Inventory(), InSession.World().SelfEntity(), InSlotIndex, bInEquipment);
	if (!View)
	{
		return false;
	}
	bShown = true;
	SlotIndex = InSlotIndex;
	bEquipment = bInEquipment;
	ItemId = View->Item->id();
	PendingRequest = 0;
	Wait(EPending::None);
	ShownVersion = MAX_uint32;
	Refresh(InSession);
	return true;
}

void UMmoItemDetailViewModel::Refresh(UMmoSession& InSession)
{
	if (!bShown)
	{
		return;
	}
	if (PendingRequest != 0 && !InSession.Inventory().IsWaiting(PendingRequest))
	{
		PendingRequest = 0;
		Wait(EPending::None);
	}
	const MmoWorld::FEntity* Me = InSession.World().SelfEntity();
	const uint32 Level = Me ? Me->Info.level() : 0;
	if (InSession.Inventory().Version() == ShownVersion && InSession.Strings().Version() == ShownLanguage && Level == ShownLevel)
	{
		return;
	}
	ShownVersion = InSession.Inventory().Version();
	ShownLanguage = InSession.Strings().Version();
	ShownLevel = Level;

	const std::optional<MmoScreen::FItemDetailView> View = MmoScreen::ItemDetail(InSession.Data(), InSession.Inventory(), Me, SlotIndex, bEquipment);
	if (!View || View->Item->id() != ItemId)
	{
		// 칸이 비었거나 다른 아이템이 되었다.
		Close();
		return;
	}
	const portfolio::mmo::data::ItemsRow& Item = *View->Item;
	const auto Text = [&InSession](const FString& Key) { return MmoText::Get(&InSession, Key); };
	const auto Format = [&InSession](const TCHAR* Key, std::initializer_list<FString> Args) { return MmoText::Format(&InSession, Key, Args).ToString(); };

	MMO_SET_TEXT(Name, Text(UTF8_TO_TCHAR(Item.name_key().c_str())));
	UE_MVVM_SET_PROPERTY_VALUE(NameColor, FSlateColor(UMmoItemSlotViewModel::GradeColor(Item.grade())));
	FString Lines = Text(GradeKey(Item.grade())).ToString();
	if (View->Level)
	{
		Lines += TEXT("\n") + Format(TEXT("detail.level"), { FString::FromInt(*View->Level) });
	}
	if (View->Class)
	{
		Lines += TEXT("\n") + Format(TEXT("detail.class"), { Text(*View->Class == portfolio::mmo::CHARACTER_CLASS_MAGE ? TEXT("class.mage") : TEXT("class.knight")).ToString() });
	}
	Lines += TEXT("\n") + Format(TEXT("detail.sell"), { FString::FromInt(Item.sell_price()) });
	MMO_SET_TEXT(Info, FText::FromString(Lines));
	MMO_SET_TEXT(Description, Text(FString::Printf(TEXT("item.desc.%u"), Item.id())));

	UE_MVVM_SET_PROPERTY_VALUE(UseVisibility, Shown(View->bUsable));
	UE_MVVM_SET_PROPERTY_VALUE(QuickslotVisibility, Shown(View->bQuickslot));
	UE_MVVM_SET_PROPERTY_VALUE(DropVisibility, Shown(View->bDroppable));
	UE_MVVM_SET_PROPERTY_VALUE(EnchantVisibility, Shown(View->bEnchant));
	UE_MVVM_SET_PROPERTY_VALUE(EquipVisibility, Shown(View->bGear));

	FString StatLines;
	for (const MmoScreen::FItemStatLine& Line : View->Stats)
	{
		const FString Base = Format(UTF8_TO_TCHAR(Line.Key), { FString::FromInt(Line.Value) });
		StatLines += (StatLines.IsEmpty() ? TEXT("") : TEXT("\n")) + (View->bWorn ? Base : Format(TEXT("detail.compare"), { Base, FString::Printf(TEXT("%+d"), Line.Change) }));
	}
	MMO_SET_TEXT(Stats, FText::FromString(StatLines));
	UE_MVVM_SET_PROPERTY_VALUE(StatsVisibility, Shown(View->bGear, ESlateVisibility::HitTestInvisible));
	MMO_SET_TEXT(EquipLabel, Text(View->bWorn ? TEXT("detail.unequip") : TEXT("detail.equip")));
	const bool bCannotEquip = View->EquipFail != portfolio::mmo::FAIL_REASON_NONE;
	UE_MVVM_SET_PROPERTY_VALUE(bEquipAllowed, !bCannotEquip);
	MMO_SET_TEXT(Warning, bCannotEquip
		? MmoText::Format(&InSession, TEXT("detail.cannotEquip"), { Text(UTF8_TO_TCHAR(MmoWorld::FailKey(View->EquipFail))).ToString() }) : FText::GetEmpty());
	UE_MVVM_SET_PROPERTY_VALUE(WarningVisibility, Shown(bCannotEquip, ESlateVisibility::HitTestInvisible));
}

void UMmoItemDetailViewModel::Use()
{
	UMmoSession& Net = Session();
	// 펫이 있는 채로 다른 펫의 아이템을 쓰면 묻는다(96).
	const portfolio::mmo::data::ItemsRow* Item = Net.Data().Item(ItemId);
	const MmoWorld::FSelfState& Self = Net.World().SelfState();
	if (Item && Item->use() == portfolio::mmo::data::ITEM_USE_GET_PET && Self.PetId != 0 && Self.PetId != Item->use_value() && !bConfirmedPet)
	{
		const portfolio::mmo::data::PetsRow* Owned = Net.Data().Pet(Self.PetId);
		const portfolio::mmo::data::PetsRow* Next = Net.Data().Pet(Item->use_value());
		Ui().Confirm(MmoText::Format(&Net, TEXT("pet.replace"), {
			Owned ? MmoText::Get(&Net, UTF8_TO_TCHAR(Owned->name_key().c_str())).ToString() : FString(),
			Next ? MmoText::Get(&Net, UTF8_TO_TCHAR(Next->name_key().c_str())).ToString() : FString() }),
			[Self = TWeakObjectPtr<UMmoItemDetailViewModel>(this)]
			{
				if (Self.IsValid())
				{
					Self->bConfirmedPet = true;
					Self->Use();
					Self->bConfirmedPet = false;
				}
			});
		return;
	}
	Net.Send(Net.Inventory().UseItem(SlotIndex));
	Wait(EPending::Use);
}

void UMmoItemDetailViewModel::Drop()
{
	UMmoSession& Net = Session();
	const auto Found = Net.Inventory().Slots().find(SlotIndex);
	const portfolio::mmo::data::ItemsRow* Item = Net.Data().Item(ItemId);
	if (Found == Net.Inventory().Slots().end() || !Item)
	{
		return;
	}
	const uint32 Count = Found->second.count();
	const FText Question = MmoText::Format(&Net, TEXT("detail.dropQuestion"), { MmoText::Get(&Net, UTF8_TO_TCHAR(Item->name_key().c_str())).ToString() });
	TWeakObjectPtr<UMmoItemDetailViewModel> Self(this);
	Ui().Confirm(Question, [Self, Count]
	{
		if (!Self.IsValid())
		{
			return;
		}
		if (Count <= 1)
		{
			Self->SendDrop(1);
			return;
		}
		Self->Ui().Quantity(MmoText::Get(&Self->Session(), TEXT("detail.dropCount")), static_cast<int32>(Count), [Self](int32 Chosen)
		{
			if (Self.IsValid() && Chosen > 0)
			{
				Self->SendDrop(static_cast<uint32>(Chosen));
			}
		});
	});
}

void UMmoItemDetailViewModel::SendDrop(uint32 Count)
{
	UMmoSession& Net = Session();
	Net.Send(Net.Inventory().DropItem(SlotIndex, Count));
	Wait(EPending::Drop);
}

void UMmoItemDetailViewModel::Equip()
{
	UMmoSession& Net = Session();
	Net.Send(bEquipment ? Net.Inventory().Unequip(SlotIndex + 1) : Net.Inventory().Equip(SlotIndex));
	Wait(EPending::Equip);
}

void UMmoItemDetailViewModel::OpenEnchant()
{
	Ui().ShowEnchant(ItemId);
}

void UMmoItemDetailViewModel::SetQuickslot(int32 Index)
{
	Session().Send(MmoWorld::FSkillBook::SetQuickslot(Index, portfolio::mmo::QUICKSLOT_KIND_ITEM, ItemId));
}

void UMmoItemDetailViewModel::Close()
{
	bShown = false;
	Ui().Close(MmoScreen::EScreen::ItemDetail);
}

void UMmoItemDetailViewModel::Wait(EPending Kind)
{
	if (Kind != EPending::None)
	{
		PendingRequest = Session().Inventory().RequestId();
	}
	UE_MVVM_SET_PROPERTY_VALUE(bUseWaiting, Kind == EPending::Use);
	UE_MVVM_SET_PROPERTY_VALUE(bDropWaiting, Kind == EPending::Drop);
	UE_MVVM_SET_PROPERTY_VALUE(bEquipWaiting, Kind == EPending::Equip);
}
