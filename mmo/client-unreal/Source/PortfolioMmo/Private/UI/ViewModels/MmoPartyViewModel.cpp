#include "UI/ViewModels/MmoPartyViewModel.h"

#include "Net/MmoSession.h"
#include "Screen/HudViews.h"
#include "UI/MmoText.h"
#include "World/CombatState.h"

void UMmoPartyMemberViewModel::Set(uint32 Id, const FText& InName, float Hp)
{
	EntityId = Id;
	UE_MVVM_SET_PROPERTY_VALUE(Visibility, Id != 0 ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	if (Id != 0)
	{
		MMO_SET_TEXT(Name, InName);
		UE_MVVM_SET_PROPERTY_VALUE(HpPercent, Hp);
	}
}

void UMmoPartyMemberViewModel::Target()
{
	UMmoSession& Net = Session();
	if (EntityId != 0 && Net.Party().IsTargetable(Net.World(), EntityId))
	{
		if (const std::optional<portfolio::mmo::Packet> Stop = Net.Combat().SetTarget(EntityId))
		{
			Net.Send(*Stop);
		}
	}
}

void UMmoPartyRowViewModel::Set(uint32 Id, const FText& InName, bool bKick)
{
	EntityId = Id;
	UE_MVVM_SET_PROPERTY_VALUE(Visibility, Id != 0 ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	if (Id != 0)
	{
		MMO_SET_TEXT(Name, InName);
		UE_MVVM_SET_PROPERTY_VALUE(KickVisibility, bKick ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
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
	for (int32 Index = 0; Index < Cells.Num(); ++Index)
	{
		const MmoWorld::FPartyMember* Member = Index < static_cast<int32>(Others.size()) ? Others[Index] : nullptr;
		Cells[Index]->Set(Member ? Member->Id : 0, Member ? FText::FromString(UTF8_TO_TCHAR(Member->Name.c_str())) : FText::GetEmpty(), Member ? MmoScreen::HpRatio(*Member) : 1.0f);
	}

	// 파티 창의 줄: 파티장은 이름에 표시하고, 내가 파티장이면 나 말고 내보내기 버튼을 보인다.
	const uint32 Self = InSession.World().SelfId();
	for (int32 Index = 0; Index < Rows.Num(); ++Index)
	{
		const MmoWorld::FPartyMember* Member = Index < static_cast<int32>(Party.Members().size()) ? &Party.Members()[Index] : nullptr;
		const FString Name = Member ? FString(UTF8_TO_TCHAR(Member->Name.c_str())) : FString();
		Rows[Index]->Set(Member ? Member->Id : 0, Member && Member->Id == Party.LeaderId() ? MmoText::Format(&InSession, TEXT("party.leader"), { Name }) : FText::FromString(Name),
			Member && Party.LeaderId() == Self && Member->Id != Self);
	}
	UE_MVVM_SET_PROPERTY_VALUE(EmptyVisibility, Party.Id() == 0 ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	UE_MVVM_SET_PROPERTY_VALUE(bLeaveAllowed, Party.Id() != 0);
}
