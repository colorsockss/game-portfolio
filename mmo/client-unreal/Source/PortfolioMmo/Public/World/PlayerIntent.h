#pragma once

// 내 캐릭터가 하려는 일(엔진 없는 코드, 112): 땅으로 걷기, 대상에게 공격하러 가기, 개체에게 상호작용하러 가기 가운데 하나와 그 길.
// AMmoPlayerController는 입력을 명령(WalkTo, Engage, Interact 등)으로 넘기고, 프레임마다 Update의 답(걸을 방향, 보낼 패킷, 할 상호작용)대로만 한다.

#include <cstdint>
#include <functional>
#include <optional>
#include <utility>
#include <vector>

#include "Protocol/MmoPackets.h"
#include "World/CombatState.h"
#include "World/Interaction.h"
#include "World/MoveSender.h"
#include "World/PathFinder.h"

namespace MmoWorld
{
	/** 내 캐릭터가 지금 하려는 일. 한 번에 하나이고, 새 일은 앞의 일과 그 길을 바꾼다. */
	enum class EIntent : uint8_t
	{
		/** 없다(서 있거나 손으로 걷는다). */
		None,
		/** 땅의 자리까지 걷는다(땅 누르기 88, 퀘스트 목표 50). */
		Walk,
		/** 대상에게 다가가 공격한다. 대상이 사거리 밖으로 나가면 다시 다가간다. */
		Engage,
		/** 개체에게 다가가 상호작용한다(줍기, 채집, 말하기). 한 번 하면 끝난다. */
		Interact,
	};

	/** 이번 프레임의 판단에 쓰는 것: 모델들과 내 캐릭터의 지금. 좌표는 패킷의 단위다. */
	struct FIntentFrame
	{
		const FWorldState& World;
		FCombatState& Combat;
		const FFieldMap& Field;
		const MmoData::FGameData& Data;
		FMoveSender& MoveSender;
		const FParty* Party;
		int32_t X;
		int32_t Z;
		uint32_t Yaw;
		/** 걷고 있다(속도가 있음). Move의 움직이는 중 표시다(54). */
		bool bWalking;
		/** 기절해 있다(걷지 않고 행동을 보내지 않음). */
		bool bStunned;
		double NowSeconds;
	};

	/** 이번 프레임에 컨트롤러가 할 일. 적힌 차례대로 한다. */
	struct FIntentStep
	{
		/** 캐릭터를 바로 세운다(시전 시간이 있는 스킬을 보냄. 세운 자리에서 해야 다음 Move가 시전을 취소하지 않음). */
		bool bStopNow = false;
		/** 차례대로 보낼 패킷(밀린 위치의 Move가 행동보다 앞). */
		std::vector<portfolio::mmo::Packet> Packets;
		/** 상호작용의 거리 안에 섰다: 이 일을 한다. */
		std::optional<FInteractTarget> Act;
		/** 걸을 방향(x, z의 단위 벡터). 걷지 않으면 비어 있다. */
		std::optional<std::pair<double, double>> Direction;
		/** 이번 프레임에 길의 끝에 닿았다. */
		bool bArrived = false;
	};

	/**
	 * 하려는 일 하나(EIntent)와 그 길. 일을 바꾸는 곳은 명령들과 Update뿐이고, 일이 바뀌면 앞의 일의 길과 상호작용이 함께 없어진다
	 * (전에는 컨트롤러의 bEngaged, FInteraction, 경로, 목표 자리가 따로 있어 서로를 끄는 줄이 흩어져 있었다).
	 * 누른 스킬은 FCombatState가 가진다: 스킬은 하려는 일 위에 잠깐 얹히고(공격하러 가던 중이면 스킬을 보낸 뒤 이어 감), 상호작용하러 가는 동안은 기다린다.
	 */
	class FPlayerIntent
	{
	public:
		EIntent Kind() const { return Current; }

		/** 하려는 일이 없고 걷던 길도 없다. */
		bool IsIdle() const { return Current == EIntent::None && Follower.IsDone(); }

		/** 따라가는 길의 꺾이는 점(개발용 표시). */
		const std::vector<FPoint>& Path() const { return Points; }

		/** 하던 일과 길, 누른 스킬을 버린다(죽음, 가까워지지 못한 자동 사냥의 대상). */
		void Stop(FCombatState& Combat);

		/** 손으로 움직인다: 하던 일과 길을 버리되, 앞 스킬이 끝나기를 기다리는 스킬은 남긴다. */
		void Steer(FCombatState& Combat);

		/**
		 * 땅의 자리까지 걷는다. 하던 일과 누른 스킬을 버린다. 대상은 그대로다.
		 * 길이 없으면(막힌 곳을 누름) 하던 일을 그대로 두고 false다.
		 */
		bool WalkTo(const FFieldMap& Field, FPoint From, FPoint To, FCombatState& Combat);

		/** WalkTo와 같되, 그 자리에 NPC가 있으면 보이는 때부터 그 NPC와 상호작용하러 간다(겹쳐 서지 않고 앞에 서서 말함). */
		bool WalkToGoal(const FFieldMap& Field, FPoint From, FPoint To, FCombatState& Combat);

		/**
		 * 대상을 고른다(0이면 푼다). 공격하러 가던 것, 상호작용하러 가던 것, 누른 스킬을 그만두고 선다. 땅으로 걷던 것은 이어 걷는다.
		 * 공격 중이었으면 보낼 AttackStop을 낸다.
		 */
		std::optional<portfolio::mmo::Packet> SelectTarget(uint32_t Id, FCombatState& Combat, const FWorldState& World);

		/**
		 * 대상에게 공격하러 간다(길은 다음 Update가 찾음). 칠 수 없는 대상이면(플레이어인데 강제 공격이 꺼짐. 44) 하던 일만 그만둔다.
		 * 누른 스킬은 그대로다(스킬을 보낸 뒤 공격을 잇는다).
		 */
		void Engage(const FWorldState& World, FCombatState& Combat, const FParty* Party);

		/** 서버가 공격을 거절했다: 공격하러 가던 일을 그만둔다(그대로 두면 거절을 끝없이 되풀이함). 진행 중인 일 때문이면 이어 간다. */
		void Refuse(portfolio::mmo::FailReason Reason);

		/** 개체에게 상호작용하러 간다(길은 다음 Update가 찾음). 하던 일과 누른 스킬을 버린다. */
		void Interact(const FInteractTarget& Target, FCombatState& Combat);

		/**
		 * 이번 프레임에 할 일. 상호작용하러 가는 중이면 그것을, 아니고 누른 스킬이 있으면 스킬을, 아니면 공격하러 가기를 잇는다:
		 * 할 수 있는 자리(거리 안, 선이 트임)면 서서 보내고, 아니면 그 개체까지 길을 찾아 걷는다(개체가 1 m 넘게 옮기면 다시 찾음).
		 * 개체가 나갔거나 죽었거나 길이 없으면 그 일을 그만두고 선다.
		 */
		FIntentStep Update(const FIntentFrame& Frame);

		/** 개체에게 다가가는 길을 찾지 못한 적이 있다(자동 사냥이 그 개체를 후보에서 뺌. 40). 읽으면 지운다. */
		bool TakePathFailed();

		/** 길을 찾을 때마다 부른다(로그용): 출발, 도착, 꺾이는 점의 수(길이 없으면 −1), 닫은 칸 수. */
		std::function<void(FPoint From, FPoint To, int32_t PointCount, int32_t ClosedCells)> OnPath;

	private:
		/** 일을 바꾼다: 앞의 일의 길과 상호작용, 길을 찾은 때의 목표 자리를 버린다. */
		void Become(EIntent Next);

		/** From에서 To까지의 길을 찾아 Found에 담는다. */
		bool FindPath(const FFieldMap& Field, FPoint From, FPoint To);

		/**
		 * 개체의 자리(Target)까지 걷는다: 따라가는 길이 있고 길을 찾은 때부터 개체가 1 m 안에 있으면 그대로 따르고, 아니면 다시 찾는다.
		 * 길이 없으면 false다.
		 */
		bool Approach(const FIntentFrame& Frame, FPoint Target);

		void UpdateInteraction(const FIntentFrame& Frame, FIntentStep& Step);
		void UpdateSkill(const FIntentFrame& Frame, FIntentStep& Step);
		void UpdateEngagement(const FIntentFrame& Frame, FIntentStep& Step);

		EIntent Current = EIntent::None;
		/** 상호작용하러 가는 개체(Current가 Interact일 때만 있음). */
		FInteraction Interaction;
		/** 다가가는 길을 찾은 때의 개체 자리. 땅으로 걷는 길과 길이 없을 때는 비어 있다. */
		std::optional<FPoint> Goal;
		/** 필드로 처음 걸을 때 만든다(버퍼가 필드 크기라 한 번만). */
		std::optional<FPathFinder> Finder;
		/** WalkToGoal로 걷는 자리(Current가 Walk일 때만 있음). */
		std::optional<FPoint> TalkAt;
		FPathFollower Follower;
		std::vector<FPoint> Points;
		std::vector<FPoint> Found;
		bool bPathFailed = false;
	};
}
