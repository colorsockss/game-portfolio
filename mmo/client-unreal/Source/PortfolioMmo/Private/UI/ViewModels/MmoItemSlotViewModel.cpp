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

FLinearColor UMmoItemSlotViewModel::GradeFill(int32 Grade)
{
	switch (Grade)
	{
	case portfolio::mmo::data::ITEM_GRADE_COMMON:
		return FLinearColor(0.21f, 0.21f, 0.225f);
	case portfolio::mmo::data::ITEM_GRADE_UNCOMMON:
		return FLinearColor(0.08f, 0.52f, 0.14f);
	case portfolio::mmo::data::ITEM_GRADE_RARE:
		return FLinearColor(0.05f, 0.29f, 1.0f);
	case portfolio::mmo::data::ITEM_GRADE_EPIC:
		return FLinearColor(0.46f, 0.10f, 0.96f);
	default:
		return FLinearColor(0.045f, 0.047f, 0.054f);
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
	uint32 Count = Id != 0 ? Amount : 0;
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
	UI_SET(Grade, GradeFill(View.Item ? static_cast<int32>(View.Item->grade()) : -1));
	const UMmoIcons* Icons = LoadObject<UMmoIcons>(nullptr, UMmoIcons::Path);
	UTexture2D* Texture = View.Item && Icons ? Icons->Load(EMmoIconKind::Item, static_cast<int32>(Shown)) : nullptr;
	FSlateBrush Brush;
	if (!View.Item && bEquipment && Icons)
	{
		// 빈 장비 칸은 그 부위에 처음 입는 장비를 흐리게 보여 어디에 무엇을 입는지 알린다.
		const MmoWorld::FEntity* Me = Session.World().SelfEntity();
		for (const portfolio::mmo::data::ItemsRow& Item : Session.Data().Items.rows())
		{
			if (static_cast<int32>(Item.slot()) == SlotIndex + 1 && (!Item.has_class_() || (Me && Item.class_() == static_cast<uint32>(Me->Info.character_class()))))
			{
				Texture = Icons->Load(EMmoIconKind::Item, static_cast<int32>(Item.id()));
				Brush.TintColor = FLinearColor(.62f, .64f, .70f, .34f);
				break;
			}
		}
	}
	Brush.SetResourceObject(Texture);
	UI_SET(Icon, Brush);
	UI_SET(IconVisibility, Texture ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	UI_SET_TEXT(Letter, View.Item && !Texture
		? FText::FromString(MmoText::Get(&Session, View.Item->name_key()).ToString().Left(1)) : FText::GetEmpty());
	UI_SET_TEXT(CountText, View.Count > 0 ? FText::AsNumber(View.Count) : FText::GetEmpty());
	UI_SET_TEXT(EnchantText, View.Enchant > 0 ? FText::FromString(FString::Printf(TEXT("+%u"), View.Enchant)) : FText::GetEmpty());
	UTexture2D* Taught = View.SkillId != 0 && Icons ? Icons->Load(EMmoIconKind::Skill, static_cast<int32>(View.SkillId)) : nullptr;
	Brush.SetResourceObject(Taught);
	UI_SET(Badge, Brush);
	UI_SET(BadgeVisibility, Taught ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}

void UMmoItemSlotViewModel::SetPicked(bool bPicked)
{
	UI_SET(PickedVisibility, bPicked ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}

void UMmoItemSlotViewModel::SetDimmed(bool bDimmed)
{
	UI_SET(Opacity, bDimmed ? 0.4f : 1.0f);
}

void UMmoItemSlotViewModel::SetRow(const FText& InName, const FText& InNote, const FLinearColor& InNoteColor)
{
	UI_SET_TEXT(Name, InName);
	UI_SET_TEXT(Note, InNote);
	UI_SET(NoteColor, FSlateColor(InNoteColor));
}

void UMmoItemSlotViewModel::SetTag(const FText& InTag)
{
	UI_SET_TEXT(Tag, InTag);
}
