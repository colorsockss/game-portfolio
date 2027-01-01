// 내 캐릭터가 하려는 일(World/의 PlayerIntent)을 UE 없이 본다: 새 일이 앞의 일을 바꾸는 것, 다가가서 공격·상호작용하는 것, 길이 없을 때.
// run.mjs가 빌드하고 실행한다.
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "World/PlayerIntent.h"

namespace
{
	using MmoWorld::EIntent;
	using MmoWorld::FIntentStep;
	using MmoWorld::FPlayerIntent;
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

	constexpr int32_t M = 32;
	constexpr uint32_t Me = 1;
	constexpr uint32_t Monster = 2;
	constexpr uint32_t Node = 3;
	constexpr uint32_t Npc = 4;

	/** 시험용 데이터: 기사(1, 근접 2 m), 상호작용의 거리 3 m. */
	MmoData::FGameData Data()
	{
		MmoData::FGameData Result;
		portfolio::mmo::data::ClassesRow* Knight = Result.Classes.add_rows();
		Knight->set_id(1);
		Knight->set_attack_range(2);
		Result.Constants.set_interact_range(3);
		portfolio::mmo::data::NpcsRow* Guide = Result.Npcs.add_rows();
		Guide->set_id(1);
		Guide->set_role(portfolio::mmo::data::NPC_ROLE_QUEST);
		return Result;
	}

	/** 빈 Size m 필드. Walls의 x 칸(m)들은 z 전체가 벽이다. */
	MmoWorld::FFieldMap Field(uint32_t Size, std::vector<int32_t> Walls = {})
	{
		portfolio::mmo::data::MapGrid Grid;
		Grid.set_width(Size);
		Grid.set_depth(Size);
		const int32_t Min = -static_cast<int32_t>(Size) / 2;
		Grid.set_origin_x(Min);
		Grid.set_origin_z(Min);
		std::string Cells(static_cast<size_t>(Size) * Size, '\0');
		for (const int32_t X : Walls)
		{
			for (uint32_t Row = 0; Row < Size; ++Row)
			{
				Cells[Row * Size + static_cast<uint32_t>(X - Min)] = 1;
			}
		}
		Grid.set_cells(Cells);
		return *MmoWorld::FFieldMap::Make(Size, {}, Grid);
	}

	/** 원점의 나(기사), (10 m, 0)의 몬스터, (0, 6 m)의 채집물이 있는 장면과 모델들. */
	struct FScene
	{
		MmoWorld::FWorldState World;
		MmoWorld::FCombatState Combat;
		MmoWorld::FMoveSender MoveSender;
		MmoData::FGameData Info = Data();
		MmoWorld::FFieldMap Map;
		FPlayerIntent Intent;

		explicit FScene(std::vector<int32_t> Walls = {}) : Map(Field(32, std::move(Walls)))
		{
			Packet Entered;
			Entered.mutable_enter_world_result()->set_self_id(Me);
			World.Apply(Entered, 0);
			Packet Enter;
			portfolio::mmo::EntityEnter* Self = Enter.mutable_entities_enter()->add_entities();
			Self->set_id(Me);
			Self->set_kind(portfolio::mmo::ENTITY_KIND_PLAYER);
			Self->set_character_class(static_cast<portfolio::mmo::CharacterClass>(1));
			portfolio::mmo::EntityEnter* Enemy = Enter.mutable_entities_enter()->add_entities();
			Enemy->set_id(Monster);
			Enemy->set_kind(portfolio::mmo::ENTITY_KIND_MONSTER);
			Enemy->set_x(10 * M);
			portfolio::mmo::EntityEnter* Gather = Enter.mutable_entities_enter()->add_entities();
			Gather->set_id(Node);
			Gather->set_kind(portfolio::mmo::ENTITY_KIND_GATHER_NODE);
			Gather->set_z(6 * M);
			World.Apply(Enter, 0);
		}

		/** (X m, Z m)에 선 내 캐릭터의 한 프레임. */
		FIntentStep Update(int32_t X, int32_t Z, bool bStunned = false)
		{
			return Intent.Update({ World, Combat, Map, Info, MoveSender, nullptr, X * M, Z * M, 0, false, bStunned, 0.0 });
		}

		void Leave(uint32_t Id)
		{
			Packet Left;
			Left.mutable_entities_leave()->add_ids(Id);
			World.Apply(Left, 0);
		}
	};

	/** 공격하러 가면 사거리 밖에서는 대상 쪽으로 걷고, 사거리 안에 서면 AttackStart를 한 번 보낸다. 대상이 나가면 그만두고 선다. */
	void EngagingWalksIntoRangeThenAttacksOnce()
	{
		FScene Scene;
		Scene.Intent.SelectTarget(Monster, Scene.Combat, Scene.World);
		Scene.Intent.Engage(Scene.World, Scene.Combat, nullptr);
		Expect(Scene.Intent.Kind() == EIntent::Engage, "engaging a monster becomes the intent");
		const FIntentStep Far = Scene.Update(0, 0);
		Expect(Far.Direction && Far.Direction->first > 0.9 && Far.Packets.empty(), "out of range it walks toward the target and sends nothing");
		const FIntentStep Close = Scene.Update(9, 0);
		Expect(!Close.Direction && !Close.Packets.empty() && Close.Packets.back().body_case() == Packet::kAttackStart, "in range it stands and sends AttackStart");
		Expect(Scene.Update(9, 0).Packets.empty() && Scene.Intent.Kind() == EIntent::Engage, "it does not send AttackStart again while attacking");

		Scene.Leave(Monster);
		const FIntentStep Gone = Scene.Update(5, 0);
		Expect(Scene.Intent.IsIdle() && !Gone.Direction, "a target that left ends the intent and its path");
	}

	/** 서버가 공격을 거절하면 되풀이해 보내지 않고 그만둔다. 진행 중인 일(시전, 귀환) 때문이면 끝난 뒤에 이어 친다. */
	void ARefusedAttackIsNotSentAgain()
	{
		const auto Fail = [](FScene& Scene, portfolio::mmo::FailReason Reason)
		{
			Packet Failed;
			Failed.mutable_action_failed()->set_reason(Reason);
			Failed.mutable_action_failed()->set_request(portfolio::mmo::REQUEST_KIND_ATTACK);
			Scene.Combat.Apply(Failed, Scene.World, Scene.Info, 0);
			Scene.Intent.Refuse(Reason);
		};
		FScene Scene;
		Scene.Intent.SelectTarget(Monster, Scene.Combat, Scene.World);
		Scene.Intent.Engage(Scene.World, Scene.Combat, nullptr);
		Scene.Update(9, 0);
		Fail(Scene, portfolio::mmo::FAIL_REASON_INVALID_TARGET);
		Expect(Scene.Intent.IsIdle() && Scene.Update(9, 0).Packets.empty(), "a refused attack ends the intent");

		Scene.Intent.Engage(Scene.World, Scene.Combat, nullptr);
		Scene.Update(9, 0);
		Packet Recall;
		Recall.mutable_progress()->set_id(Me);
		Recall.mutable_progress()->mutable_state()->set_kind(portfolio::mmo::PROGRESS_KIND_RECALL);
		Scene.World.Apply(Recall, 0);
		Fail(Scene, portfolio::mmo::FAIL_REASON_BUSY);
		Expect(Scene.Intent.Kind() == EIntent::Engage && Scene.Update(9, 0).Packets.empty(), "it waits while something is in progress");
		Packet Cancelled;
		Cancelled.mutable_progress_cancelled()->set_id(Me);
		Scene.World.Apply(Cancelled, 0);
		const FIntentStep Again = Scene.Update(9, 0);
		Expect(!Again.Packets.empty() && Again.Packets.back().body_case() == Packet::kAttackStart, "it attacks when the progress ends");
	}

	/** 상호작용하러 가면 거리 밖에서는 걷고, 거리 안에 서면 그 일을 한 번 부르고 끝난다. 기절하면 그만둔다. */
	void InteractingWalksThenActsOnce()
	{
		FScene Scene;
		Scene.Intent.Interact({ Node, MmoWorld::EInteractKind::Gather }, Scene.Combat);
		const FIntentStep Far = Scene.Update(0, 0);
		Expect(Scene.Intent.Kind() == EIntent::Interact && Far.Direction && Far.Direction->second > 0.9 && !Far.Act, "out of range it walks toward the node");
		const FIntentStep Close = Scene.Update(0, 4);
		Expect(Close.Act && Close.Act->Id == Node && !Close.Direction && Scene.Intent.IsIdle(), "in range it acts once and the intent ends");
		Expect(!Scene.Update(0, 4).Act, "it does not act again");

		Scene.Intent.Interact({ Node, MmoWorld::EInteractKind::Gather }, Scene.Combat);
		Scene.Update(0, 0);
		Scene.Update(0, 0, true);
		Expect(Scene.Intent.IsIdle(), "a stun ends the interaction and its path");
	}

	/** 목표까지 걷기: 그 자리에 NPC가 보이면 겹쳐 서지 않고 거리 안에서 서서 말한다. NPC가 없는 자리는 끝까지 걷는다. */
	void WalkingToAnNpcStopsInFrontAndTalks()
	{
		FScene Scene;
		const MmoWorld::FPoint Spot{ 12 * M, 0 };
		Expect(Scene.Intent.WalkToGoal(Scene.Map, { 0, 0 }, Spot, Scene.Combat), "the goal is reachable");
		Expect(Scene.Update(0, 0).Direction && Scene.Intent.Kind() == EIntent::Walk, "it walks while the NPC is out of view");
		Packet Enter;
		portfolio::mmo::EntityEnter* Guide = Enter.mutable_entities_enter()->add_entities();
		Guide->set_id(Npc);
		Guide->set_kind(portfolio::mmo::ENTITY_KIND_NPC);
		Guide->set_template_id(1);
		Guide->set_x(Spot.X);
		Scene.World.Apply(Enter, 0);
		Expect(Scene.Update(4, 0).Direction && Scene.Intent.Kind() == EIntent::Interact, "once in view it walks to talk");
		const FIntentStep Close = Scene.Update(10, 0);
		Expect(Close.Act && Close.Act->Id == Npc && !Close.Direction && Scene.Intent.IsIdle(), "it stops in front and talks once");

		Scene.Intent.WalkToGoal(Scene.Map, { 0, 0 }, { -8 * M, 0 }, Scene.Combat);
		Scene.Update(0, 0);
		Expect(Scene.Update(-8, 0).bArrived && Scene.Intent.IsIdle(), "a goal without an NPC is walked to its end");
		Scene.Intent.WalkToGoal(Scene.Map, { 0, 0 }, Spot, Scene.Combat);
		Scene.Intent.Steer(Scene.Combat);
		Expect(!Scene.Update(10, 0).Act, "moving by hand drops the talk");
	}

	/** 새 일은 앞의 일과 그 길을 바꾼다. 대상을 고르면 다가가던 일은 그만두고, 땅으로 걷던 것은 이어 걷는다. */
	void ANewIntentReplacesTheOldOne()
	{
		FScene Scene;
		Scene.Intent.SelectTarget(Monster, Scene.Combat, Scene.World);
		Scene.Intent.Interact({ Node, MmoWorld::EInteractKind::Gather }, Scene.Combat);
		Scene.Update(0, 0);
		Scene.Intent.Engage(Scene.World, Scene.Combat, nullptr);
		const FIntentStep Toward = Scene.Update(0, 0);
		Expect(Scene.Intent.Kind() == EIntent::Engage && Toward.Direction && Toward.Direction->first > 0.9, "engaging replaces the interaction and walks toward the target");
		Expect(!Scene.Update(0, 4).Act, "the replaced interaction does not act when its node is near");

		Scene.Intent.SelectTarget(0, Scene.Combat, Scene.World);
		Expect(Scene.Intent.IsIdle() && !Scene.Update(0, 4).Direction, "releasing the target ends the approach and its path");

		Expect(Scene.Intent.WalkTo(Scene.Map, { 0, 0 }, { -8 * M, 0 }, Scene.Combat) && Scene.Intent.Kind() == EIntent::Walk, "a ground walk becomes the intent");
		Scene.Intent.SelectTarget(Monster, Scene.Combat, Scene.World);
		const FIntentStep Walking = Scene.Update(0, 0);
		Expect(Scene.Intent.Kind() == EIntent::Walk && Walking.Direction && Walking.Direction->first < -0.9, "choosing a target keeps the ground walk");
		const FIntentStep Arrived = Scene.Update(-8, 0);
		Expect(Arrived.bArrived && Scene.Intent.IsIdle(), "the walk ends at the end of its path");

		Scene.Intent.Engage(Scene.World, Scene.Combat, nullptr);
		Scene.Update(0, 0);
		Scene.Intent.Stop(Scene.Combat);
		Expect(Scene.Intent.IsIdle() && Scene.Intent.Path().empty(), "stopping drops the intent and its path");
	}

	/** 길이 없으면: 땅 누르기는 하던 일을 그대로 두고, 다가가던 일은 그만두고 자동 사냥이 읽을 표시를 남긴다. */
	void WithoutAPathTheGroundPressIsIgnoredAndAnApproachEnds()
	{
		// x = 5 m의 칸이 z 전체에서 벽이라 몬스터(10 m)와 그 너머로는 길이 없다.
		FScene Scene({ 5 });
		Scene.Intent.Interact({ Node, MmoWorld::EInteractKind::Gather }, Scene.Combat);
		Expect(!Scene.Intent.WalkTo(Scene.Map, { 0, 0 }, { 8 * M, 0 }, Scene.Combat) && Scene.Intent.Kind() == EIntent::Interact, "a press on unreachable ground changes nothing");
		Expect(!Scene.Intent.TakePathFailed(), "a ground press is not an approach failure");

		Scene.Intent.SelectTarget(Monster, Scene.Combat, Scene.World);
		Scene.Intent.Engage(Scene.World, Scene.Combat, nullptr);
		const FIntentStep Blocked = Scene.Update(0, 0);
		Expect(Scene.Intent.IsIdle() && !Blocked.Direction, "an unreachable target ends the intent");
		Expect(Scene.Intent.TakePathFailed() && !Scene.Intent.TakePathFailed(), "the approach failure is reported once");
	}
}

int main()
{
	EngagingWalksIntoRangeThenAttacksOnce();
	ARefusedAttackIsNotSentAgain();
	WalkingToAnNpcStopsInFrontAndTalks();
	InteractingWalksThenActsOnce();
	ANewIntentReplacesTheOldOne();
	WithoutAPathTheGroundPressIsIgnoredAndAnApproachEnds();
	if (Failures > 0)
	{
		return EXIT_FAILURE;
	}
	std::printf("Player intent tests passed\n");
	return EXIT_SUCCESS;
}
