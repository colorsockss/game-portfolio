// Screen/HudViews(HUD의 대상·보스 칸과 파티원 칸에 보일 것)를 UE 없이 컴파일해 확인한다. run.mjs가 빌드하고 실행한다.
#include <cstdio>
#include <cstdlib>
#include <string>

#include "Data/GameData.h"
#include "Screen/HudViews.h"
#include "World/Party.h"
#include "World/WorldState.h"

namespace
{
	using portfolio::mmo::Packet;

	int Failures = 0;

	void Expect(bool bCondition, const char* What)
	{
		if (!bCondition)
		{
			std::printf("FAIL: %s\n", What);
			++Failures;
		}
	}

	constexpr uint32_t Me = 1;
	constexpr uint32_t Player = 2;
	constexpr uint32_t Boss = 10;
	constexpr uint32_t Wolf = 11;

	/** 나(1), 다른 플레이어(2), 보스(10), 일반 몬스터(11)를 받은 월드. */
	MmoWorld::FWorldState World()
	{
		MmoWorld::FWorldState Result;
		Packet Entered;
		Entered.mutable_enter_world_result()->set_self_id(Me);
		Result.Apply(Entered, 0);
		Packet Enter;
		for (const uint32_t Id : { Me, Player, Boss, Wolf })
		{
			portfolio::mmo::EntityEnter* Entity = Enter.mutable_entities_enter()->add_entities();
			Entity->set_id(Id);
			Entity->set_kind(Id >= Boss ? portfolio::mmo::ENTITY_KIND_MONSTER : portfolio::mmo::ENTITY_KIND_PLAYER);
			Entity->set_template_id(Id == Boss ? 7 : Id == Wolf ? 8 : 0);
			Entity->set_hp(10);
			Entity->set_max_hp(10);
		}
		Result.Apply(Enter, 0);
		return Result;
	}

	MmoData::FGameData Data()
	{
		MmoData::FGameData Result;
		portfolio::mmo::data::MonstersRow* BossRow = Result.Monsters.add_rows();
		BossRow->set_id(7);
		BossRow->set_kind(portfolio::mmo::data::MONSTER_KIND_BOSS);
		Result.Monsters.add_rows()->set_id(8);
		return Result;
	}

	MmoWorld::FParty Party(uint32_t PartyId, std::initializer_list<uint32_t> Members)
	{
		Packet State;
		portfolio::mmo::PartyState* Body = State.mutable_party_state();
		Body->set_party_id(PartyId);
		Body->set_leader_id(PartyId != 0 ? *Members.begin() : 0);
		for (const uint32_t Id : Members)
		{
			portfolio::mmo::PartyMember* Member = Body->add_members();
			Member->set_id(Id);
			Member->set_name("hero" + std::to_string(Id));
		}
		MmoWorld::FParty Result;
		Result.Apply(State);
		return Result;
	}

	/** 보스 바가 보이는 보스는 대상 칸에 다시 보이지 않고, 받지 않은 개체는 대상 칸이 없다. */
	void TheBossBarReplacesTheTargetPanel()
	{
		const MmoWorld::FWorldState Field = World();
		const MmoData::FGameData Tables = Data();
		const MmoWorld::FParty None;

		const MmoScreen::FHudTargets Idle = MmoScreen::HudTargets(Field, Tables, None, 0);
		Expect(Idle.Boss == Boss && Idle.Target == 0, "a boss in view shows its bar without a target");
		Expect(MmoScreen::HudTargets(Field, Tables, None, Boss).Target == 0, "targeting the boss does not show it twice");
		const MmoScreen::FHudTargets Hunting = MmoScreen::HudTargets(Field, Tables, None, Wolf);
		Expect(Hunting.Target == Wolf && Hunting.Boss == Boss, "another target shows beside the boss bar");
		Expect(!Hunting.bWhisper && !Hunting.bInvite, "a monster has no player buttons");
		Expect(MmoScreen::HudTargets(Field, Tables, None, 99).Target == 0, "an entity out of view is not shown");
		Expect(MmoScreen::HudTargets(Field, MmoData::FGameData(), None, Boss).Target == Boss, "without a boss bar the boss is a normal target");
	}

	/** 귓속말은 다른 플레이어에게만, 초대는 내 파티원이 아닌 플레이어에게 내가 파티가 없거나 파티장일 때만. */
	void PlayerButtonsFollowTheParty()
	{
		const MmoWorld::FWorldState Field = World();
		const MmoData::FGameData Tables = Data();

		const MmoScreen::FHudTargets Alone = MmoScreen::HudTargets(Field, Tables, MmoWorld::FParty(), Player);
		Expect(Alone.bWhisper && Alone.bInvite, "without a party another player can be whispered and invited");
		const MmoScreen::FHudTargets Self = MmoScreen::HudTargets(Field, Tables, MmoWorld::FParty(), Me);
		Expect(Self.Target == Me && !Self.bWhisper && !Self.bInvite, "I cannot whisper or invite myself");
		Expect(MmoScreen::HudTargets(Field, Tables, Party(4, { Me, 3 }), Player).bInvite, "the leader can invite");
		const MmoScreen::FHudTargets Member = MmoScreen::HudTargets(Field, Tables, Party(4, { 3, Me }), Player);
		Expect(Member.bWhisper && !Member.bInvite, "a member who is not the leader cannot invite");
		Expect(!MmoScreen::HudTargets(Field, Tables, Party(4, { Me, Player }), Player).bInvite, "a party member is not invited again");
	}

	/** 파티원 칸은 나를 뺀 파티원을 들어온 차례로 보이고, 체력을 아직 받지 못한 파티원은 가득이다. */
	void PartySlotsSkipMe()
	{
		MmoWorld::FParty Group = Party(4, { 3, Me, Player });
		const std::vector<const MmoWorld::FPartyMember*> Others = MmoScreen::OtherMembers(Group, Me);
		Expect(Others.size() == 2 && Others[0]->Id == 3 && Others[1]->Id == Player, "the other members keep their order");
		Expect(MmoScreen::HpRatio(*Others[0]) == 1.0f, "a member without vitals shows a full bar");

		Packet Vitals;
		portfolio::mmo::PartyMemberVital* Vital = Vitals.mutable_party_member_vitals()->add_members();
		Vital->set_id(3);
		Vital->set_hp(40);
		Vital->set_max_hp(100);
		Group.Apply(Vitals);
		Expect(MmoScreen::HpRatio(*MmoScreen::OtherMembers(Group, Me)[0]) == 0.4f, "received vitals set the bar");
		Expect(MmoScreen::OtherMembers(MmoWorld::FParty(), Me).empty(), "no party shows no slots");
	}
}

int main()
{
	TheBossBarReplacesTheTargetPanel();
	PlayerButtonsFollowTheParty();
	PartySlotsSkipMe();
	if (Failures == 0)
	{
		std::printf("Hud view tests passed\n");
	}
	return Failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
