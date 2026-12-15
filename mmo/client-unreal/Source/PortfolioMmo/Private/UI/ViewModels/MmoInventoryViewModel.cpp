#include "UI/ViewModels/MmoInventoryViewModel.h"

#include "Net/MmoSession.h"
#include "UI/MmoText.h"
#include "UI/ViewModels/MmoItemSlotViewModel.h"

void UMmoInventoryViewModel::Refresh(UMmoSession& Session)
{
	if (Slots.IsEmpty())
	{
		const int32 Count = static_cast<int32>(Session.Data().Constants.inventory_slots());
		for (int32 Index = 0; Index < Count; ++Index)
		{
			UMmoItemSlotViewModel* Slot = NewObject<UMmoItemSlotViewModel>(this);
			Slot->SlotIndex = Index;
			Slots.Add(Slot);
		}
		for (int32 Index = 0; Index < 6; ++Index)
		{
			UMmoItemSlotViewModel* Slot = NewObject<UMmoItemSlotViewModel>(this);
			Slot->SlotIndex = Index;
			Slot->bEquipment = true;
			Worn.Add(Slot);
		}
	}
	if (Session.Inventory().Version() == ShownVersion && Session.Strings().Version() == ShownLanguage)
	{
		return;
	}
	ShownVersion = Session.Inventory().Version();
	ShownLanguage = Session.Strings().Version();
	for (UMmoItemSlotViewModel* Slot : Slots)
	{
		Slot->Refresh(Session);
	}
	for (UMmoItemSlotViewModel* Slot : Worn)
	{
		Slot->Refresh(Session);
	}
	MMO_SET_TEXT(GoldText, MmoText::Format(&Session, TEXT("inventory.gold"), { FText::AsNumber(static_cast<uint64>(Session.Inventory().Gold())).ToString() }));
}
