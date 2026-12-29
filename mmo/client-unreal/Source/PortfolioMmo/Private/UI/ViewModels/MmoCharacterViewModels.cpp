#include "UI/ViewModels/MmoCharacterViewModels.h"

#include "Net/MmoSession.h"
#include "Screen/ItemViews.h"
#include "UI/MmoIcons.h"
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
	UI_SET_TEXT(Level, MmoText::Format(&InSession, TEXT("character.level"), { FString::FromInt(MyLevel) }));
	const portfolio::mmo::data::LevelsRow* Row = Me ? InSession.Data().Level(static_cast<uint32>(Me->Info.character_class()), MyLevel) : nullptr;
	const bool bMax = !Me || !InSession.Data().Level(static_cast<uint32>(Me->Info.character_class()), MyLevel + 1);
	UI_SET_TEXT(Exp, bMax || !Row
		? MmoText::Get(&InSession, TEXT("character.expMax"))
		: MmoText::Format(&InSession, TEXT("character.exp"), { FString::FromInt(Self.Exp), FString::FromInt(Row->exp()) }));
	UI_SET(ExpRatio, bMax || !Row || Row->exp() == 0 ? 1.f : FMath::Min(1.f, static_cast<float>(Self.Exp) / Row->exp()));
	// 펫(96): 가진 펫의 이름과 부르기·넣기 버튼(펫이 없으면 감춤).
	const portfolio::mmo::data::PetsRow* Owned = InSession.Data().Pet(Self.PetId);
	UI_SET_TEXT(Pet, Owned ? MmoText::Format(&InSession, TEXT("character.pet"), { MmoText::Get(&InSession, Owned->name_key()).ToString() }) : MmoText::Get(&InSession, TEXT("character.noPet")));
	UI_SET(PetVisibility, Owned ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	UI_SET_TEXT(PetLabel, MmoText::Get(&InSession, Self.bPetOut ? TEXT("character.petIn") : TEXT("character.petOut")));
	// 능력치 아래에 성향(44)을 둔다.
	const FString Stats = MmoText::Format(&InSession, TEXT("character.stats"),
		{ FString::FromInt(Self.MaxHp), FString::FromInt(Self.MaxMp), FString::FromInt(Self.Attack), FString::FromInt(Self.Defense) }).ToString()
		+ TEXT("\n") + MmoText::Format(&InSession, TEXT("character.karma"), { FString::FromInt(Self.Karma) }).ToString();
	// 두 언어 모두 줄마다 값이 마지막 낱말이다.
	TArray<FString> Lines, Names, Values;
	Stats.ParseIntoArrayLines(Lines);
	for (const FString& Line : Lines)
	{
		FString& Label = Names.AddDefaulted_GetRef();
		FString& Value = Values.AddDefaulted_GetRef();
		if (!Line.Split(TEXT(" "), &Label, &Value, ESearchCase::CaseSensitive, ESearchDir::FromEnd))
		{
			Label = Line;
		}
	}
	UI_SET_TEXT(StatNames, FText::FromString(FString::Join(Names, TEXT("\n"))));
	UI_SET_TEXT(StatValues, FText::FromString(FString::Join(Values, TEXT("\n"))));
}

void UMmoCharacterViewModel::TogglePet()
{
	UMmoSession& Net = Session();
	portfolio::mmo::Packet Packet;
	Packet.mutable_set_pet_out()->set_out(!Net.World().SelfState().bPetOut);
	Net.Send(Packet);
}

void UMmoSkillCellViewModel::Show(const FText& InLabel, const FText& InNote, UTexture2D* InIcon, bool bInSelected, bool bLearned)
{
	UI_SET_TEXT(Label, InLabel);
	UI_SET_TEXT(Note, InNote);
	UI_SET(Icon, InIcon);
	UI_SET(bSelected, bInSelected);
	UI_SET(Opacity, bLearned ? 1.0f : 0.45f);
	UI_SET(Visibility, ESlateVisibility::Visible);
}

void UMmoSkillCellViewModel::Hide()
{
	UI_SET(Visibility, ESlateVisibility::Collapsed);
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
	const UMmoIcons* Icons = LoadObject<UMmoIcons>(nullptr, UMmoIcons::Path);
	for (int32 Index = 0; Index < Cells.Num(); ++Index)
	{
		if (const portfolio::mmo::data::SkillsRow* Row = Index < SkillIds.Num() ? InSession.Data().Skill(SkillIds[Index]) : nullptr)
		{
			Cells[Index]->Show(MmoText::Get(&InSession, Row->name_key()), MmoText::Format(&InSession, TEXT("hud.myLevel"), { FString::FromInt(Row->level()) }), Icons ? Icons->Load(EMmoIconKind::Skill, Row->id()) : nullptr, Index == Selected, InSession.Skills().IsLearned(Row->id()));
		}
		else
		{
			Cells[Index]->Hide();
		}
	}
	const portfolio::mmo::data::SkillsRow* Skill = SkillIds.IsValidIndex(Selected) ? InSession.Data().Skill(SkillIds[Selected]) : nullptr;
	if (!Skill)
	{
		UI_SET_TEXT(Name, FText::GetEmpty());
		UI_SET_TEXT(Detail, FText::GetEmpty());
		UI_SET_TEXT(Hint, FText::GetEmpty());
		return;
	}
	const bool bLearned = InSession.Skills().IsLearned(Skill->id());
	UI_SET_TEXT(Name, MmoText::Get(&InSession, Skill->name_key()));
	UI_SET(Picture, Icons ? Icons->Load(EMmoIconKind::Skill, Skill->id()) : nullptr);
	UI_SET_TEXT(Cost, MmoText::Format(&InSession, TEXT("skills.cost"), { FString::FromInt(Skill->mp()), FString::SanitizeFloat(Skill->cooldown_ms() / 1000.0, 0) }));
	// 배우지 않았으면 스킬북을 얻는 곳을 알린다.
	FText Learning = MmoText::Get(&InSession, bLearned ? TEXT("skills.learned") : TEXT("skills.notLearned"));
	if (const MmoScreen::FItemSource Source = bLearned ? MmoScreen::FItemSource() : MmoScreen::SkillBookSource(InSession.Data(), Skill->id()); Source.bShop)
	{
		Learning = MmoText::Get(&InSession, TEXT("skills.fromShop"));
	}
	else if (Source.Monster)
	{
		Learning = MmoText::Format(&InSession, TEXT("skills.fromMonster"), { MmoText::Get(&InSession, Source.Monster->name_key()).ToString(), FString::FromInt(Source.Monster->level()) });
	}
	const FString Lines[] = {
		MmoText::Get(&InSession, *FString::Printf(TEXT("skill.desc.%u"), Skill->id())).ToString(),
		MmoText::Format(&InSession, TEXT("skills.level"), { FString::FromInt(Skill->level()) }).ToString(),
		Learning.ToString(),
	};
	UI_SET_TEXT(Detail, FText::FromString(FString::Join(Lines, TEXT("\n"))));
	UI_SET_TEXT(Hint, MmoText::Get(&InSession, bClearing ? TEXT("skills.pickClear") : bLearned ? TEXT("skills.pick") : TEXT("fail.notLearned")));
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
