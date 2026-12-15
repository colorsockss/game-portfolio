#pragma once

#include <optional>

#include "Data/GameData.h"
#include "Data/Strings.h"
#include "Protocol/MmoPackets.h"
#include "World/BossWatch.h"
#include "World/ChatLog.h"
#include "World/CombatState.h"
#include "World/FieldMap.h"
#include "World/Inventory.h"
#include "World/Party.h"
#include "World/QuestState.h"
#include "World/SkillBook.h"
#include "World/WorldState.h"

namespace MmoWorld
{
	/**
	 * 서버가 알려 준 것으로 채우는 클라이언트의 모델 전부. 패킷을 모델들에 반영하는 차례와 비우는 목록이 여기 한 곳에 있다
	 * (세션은 연결과 로그인만 맡는다). UE 없이 쓴다.
	 */
	struct FClientState
	{
		FWorldState World;
		/** 내 대상과 기본 공격, 전투 사건. */
		FCombatState Combat;
		FInventory Inventory;
		/** 내 창고(75). StorageOpen의 답(Storage)부터 채워진다. */
		FInventory Storage{ true };
		FSkillBook Skills;
		FChatLog Chat;
		FParty Party;
		FQuestState Quests;
		/** 예고된 범위와 나와 있는 보스(43). */
		FBossWatch Bosses;

		/**
		 * 서버의 패킷 하나를 반영한다. 차례가 규칙이다: 월드가 먼저(다른 모델이 개체와 서버 시계를 읽음), 채팅이 보스보다 먼저
		 * (보스의 등장과 죽음이 시스템 줄을 덧붙임), 전투가 마지막(대상이 죽거나 나갔는지를 반영된 월드에서 봄).
		 * 대상이 사라져 서버에 보낼 것(AttackStop)이 생기면 돌려준다.
		 */
		std::optional<portfolio::mmo::Packet> Apply(const portfolio::mmo::Packet& Packet, double NowSeconds, const FFieldMap* Field, const MmoData::FGameData& Data,
			const MmoData::FStrings& Strings);

		/** 월드와 그에 딸린 모델을 모두 비운다(보이던 개체는 나간 큐로 감). 채팅 기록은 bChat일 때만 비운다(다시 붙어 들어갔거나 캐릭터 선택으로 갈 때는 남김). */
		void Reset(bool bChat);
	};
}
