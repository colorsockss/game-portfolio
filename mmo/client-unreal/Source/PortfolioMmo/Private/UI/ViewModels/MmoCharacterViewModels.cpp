#include "UI/ViewModels/MmoCharacterViewModels.h"

#include "Net/MmoSession.h"
#include "UI/MmoText.h"

void UMmoCharacterViewModel::Refresh(UMmoSession& InSession)
{
	const MmoWorld::FEntity* Me = InSession.World().SelfEntity();
	const MmoWorld::FSelfState& Self = InSession.World().SelfState();
	const uint32 MyLevel = Me ? Me->Info.level() : 0;
	const TArray<uint32> Now = { MyLevel, Self.Exp, Self.MaxHp, Self.MaxMp, Self.Attack, Self.Defense, static_cast<uint32>(Self.Karma), Self.PetId, Self.bPetOut ? 1u : 0u,
		InSession.Strings().Version() };
	if (Now == Shown)
	{
		return;
	}
	Shown = Now;
	MMO_SET_TEXT(Level, MmoText::Format(&InSession, TEXT("character.level"), { FString::FromInt(MyLevel) }));
	const portfolio::mmo::data::LevelsRow* Row = Me ? InSession.Data().Level(static_cast<uint32>(Me->Info.character_class()), MyLevel) : nullptr;
	const bool bMax = !Me || !InSession.Data().Level(static_cast<uint32>(Me->Info.character_class()), MyLevel + 1);
	MMO_SET_TEXT(Exp, bMax || !Row
		? MmoText::Get(&InSession, TEXT("character.expMax"))
		: MmoText::Format(&InSession, TEXT("character.exp"), { FString::FromInt(Self.Exp), FString::FromInt(Row->exp()) }));
	// 펫(96): 가진 펫의 이름과 부르기·넣기 버튼(펫이 없으면 감춤).
	const portfolio::mmo::data::PetsRow* Owned = InSession.Data().Pet(Self.PetId);
	MMO_SET_TEXT(Pet, Owned ? MmoText::Format(&InSession, TEXT("character.pet"), { Named(InSession, Owned->name_key()).ToString() }) : MmoText::Get(&InSession, TEXT("character.noPet")));
	UE_MVVM_SET_PROPERTY_VALUE(PetVisibility, Owned ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	MMO_SET_TEXT(PetLabel, MmoText::Get(&InSession, Self.bPetOut ? TEXT("character.petIn") : TEXT("character.petOut")));
	// 능력치 아래에 성향(44)을 둔다.
	MMO_SET_TEXT(Stats, FText::FromString(MmoText::Format(&InSession, TEXT("character.stats"),
		{ FString::FromInt(Self.MaxHp), FString::FromInt(Self.MaxMp), FString::FromInt(Self.Attack), FString::FromInt(Self.Defense) }).ToString()
		+ TEXT("\n") + MmoText::Format(&InSession, TEXT("character.karma"), { FString::FromInt(Self.Karma) }).ToString()));
}

void UMmoCharacterViewModel::TogglePet()
{
	UMmoSession& Net = Session();
	portfolio::mmo::Packet Packet;
	Packet.mutable_set_pet_out()->set_out(!Net.World().SelfState().bPetOut);
	Net.Send(Packet);
}

void UMmoSkillCellViewModel::Show(const FText& InLabel, bool bInSelected)
{
	MMO_SET_TEXT(Label, InLabel);
	UE_MVVM_SET_PROPERTY_VALUE(bSelected, bInSelected);
	UE_MVVM_SET_PROPERTY_VALUE(Visibility, ESlateVisibility::Visible);
}

void UMmoSkillCellViewModel::Hide()
{
	UE_MVVM_SET_PROPERTY_VALUE(Visibility, ESlateVisibility::Collapsed);
}

void UMmoSkillsViewModel::Refresh(UMmoSession& InSession)
{
	if (Cells.IsEmpty())
	{
		for (int32 Index = 0; Index < CellCount; ++Index)
		{
			Cells.Add(NewObject<UMmoSkillCellViewModel>(this));
		}
	}
	const MmoWorld::FEntity* Me = InSession.World().SelfEntity();
	const uint32 Class = Me ? static_cast<uint32>(Me->Info.character_class()) : 0;
	const uint32 MyLevel = Me ? Me->Info.level() : 0;
	const TArray<uint32> Now = { Class, MyLevel, InSession.Skills().Version(), InSession.Strings().Version(), static_cast<uint32>(Selected), bClearing ? 1u : 0u };
	if (Now == Shown)
	{
		return;
	}
	Shown = Now;
	SkillIds.Reset();
	for (const portfolio::mmo::data::SkillsRow* Row : MmoWorld::FSkillBook::ClassSkills(InSession.Data(), Class))
	{
		SkillIds.Add(Row->id());
	}
	for (int32 Index = 0; Index < Cells.Num(); ++Index)
	{
		if (const portfolio::mmo::data::SkillsRow* Row = Index < SkillIds.Num() ? InSession.Data().Skill(SkillIds[Index]) : nullptr)
		{
			Cells[Index]->Show(Named(InSession, Row->name_key()), Index == Selected);
		}
		else
		{
			Cells[Index]->Hide();
		}
	}
	const portfolio::mmo::data::SkillsRow* Skill = SkillIds.IsValidIndex(Selected) ? InSession.Data().Skill(SkillIds[Selected]) : nullptr;
	if (!Skill)
	{
		MMO_SET_TEXT(Detail, FText::GetEmpty());
		MMO_SET_TEXT(Hint, FText::GetEmpty());
		return;
	}
	const bool bLearned = InSession.Skills().IsLearned(Skill->id());
	const FString Lines[] = {
		Named(InSession, Skill->name_key()).ToString(),
		MmoText::Get(&InSession, *FString::Printf(TEXT("skill.desc.%u"), Skill->id())).ToString(),
		MmoText::Format(&InSession, TEXT("skills.level"), { FString::FromInt(Skill->level()) }).ToString(),
		MmoText::Format(&InSession, TEXT("skills.cost"), { FString::FromInt(Skill->mp()), FString::SanitizeFloat(Skill->cooldown_ms() / 1000.0, 0) }).ToString(),
		MmoText::Get(&InSession, bLearned ? TEXT("skills.learned") : TEXT("skills.notLearned")).ToString(),
	};
	MMO_SET_TEXT(Detail, FText::FromString(FString::Join(Lines, TEXT("\n"))));
	MMO_SET_TEXT(Hint, MmoText::Get(&InSession, bClearing ? TEXT("skills.pickClear") : bLearned ? TEXT("skills.pick") : TEXT("fail.notLearned")));
}

void UMmoSkillsViewModel::Open()
{
	Selected = 0;
	bClearing = false;
}

void UMmoSkillsViewModel::Pick(int32 Index)
{
	Selected = Index;
	bClearing = false;
}

void UMmoSkillsViewModel::ToggleClear()
{
	bClearing = !bClearing;
}

void UMmoSkillsViewModel::PickSlot(int32 Slot)
{
	UMmoSession& Net = Session();
	if (bClearing)
	{
		bClearing = false;
		Net.Send(MmoWorld::FSkillBook::SetQuickslot(Slot, portfolio::mmo::QUICKSLOT_KIND_EMPTY, 0));
		return;
	}
	if (SkillIds.IsValidIndex(Selected) && Net.Skills().IsLearned(SkillIds[Selected]))
	{
		Net.Send(MmoWorld::FSkillBook::SetQuickslot(Slot, portfolio::mmo::QUICKSLOT_KIND_SKILL, SkillIds[Selected]));
	}
}
