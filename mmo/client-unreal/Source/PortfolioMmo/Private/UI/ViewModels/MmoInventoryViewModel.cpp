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
		// 캐릭터 창은 칸 옆에 이름과 부위를 쓴다. 빈 칸은 부위만 보인다.
		const FText Part = MmoText::Get(&Session, FString::Printf(TEXT("equipSlot.%d"), Slot->SlotIndex + 1));
		const portfolio::mmo::data::ItemsRow* Item = Session.Data().Item(Slot->ShownItem());
		Slot->SetRow(Item ? MmoText::Get(&Session, Item->name_key()) : Part, Item ? Part : MmoText::Get(&Session, TEXT("select.emptySlot")),
			Item ? UMmoItemSlotViewModel::GradeColor(static_cast<int32>(Item->grade())) : FLinearColor(.40f, .41f, .44f));
	}
	UI_SET_TEXT(GoldText, MmoText::Format(&Session, TEXT("inventory.gold"), { FText::AsNumber(static_cast<uint64>(Session.Inventory().Gold())).ToString() }));
}
