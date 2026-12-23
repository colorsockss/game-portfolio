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
		return FLinearColor(0.58f, 0.56f, 0.52f);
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
	uint32 Enchant = 0;
	if (Id == 0)
	{
		const MmoWorld::FInventory& Inventory = bStorage ? Session.Storage() : Session.Inventory();
		const std::map<uint32_t, portfolio::mmo::ItemSlot>& Place = bEquipment ? Inventory.Worn() : Inventory.Slots();
		const auto Found = Place.find(static_cast<uint32>(SlotIndex));
		if (Found != Place.end())
		{
			Id = Found->second.item_id();
			Count = Found->second.count();
			Enchant = Found->second.enchant();
		}
	}
	const MmoScreen::FItemSlotView View = MmoScreen::SlotView(Session.Data(), Id, Count, Enchant);
	const uint32 Shown = View.Item ? View.Item->id() : 0;
	if (Shown == ShownItemId && View.Count == ShownCount && View.Enchant == ShownEnchant && Session.Strings().Version() == ShownLanguage)
	{
		return;
	}
	ShownItemId = Shown;
	ShownCount = View.Count;
	ShownEnchant = View.Enchant;
	ShownLanguage = Session.Strings().Version();

	// 일반 등급과 빈 칸은 색 없이 어두운 칸이라, 고급 이상만 색으로 눈에 띈다.
	MMO_SET(Grade, !View.Item ? FLinearColor(0.055f, 0.057f, 0.065f)
		: View.Item->grade() == portfolio::mmo::data::ITEM_GRADE_COMMON ? FLinearColor(0.25f, 0.25f, 0.265f) : GradeColor(View.Item->grade()));
	const UMmoIcons* Icons = LoadObject<UMmoIcons>(nullptr, UMmoIcons::Path);
	UTexture2D* Texture = View.Item && Icons ? Icons->Load(EMmoIconKind::Item, static_cast<int32>(Shown)) : nullptr;
	FSlateBrush Brush;
	Brush.SetResourceObject(Texture);
	MMO_SET(Icon, Brush);
	MMO_SET(IconVisibility, Texture ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	MMO_SET_TEXT(Letter, View.Item && !Texture
		? FText::FromString(MmoText::Get(&Session, UTF8_TO_TCHAR(View.Item->name_key().c_str())).ToString().Left(1)) : FText::GetEmpty());
	MMO_SET_TEXT(CountText, View.Count > 0 ? FText::AsNumber(View.Count) : FText::GetEmpty());
	MMO_SET_TEXT(EnchantText, View.Enchant > 0 ? FText::FromString(FString::Printf(TEXT("+%u"), View.Enchant)) : FText::GetEmpty());
	UTexture2D* Taught = View.SkillId != 0 && Icons ? Icons->Load(EMmoIconKind::Skill, static_cast<int32>(View.SkillId)) : nullptr;
	Brush.SetResourceObject(Taught);
	MMO_SET(Badge, Brush);
	MMO_SET(BadgeVisibility, Taught ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}

void UMmoItemSlotViewModel::SetPicked(bool bPicked)
{
	MMO_SET(PickedVisibility, bPicked ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}

void UMmoItemSlotViewModel::SetDimmed(bool bDimmed)
{
	MMO_SET(Opacity, bDimmed ? 0.4f : 1.0f);
}

void UMmoItemSlotViewModel::SetRow(const FText& InName, const FText& InNote, const FLinearColor& InNoteColor)
{
	MMO_SET_TEXT(Name, InName);
	MMO_SET_TEXT(Note, InNote);
	MMO_SET(NoteColor, FSlateColor(InNoteColor));
}

void UMmoItemSlotViewModel::SetTag(const FText& InTag)
{
	MMO_SET_TEXT(Tag, InTag);
}
