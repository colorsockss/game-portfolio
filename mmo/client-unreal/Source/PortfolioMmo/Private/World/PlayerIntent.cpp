#include "World/PlayerIntent.h"

#include "World/Units.h"

namespace MmoWorld
{
	void FPlayerIntent::Become(EIntent Next)
	{
		Current = Next;
		Interaction.Cancel();
		Follower.Start({});
		Points.clear();
		Goal.reset();
		TalkAt.reset();
	}

	void FPlayerIntent::Stop(FCombatState& Combat)
	{
		Become(EIntent::None);
		Combat.CancelSkill();
	}

	void FPlayerIntent::Steer(FCombatState& Combat)
	{
		Become(EIntent::None);
		Combat.CancelApproach();
	}

	bool FPlayerIntent::FindPath(const FFieldMap& Field, FPoint From, FPoint To)
	{
		if (!Finder)
		{
			Finder.emplace(Field);
		}
		const bool bFound = Finder->Find(From, To, Found);
		if (OnPath)
		{
			OnPath(From, To, bFound ? static_cast<int32_t>(Found.size()) : -1, Finder->ClosedCells());
		}
		return bFound;
	}

	bool FPlayerIntent::WalkTo(const FFieldMap& Field, FPoint From, FPoint To, FCombatState& Combat)
	{
		if (!FindPath(Field, From, To))
		{
			return false;
		}
		Stop(Combat);
		Current = EIntent::Walk;
		Points = Found;
		Follower.Start(Points);
		return true;
	}

	bool FPlayerIntent::WalkToGoal(const FFieldMap& Field, FPoint From, FPoint To, FCombatState& Combat)
	{
		if (!WalkTo(Field, From, To, Combat))
		{
			return false;
		}
		TalkAt = To;
		return true;
	}

	std::optional<portfolio::mmo::Packet> FPlayerIntent::SelectTarget(uint32_t Id, FCombatState& Combat, const FWorldState& World)
	{
		if (Current != EIntent::Walk)
		{
			Become(EIntent::None);
		}
		Combat.CancelSkill();
		return Combat.SetTarget(Id, World);
	}

	void FPlayerIntent::Engage(const FWorldState& World, FCombatState& Combat, const FParty* Party)
	{
		Become(Combat.Target() != 0 && Combat.MayAttack(World, Combat.Target(), Party) ? EIntent::Engage : EIntent::None);
	}

	void FPlayerIntent::Refuse(portfolio::mmo::FailReason Reason)
	{
		if (Current == EIntent::Engage && Reason != portfolio::mmo::FAIL_REASON_BUSY)
		{
			Become(EIntent::None);
		}
	}

	void FPlayerIntent::Interact(const FInteractTarget& Target, FCombatState& Combat)
	{
		Stop(Combat);
		Current = EIntent::Interact;
		Interaction.Start(Target);
	}

	bool FPlayerIntent::TakePathFailed()
	{
		const bool bFailed = bPathFailed;
		bPathFailed = false;
		return bFailed;
	}

	bool FPlayerIntent::Approach(const FIntentFrame& Frame, FPoint Target)
	{
		if (!Follower.IsDone() && Goal)
		{
			const double DX = static_cast<double>(Target.X) - Goal->X;
			const double DZ = static_cast<double>(Target.Z) - Goal->Z;
			if (DX * DX + DZ * DZ <= static_cast<double>(Units::PerMeter) * Units::PerMeter)
			{
				return true;
			}
		}
		if (!FindPath(Frame.Field, { Frame.X, Frame.Z }, Target))
		{
			bPathFailed = true;
			return false;
		}
		Goal = Target;
		Points = Found;
		Follower.Start(Points);
		return true;
	}

	FIntentStep FPlayerIntent::Update(const FIntentFrame& Frame)
	{
		FIntentStep Step;
		if (TalkAt)
		{
			const auto Npc = FInteraction::Nearest(Frame.World, TalkAt->X, TalkAt->Z, 1, [&Frame](const FEntity& Entity)
			{
				return FInteraction::KindOf(Entity, Frame.Data) == EInteractKind::Talk ? EInteractKind::Talk : EInteractKind::None;
			});
			if (Npc)
			{
				Interact(*Npc, Frame.Combat);
			}
		}
		if (Current == EIntent::Interact)
		{
			UpdateInteraction(Frame, Step);
		}
		// 앞 스킬이 끝나지 않았으면 누른 스킬은 두고 하던 대로 걷거나 쫓는다.
		else if (Frame.Combat.PendingSkill() != 0 && !Frame.Combat.IsActing(Frame.World, Frame.NowSeconds))
		{
			UpdateSkill(Frame, Step);
		}
		else if (Current == EIntent::Engage)
		{
			UpdateEngagement(Frame, Step);
		}

		// 기절한 동안은 걷지 않는다(길은 그대로 두었다가 풀리면 잇는다).
		if (!Follower.IsDone() && !Frame.bStunned)
		{
			Step.Direction = Follower.Direction({ Frame.X, Frame.Z });
			Step.bArrived = !Step.Direction;
		}
		if (Current == EIntent::Walk && Follower.IsDone())
		{
			Become(EIntent::None);
		}
		return Step;
	}

	void FPlayerIntent::UpdateInteraction(const FIntentFrame& Frame, FIntentStep& Step)
	{
		if (Frame.bStunned)
		{
			Become(EIntent::None);
			return;
		}
		const MmoData::FGameData& Data = Frame.Data;
		const FInteractStep Next = Interaction.Update(Frame.World, Frame.Field, Frame.X, Frame.Z, Data.Constants.interact_range(),
			[&Data](const FEntity& Entity) { return FInteraction::KindOf(Entity, Data); });
		if (Next.Kind == FInteractStep::EKind::Act)
		{
			Step.Act = Next.Target;
		}
		// 했거나, 개체가 나갔거나, 길이 없으면 끝난다.
		if (Next.Kind != FInteractStep::EKind::Approach || !Approach(Frame, Next.Goal))
		{
			Become(EIntent::None);
		}
	}

	void FPlayerIntent::UpdateSkill(const FIntentFrame& Frame, FIntentStep& Step)
	{
		FCombatState& Combat = Frame.Combat;
		if (Frame.bStunned)
		{
			Combat.CancelSkill();
			return;
		}
		const FSkillStep Next = Combat.UpdateSkill(Frame.World, Frame.Field, Frame.Data, Frame.X, Frame.Z, Frame.Party);
		if (Next.Kind == FSkillStep::EKind::None)
		{
			return;
		}
		// 땅으로 걷던 길은 스킬의 길로 바뀌거나 여기서 끝난다.
		if (Current == EIntent::Walk)
		{
			Become(EIntent::None);
		}
		if (Next.Kind == FSkillStep::EKind::Approach)
		{
			if (!Approach(Frame, Next.Goal))
			{
				Combat.CancelSkill();
			}
			return;
		}

		Follower.Start({});
		FSkillFire Fire = Combat.FireSkill(Frame.World, Frame.Data, Frame.MoveSender, Frame.X, Frame.Z, Frame.Yaw, Frame.bWalking, Frame.NowSeconds);
		if (Fire.bStop)
		{
			// 시전은 세운 자리에서 한다. 공격하러 가던 것도 그만둔다.
			Become(EIntent::None);
			Step.bStopNow = true;
		}
		Step.Packets = std::move(Fire.Packets);
	}

	void FPlayerIntent::UpdateEngagement(const FIntentFrame& Frame, FIntentStep& Step)
	{
		FCombatState& Combat = Frame.Combat;
		const FEntity* Me = Frame.World.SelfEntity();
		const auto& Entities = Frame.World.Entities();
		const auto Target = Entities.find(Combat.Target());
		const std::optional<FCombatState::FAttack> Attack = Me ? FCombatState::AttackOf(Me->Info, Frame.Data) : std::nullopt;
		if (!Attack || Target == Entities.end() || Target->second.Info.dead())
		{
			Become(EIntent::None);
			return;
		}

		const FEntity& Enemy = Target->second;
		if (FCombatState::CanStrikeFrom(Frame.Field, Frame.X, Frame.Z, Enemy, Attack->RangeMeters))
		{
			Follower.Start({});
			// 시전이나 귀환이 진행 중이면 서버가 거절하므로 끝난 뒤에 친다.
			if (!Combat.IsAttacking() && !Frame.bStunned && !Me->Info.has_progress())
			{
				// 밀린 위치를 먼저 보내 서버가 지금 자리에서 사거리와 선을 보게 한다. 길을 버리고 서서 치므로 움직이는 중 표시는 끈다.
				portfolio::mmo::Packet Move;
				if (Frame.MoveSender.Flush(Frame.X, Frame.Z, Frame.Yaw, false, Frame.World.Ack(), *Move.mutable_move()))
				{
					Step.Packets.push_back(Move);
				}
				if (const std::optional<portfolio::mmo::Packet> Start = Combat.StartAttack(Frame.World, Frame.NowSeconds))
				{
					Step.Packets.push_back(*Start);
				}
			}
			return;
		}
		if (!Approach(Frame, { Enemy.X, Enemy.Z }))
		{
			Become(EIntent::None);
		}
	}
}
