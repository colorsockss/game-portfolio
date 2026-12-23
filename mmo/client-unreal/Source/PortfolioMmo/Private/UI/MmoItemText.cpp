#include "UI/MmoItemText.h"

#include "Net/MmoSession.h"
#include "UI/MmoText.h"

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
}

FText MmoItemText::Name(const UMmoSession& Session, const portfolio::mmo::data::ItemsRow& Item, uint32 Enchant)
{
	const FText Plain = MmoText::Get(&Session, UTF8_TO_TCHAR(Item.name_key().c_str()));
	// 줄이 바뀌어도 강화 수치만 아랫줄에 남지 않게 이름의 끝 낱말에 붙인다.
	return Enchant > 0 ? FText::FromString(MmoText::Format(&Session, TEXT("detail.enchanted"), { Plain.ToString(), FString::FromInt(Enchant) }).ToString().Replace(TEXT(" +"), TEXT("\u00A0+"))) : Plain;
}

TArray<FString> MmoItemText::Facts(const UMmoSession& Session, const MmoScreen::FItemDetailView& View)
{
	TArray<FString> Lines = { MmoText::Get(&Session, GradeKey(View.Item->grade())).ToString() };
	if (View.Level)
	{
		Lines.Add(MmoText::Format(&Session, TEXT("detail.level"), { FString::FromInt(*View.Level) }).ToString());
	}
	if (View.Class)
	{
		Lines.Add(MmoText::Format(&Session, TEXT("detail.class"), { MmoText::Get(&Session, MmoText::ClassKey(*View.Class)).ToString() }).ToString());
	}
	return Lines;
}

FText MmoItemText::Stats(const UMmoSession& Session, const MmoScreen::FItemDetailView& View)
{
	TArray<FString> Lines;
	for (const MmoScreen::FItemStatLine& Line : View.Stats)
	{
		const FString Base = MmoText::Format(&Session, UTF8_TO_TCHAR(Line.Key), { FString::FromInt(Line.Value) }).ToString();
		Lines.Add(!View.bCompared ? Base : MmoText::Format(&Session, TEXT("detail.compare"), { Base, FString::Printf(TEXT("%+d"), Line.Change) }).ToString());
	}
	return FText::FromString(FString::Join(Lines, TEXT("\n")));
}

FText MmoItemText::Source(const UMmoSession& Session, uint32 ItemId)
{
	const MmoScreen::FItemSource From = MmoScreen::ItemSource(Session.Data(), ItemId);
	const auto NameOf = [&Session](const std::string& Key) { return MmoText::Get(&Session, UTF8_TO_TCHAR(Key.c_str())).ToString(); };
	return From.Node ? MmoText::Format(&Session, TEXT("item.fromGather"), { NameOf(From.Node->name_key()) })
		: From.bShop ? MmoText::Get(&Session, TEXT("item.fromShop"))
		: From.Monster ? MmoText::Format(&Session, TEXT("item.fromMonster"), { NameOf(From.Monster->name_key()), FString::FromInt(From.Monster->level()) })
		: FText::GetEmpty();
}

FText MmoItemText::Description(const UMmoSession& Session, const portfolio::mmo::data::ItemsRow& Item)
{
	return MmoText::Get(&Session, FString::Printf(TEXT("item.desc.%u"), Item.id()));
}
