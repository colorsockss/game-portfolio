#include "UI/ViewModels/MmoPartyViewModel.h"

#include "Engine/Texture2D.h"
#include "Game/MmoPlayerController.h"
#include "Net/MmoSession.h"
#include "Screen/HudViews.h"
#include "UI/MmoIcons.h"
#include "UI/MmoText.h"
#include "World/CombatState.h"

void UMmoPartyMemberViewModel::Set(uint32 Id, const FText& InName, float Hp, UTexture2D* Face)
{
	EntityId = Id;
	UI_SET(Visibility, Id != 0 ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	if (Id != 0)
	{
		UI_SET_TEXT(Name, InName);
		UI_SET(HpPercent, Hp);
		if (Face != Portrait.GetResourceObject())
		{
			Portrait.SetResourceObject(Face);
			UI_NOTIFY(Portrait);
		}
	}
}

void UMmoPartyMemberViewModel::Target()
{
	UMmoSession& Net = Session();
	if (EntityId != 0 && Net.Party().IsTargetable(Net.World(), EntityId))
	{
		// 컨트롤러로 골라야 몬스터를 치러 가던 일이 끝난다. 모델의 대상만 바꾸면 그 일이 파티원에게 이어진다.
		if (AMmoPlayerController* Player = Controller())
		{
			Player->PickTarget(EntityId);
		}
	}
}

void UMmoPartyRowViewModel::Set(uint32 Id, const FText& InName, const FText& InDetail, float Hp, const FText& InHpText, ESlateVisibility InKick)
{
	EntityId = Id;
	UI_SET(Visibility, Id != 0 ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	if (Id != 0)
	{
		UI_SET_TEXT(Name, InName);
		UI_SET_TEXT(Detail, InDetail);
		UI_SET(HpPercent, Hp);
		UI_SET_TEXT(HpText, InHpText);
		UI_SET(KickVisibility, InKick);
	}
}

void UMmoPartyRowViewModel::Kick()
{
	if (EntityId != 0)
	{
		portfolio::mmo::Packet Packet;
		Packet.mutable_party_kick()->set_target_id(EntityId);
		Session().Send(Packet);
	}
}

void UMmoPartyViewModel::Leave()
{
	portfolio::mmo::Packet Packet;
	Packet.mutable_party_leave();
	Session().Party().Leaving();
	Session().Send(Packet);
}

void UMmoPartyViewModel::Refresh(UMmoSession& InSession)
{
	if (Cells.IsEmpty())
	{
		for (int32 Index = 0; Index < portfolio::mmo::CONSTANT_MAX_PARTY_SIZE - 1; ++Index)
		{
			Cells.Add(NewObject<UMmoPartyMemberViewModel>(this));
		}
		for (int32 Index = 0; Index < portfolio::mmo::CONSTANT_MAX_PARTY_SIZE; ++Index)
		{
			Rows.Add(NewObject<UMmoPartyRowViewModel>(this));
		}
	}
	// 파티원과 그 체력(1초마다의 PartyMemberVitals)이 바뀌면 파티의 판이 오른다.
	const MmoWorld::FParty& Party = InSession.Party();
	if (Party.Revision() == ShownRevision && InSession.Strings().Version() == ShownLanguage)
	{
		return;
	}
	ShownRevision = Party.Revision();
	ShownLanguage = InSession.Strings().Version();
	const std::vector<const MmoWorld::FPartyMember*> Others = MmoScreen::OtherMembers(Party, InSession.World().SelfId());
	const UMmoIcons* Icons = Others.empty() ? nullptr : LoadObject<UMmoIcons>(nullptr, UMmoIcons::Path);
	for (int32 Index = 0; Index < Cells.Num(); ++Index)
	{
		const MmoWorld::FPartyMember* Member = Index < static_cast<int32>(Others.size()) ? Others[Index] : nullptr;
		Cells[Index]->Set(Member ? Member->Id : 0, Member ? FText::FromString(UTF8_TO_TCHAR(Member->Name.c_str())) : FText::GetEmpty(), Member ? MmoScreen::HpRatio(*Member) : 1.0f,
			Member && Icons ? Icons->Load(EMmoIconKind::Class, static_cast<int32>(Member->Class)) : nullptr);
	}

	// 파티 창의 줄: 파티장은 이름에 표시하고, 내가 파티장이면 나 말고 내보내기 버튼을 보인다.
	// 내 줄의 버튼은 자리만 남겨 체력 막대의 길이가 모두 같게 한다.
	const uint32 Self = InSession.World().SelfId();
	for (int32 Index = 0; Index < Rows.Num(); ++Index)
	{
		const MmoWorld::FPartyMember* Member = Index < static_cast<int32>(Party.Members().size()) ? &Party.Members()[Index] : nullptr;
		const FString Name = Member ? FString(UTF8_TO_TCHAR(Member->Name.c_str())) : FString();
		FString Detail = Member ? MmoText::Get(&InSession, MmoText::ClassKey(Member->Class)).ToString() : FString();
		if (Member && Member->Level > 0)
		{
			Detail = MmoText::Format(&InSession, TEXT("hud.myLevel"), { FString::FromInt(Member->Level) }).ToString() + TEXT(" · ") + Detail;
		}
		Rows[Index]->Set(Member ? Member->Id : 0, Member && Member->Id == Party.LeaderId() ? MmoText::Format(&InSession, TEXT("party.leader"), { Name }) : FText::FromString(Name),
			FText::FromString(Detail), Member ? MmoScreen::HpRatio(*Member) : 1.0f,
			Member && Member->bVitals ? MmoText::Format(&InSession, TEXT("common.quantity"), { FString::FromInt(Member->Hp), FString::FromInt(Member->MaxHp) }) : FText::GetEmpty(),
			!Member || Party.LeaderId() != Self ? ESlateVisibility::Collapsed : Member->Id == Self ? ESlateVisibility::Hidden : ESlateVisibility::Visible);
	}
	UI_SET(EmptyVisibility, Party.Id() == 0 ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	UI_SET(LeaveVisibility, Party.Id() != 0 ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
}
