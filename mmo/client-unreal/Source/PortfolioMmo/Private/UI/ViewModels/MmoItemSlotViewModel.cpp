#include "UI/ViewModels/MmoItemSlotViewModel.h"

#include "Engine/Texture2D.h"
#include "Net/MmoSession.h"
#include "Screen/ItemViews.h"
#include "UI/MmoIcons.h"
#include "UI/MmoText.h"

FLinearColor UMmoItemSlotViewModel::GradeColor(int32 Grade)
{
	switch (Grade)
	{
	case portfolio::mmo::data::ITEM_GRADE_UNCOMMON:
		return FLinearColor(0.35f, 0.85f, 0.35f);
	case portfolio::mmo::data::ITEM_GRADE_RARE:
		return FLinearColor(0.35f, 0.6f, 1.0f);
	case portfolio::mmo::data::ITEM_GRADE_EPIC:
		return FLinearColor(0.75f, 0.4f, 1.0f);
	default:
		// 일반 등급은 어두운 청동 테두리(101).
		return FLinearColor(0.42f, 0.36f, 0.26f);
	}
}

void UMmoItemSlotViewModel::RefreshAll(const TArray<TObjectPtr<UMmoItemSlotViewModel>>& Slots, UMmoSession& Session)
{
	for (UMmoItemSlotViewModel* Slot : Slots)
	{
		Slot->Refresh(Session);
	}
}

void UMmoItemSlotViewModel::Refresh(UMmoSession& Session)
{
	uint32 Id = ItemId;
	uint32 Count = 0;
	if (Id == 0)
	{
		const MmoWorld::FInventory& Inventory = bStorage ? Session.Storage() : Session.Inventory();
		const std::map<uint32_t, portfolio::mmo::ItemSlot>& Place = bEquipment ? Inventory.Worn() : Inventory.Slots();
		const auto Found = Place.find(static_cast<uint32>(SlotIndex));
		if (Found != Place.end())
		{
			Id = Found->second.item_id();
			Count = Found->second.count();
		}
	}
	const MmoScreen::FItemSlotView View = MmoScreen::SlotView(Session.Data(), Id, Count);
	const uint32 Shown = View.Item ? View.Item->id() : 0;
	if (Shown == ShownItemId && View.Count == ShownCount && Session.Strings().Version() == ShownLanguage)
	{
		return;
	}
	ShownItemId = Shown;
	ShownCount = View.Count;
	ShownLanguage = Session.Strings().Version();

	UE_MVVM_SET_PROPERTY_VALUE(Grade, View.Item ? GradeColor(View.Item->grade()) : FLinearColor(0.115f, 0.078f, 0.045f));
	const UMmoIcons* Icons = LoadObject<UMmoIcons>(nullptr, UMmoIcons::Path);
	UTexture2D* Texture = View.Item && Icons ? Icons->Load(EMmoIconKind::Item, static_cast<int32>(Shown)) : nullptr;
	FSlateBrush Brush;
	Brush.SetResourceObject(Texture);
	UE_MVVM_SET_PROPERTY_VALUE(Icon, Brush);
	UE_MVVM_SET_PROPERTY_VALUE(IconVisibility, Texture ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	MMO_SET_TEXT(Letter, View.Item && !Texture
		? FText::FromString(MmoText::Get(&Session, UTF8_TO_TCHAR(View.Item->name_key().c_str())).ToString().Left(1)) : FText::GetEmpty());
	MMO_SET_TEXT(CountText, View.Count > 0 ? FText::AsNumber(View.Count) : FText::GetEmpty());
}
