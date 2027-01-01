#pragma once

// 내 대상과 기본 공격, 스킬 쓰기와 쿨다운, 화면이 꺼내 갈 전투 사건, 따라가는 발사체와 서버가 옮기는 직선 발사체(엔진 없는 코드). Unity 클라이언트가 같은 구조를 C#으로 옮긴다.
// 서버의 패킷은 FWorldState에 먼저 반영(체력, 죽음, 효과, 진행 중인 일)한 뒤 여기에 넘긴다. 보낼 요청(AttackStart, AttackStop, UseSkill)은
// 함수가 돌려주고 부르는 쪽이 보낸다.
#include <cstdint>
#include <optional>
#include <unordered_map>
#include <vector>

#include "Data/GameData.h"
#include "Protocol/MmoPackets.h"
#include "World/Cooldowns.h"
#include "World/FieldMap.h"
#include "World/MoveSender.h"
#include "World/PathFinder.h"
#include "World/WorldState.h"

namespace MmoWorld
{
	class FParty;

	enum class ECombatEventKind : uint8_t
	{
		/** 공격 동작의 시작(AttackSwing, 또는 내 첫 공격의 예측). */
		Swing,
		/** 피해(Damaged). 체력은 이미 개체에 반영했다. */
		Damage,
		/** 죽음(Died). 죽음 표시는 이미 개체에 반영했다. */
		Death,
		/** 부활(Revived). 체력과 죽음 표시는 이미 개체에 반영했다. */
		Revive,
		/** 스킬 동작의 시작(SkillUsed, 또는 내 스킬의 예측). Skill이 스킬이고 Attacker가 시전자다. */
		Skill,
		/** 진행 중인 일의 시작(Progress). Target이 그 개체, Skill이 종류에 따른 번호(시전은 Skills)다. 끝나는 틱이 지나면 화면이 끝낸다. */
		ProgressStart,
		/** 진행 중인 일이나 내 스킬의 예측이 끊김(ProgressCancelled, 기다리던 스킬의 실패). Target이 그 개체, Skill이 끊긴 내 예측의 번호(아니면 0)다. */
		Interrupt,
		/** 기절이 걸림(EffectApplied). Target이 그 개체다. 서버가 그 개체의 아직 맞지 않은 공격과 스킬을 버렸다. */
		Stun,
	};

	/** 화면이 받은 순서대로 그릴 사건. 공격자 번호 0은 받지 않은 개체다(개체를 찾지 않고 대상 쪽만 그린다). */
	struct FCombatEvent
	{
		ECombatEventKind Kind = ECombatEventKind::Swing;
		uint32_t Attacker = 0;
		uint32_t Target = 0;
		uint32_t Damage = 0;
		bool bCritical = false;
		/** 내가 주거나 받은 것(피해 숫자는 이것만 띄운다). */
		bool bMine = false;
		/** Skill, ProgressStart의 번호. Damage에서는 직선 발사체가 준 피해일 때만 그 스킬의 번호다. */
		uint32_t Skill = 0;
		/** 내 시전 예측이 보낸 대상. Progress에는 이 번호가 없어 다른 시전의 대상은 추측하지 않는다. */
		uint32_t CastTarget = 0;
	};

	/** 누른 스킬을 지금 할 일. Approach면 Goal(대상의 자리)까지 걷고, Fire면 FireSkill로 보낸다. */
	struct FSkillStep
	{
		enum class EKind : uint8_t { None, Approach, Fire };
		EKind Kind = EKind::None;
		FPoint Goal;
	};

	/** 스킬을 보낼 때의 패킷(차례대로 보냄). bStop이면 보내기 전에 걷던 경로를 버리고 캐릭터를 세운다(시전 시간이 있는 스킬). */
	struct FSkillFire
	{
		bool bStop = false;
		std::vector<portfolio::mmo::Packet> Packets;
	};

	/** 대상을 따라가는 발사체 하나(마법사의 기본 공격, 원거리 몬스터). 좌표는 패킷의 단위다. */
	struct FProjectile
	{
		/** 이 연결 안에서 발사체마다 다른 번호(화면이 이펙트를 이어 붙임). 서버에는 없는 번호다. */
		uint32_t Id = 0;
		uint32_t Attacker = 0;
		uint32_t Target = 0;
		/** 나가는 때(내 시간, 초): AttackSwing을 받은 때 + 타격까지의 시간. */
		double LaunchSeconds = 0;
		/** 닿는 때(내 시간, 초). 서버가 공격을 시작한 때의 거리로 정한 타격 틱과 같다. 대상이 달아나거나 다가와도 피해와 함께 닿는다. */
		double HitSeconds = 0;
		bool bLaunched = false;
		double X = 0;
		double Z = 0;
		/** 그 프레임에 발사체가 따라간 대상의 보간 위치. 화면에서 방향을 다시 추정하지 않는다. */
		double TargetX = 0;
		double TargetZ = 0;
		double LastSeconds = 0;
		/** 속도(단위/초). */
		double Speed = 0;
	};

	/** 서버가 옮기는 직선 발사체 하나(83). ProjectileLaunched가 실은 나간 자리와 틱에서 계산하고, 쏜 쪽을 그린 자리나 받은 때로 어림하지 않는다. */
	struct FLineProjectile
	{
		/** 서버가 매긴 번호(ProjectileEnded가 가리킴). 따라가는 발사체의 번호와는 다른 공간이다. */
		uint32_t Id = 0;
		uint32_t Caster = 0;
		int32_t X = 0;
		int32_t Z = 0;
		uint32_t Tick = 0;
		uint32_t Yaw = 0;
		/** 속도(좌표 단위/초). */
		uint32_t Speed = 0;
		/** 쏜 스킬(쏜 쪽이 나가기 전에 마지막으로 쓴 것. SkillUsed를 받지 못했으면 0). */
		uint32_t Skill = 0;
		/** 그 스킬이 겨눈 개체(없으면 0). 살아 있으면 서버는 이것만 맞힌다. */
		uint32_t Target = 0;

		/** 서버 틱 ServerTick(어림한 소수 틱)에 그릴 자리: 나간 자리 + 방향 × 속도 × (ServerTick − 나간 틱). 나간 틱 전이면 나간 자리다. */
		FPose At(double ServerTick) const;
	};

	/** 개체가 마지막으로 쓴 스킬과 겨눈 개체(없으면 0). */
	struct FLastSkill
	{
		uint32_t Skill = 0;
		uint32_t Target = 0;
	};

	class FCombatState
	{
	public:
		/** 내 대상(0이면 없음). 고르는 것은 클라이언트 안의 일이다. */
		uint32_t Target() const { return TargetId; }

		/** 서버에 AttackStart를 보낸 뒤 공격 중이다(AttackStop, 공격의 ActionFailed, 대상을 풀거나 바꿈으로 끝남). */
		bool IsAttacking() const { return bAttacking; }

		/** 내 첫 공격의 동작을 AttackStart를 보낼 때 미리 시작했고 그 공격의 AttackSwing을 아직 받지 않았다. */
		bool IsPredicted() const { return bPredicted; }

		/** 강제 공격(44). PC는 Ctrl을 누르는 동안, 모바일은 HUD의 버튼이 켠다. 켜져 있으면 UseSkill에 표시를 싣는다. */
		bool IsForceAttack() const { return bForceAttack; }
		void SetForceAttack(bool bOn) { bForceAttack = bOn; }

		/**
		 * 대상(Id)을 기본 공격하거나 그에게 피해·상태 이상 스킬을 써도 되는가(44): 플레이어와 남의 소환수(95)는 강제 공격이 켜져 있어야 한다. 아니면 false이고
		 * "강제 공격을 켜야 함" 알림을 쌓는다(TakeForceNotice). 내 소환수와 파티원의 소환수는 늘 거짓이고(알림 없음), 몬스터와 모르는 개체는 늘 참이다.
		 */
		bool MayAttack(const FWorldState& World, uint32_t Id, const FParty* Party = nullptr);

		/** 지난번에 꺼낸 뒤로 강제 공격이 꺼져 있어 플레이어를 치지 못한 적이 있다(HUD가 알림을 한 번 띄움). */
		bool TakeForceNotice() { const bool bNotice = bForceNotice; bForceNotice = false; return bNotice; }

		/**
		 * 대상을 고른다(0이면 푼다). 공격 중에 풀거나 다른 대상으로 바꾸면 공격을 끝내고 AttackStop을 돌려준다. 내 소환수(95)가 있으면 공격 중이 아니어도
		 * 대상이 풀리거나 바뀔 때 AttackStop을 돌려준다(소환수가 풀린 대상을 계속 치지 않게).
		 */
		std::optional<portfolio::mmo::Packet> SetTarget(uint32_t Id, const FWorldState& World);

		/** 대상을 공격하기 시작한다(다가간 뒤, 밀린 위치를 보낸 뒤). 이미 공격 중이거나 내가 죽어 있으면 nullopt. 지난 공격의 간격과 쓴 스킬의 동작이 지났으면 내 공격 동작을 미리 쌓는다. */
		std::optional<portfolio::mmo::Packet> StartAttack(const FWorldState& World, double NowSeconds);

		/** 공격을 멈춘다. 공격 중이 아니었으면 nullopt. */
		std::optional<portfolio::mmo::Packet> StopAttack();

		/**
		 * 서버의 패킷 하나를 반영한다(FWorldState에 먼저 반영한 뒤). 사건을 쌓고, 따라가는 발사체를 만들고, 대상이 죽거나 나가면 대상을 푼다
		 * (공격 중이었으면 AttackStop을 돌려줌). NowSeconds는 받은 때(단조 증가하는 내 시간, 초)다.
		 */
		std::optional<portfolio::mmo::Packet> Apply(const portfolio::mmo::Packet& Packet, const FWorldState& World, const MmoData::FGameData& Data, double NowSeconds);

		/** 지난번에 꺼낸 뒤로 쌓인 사건(받은 순서). */
		std::vector<FCombatEvent> TakeEvents();

		/**
		 * 지난번에 꺼낸 뒤로 쌓인 알림(실패한 요청의 이유, 받은 순서). 화면이 MmoWorld::FailMessage의 글로 알림 층에 띄운다.
		 * 쌓는 것: 모든 ActionFailed, 내 ProgressCancelled 가운데 "취소됨"이 아닌 것(끝나는 틱의 확인에서 걸림), 보내기 전에 걸린 스킬 누르기.
		 */
		std::vector<portfolio::mmo::FailReason> TakeNotices();

		/** 보내기 전에 걸린 요청의 이유를 알림으로 쌓는다(필요 레벨이 모자란 채집물. 47). */
		void Notify(portfolio::mmo::FailReason Reason) { Notices.push_back(Reason); }

		/**
		 * 발사체를 NowSeconds까지 옮긴다: 나갈 때가 된 것은 화면이 공격자를 그리는 자리(FWorldState::DrawnPose)에서 나가고, 나간 것은 대상을 그리는
		 * 자리 쪽으로 간다. 닿거나 대상이 없으면 지운다.
		 */
		void UpdateProjectiles(const FWorldState& World, double NowSeconds);

		const std::vector<FProjectile>& Projectiles() const { return Flying; }

		/** 날고 있는 직선 발사체(ProjectileLaunched부터 ProjectileEnded나 쏜 쪽의 나감까지). */
		const std::vector<FLineProjectile>& LineProjectiles() const { return Lines; }

		/** 대상에게 쓰는 스킬인가(단일 피해, 상태 이상, 대상 중심의 범위 피해). 아니면 그 자리에서 쓴다(대상이 있어도 다가가지 않음). */
		static bool TargetsOther(const portfolio::mmo::data::SkillsRow& Skill);

		/** 스킬이 맞는 연출을 두는 개체: 대상에게 쓰는 스킬과 파티원에게 쓴 회복·강화는 대상, 그 자리에서 쓰는 스킬은 시전자. */
		static uint32_t EffectAnchor(const portfolio::mmo::data::SkillsRow& Skill, uint32_t Caster, uint32_t Target, const FWorldState& World, const FParty& Party);

		/** 서버가 옮기는 직선 발사체로 나가는 스킬인가(발사체의 속도가 있음, 83). 대상이 없어도 쓰고, 있으면 다른 대상 스킬처럼 다가간다. */
		static bool Launches(const portfolio::mmo::data::SkillsRow& Skill);

		/**
		 * 퀵슬롯의 스킬을 누른다: 죽음, 기절, 진행 중(내 다른 스킬은 아님), 쿨다운, 마나, 대상(직선 발사체가 아닌 대상 스킬)을 먼저 보고, 통과하면 그 스킬을
		 * 기다리게 둔다(내 스킬이 끝난 뒤 UpdateSkill이 이어 감. 마지막에 누른 하나만 남음). 어긋나면 그 이유이고 아무것도 보내지 않으며, 이유를 알림으로 쌓는다. 대상에게 쓰는 스킬의 대상이 플레이어인데
		 * 강제 공격이 꺼져 있으면 "공격할 수 없는 대상"이고 그 대신 강제 공격의 알림을 쌓는다(44. 회복·강화와 자기 중심의 범위 스킬은 상관없음).
		 */
		portfolio::mmo::FailReason PressSkill(uint32_t SkillId, const FWorldState& World, const MmoData::FGameData& Data, double NowSeconds);

		/** 누른 스킬이 기다리는가(다가가는 중 포함). */
		uint32_t PendingSkill() const { return Pending; }

		/**
		 * 내 동작이 아직 끝나지 않았다: 스킬의 답을 기다리거나, 시전 중이거나, 스킬의 동작 시간이 남았거나, 시작한 평타가 아직 무기를 떠나지 않았거나,
		 * 지금 보낸 스킬이 닿기 전에 서버가 다음 평타를 시작한다.
		 * 그동안 누른 스킬은 기다렸다가 끝나면 나간다(평타를 끊으면 동작은 스킬로 바뀌고 평타의 화살만 따로 나감).
		 */
		bool IsActing(const FWorldState& World, double NowSeconds) const;

		/** 잰 왕복 지연(초). 매 프레임 바꾼다. */
		void SetRoundTrip(double Seconds) { RoundTripSeconds = Seconds; }

		/** 누른 스킬이 기다리거나 보낸 스킬의 답을 기다리는 중이다(자동 사냥이 기다림. 40). */
		bool IsSkillBusy() const { return Pending != 0 || Awaiting != 0; }

		/** 누른 스킬을 그만둔다(대상을 바꿈, 다른 일을 시작함). */
		void CancelSkill() { Pending = 0; bRetry = false; }

		/** 손으로 움직이면 스킬을 쓰러 다가가던 것을 그만둔다. 앞 스킬이 끝나기를 기다리는 스킬은 남는다(움직이며 싸울 때 이어 쓰기가 끊기지 않게). */
		void CancelApproach()
		{
			if (!bQueued)
			{
				CancelSkill();
			}
		}

		/**
		 * 누른 스킬을 (X, Z)에서 할 일: 그 자리에서 쓰는 스킬은 Fire. 대상에게 쓰는 스킬은 지금 자리에서 칠 수 있으면(사거리, 선, 몬스터면 안전 지대 밖)
		 * Fire, 아니면 Approach. 대상이 없어지거나 죽었으면 그만두고 None이다. 직선 발사체의 스킬은 살아 있는 대상이 없으면 바로 Fire다.
		 */
		FSkillStep UpdateSkill(const FWorldState& World, const FFieldMap& Field, const MmoData::FGameData& Data, int32_t X, int32_t Z, const FParty* Party = nullptr);

		/**
		 * 누른 스킬을 보낸다: 시전 시간이 있으면 캐릭터를 세우고 밀린 위치를 먼저 보내며(Sender.Flush. 선 것이라 움직이는 중 표시는 끔), 쥐고 있던 이동 입력을 놓을 때까지 무시한다.
		 * 직선 발사체의 스킬도 밀린 위치와 방향을 먼저 보낸다(대상이 없으면 서버가 보는 쪽으로 쏨). 대상은 살아 있을 때만 싣는다.
		 * 시전 시간이 없으면 쿨다운을 미리 돌린다. 내 동작(시전이면 ProgressStart, 아니면 Skill)을 미리 쌓고 답을 기다린다.
		 * 강제 공격이 켜져 있으면 표시를 싣는다(44). 기다리는 동안 쿨다운이 돌거나 마나가 모자라게 됐으면 그 이유를 알리고 보내지 않는다.
		 */
		FSkillFire FireSkill(const FWorldState& World, const MmoData::FGameData& Data, FMoveSender& Sender, int32_t X, int32_t Z, uint32_t Yaw, bool bMoving, double NowSeconds);

		/** 이번 프레임의 이동 입력을 써도 되는가. 시전 시간이 있는 스킬을 보낼 때 쥐고 있던 입력은 한 번 없어질 때까지 막는다. */
		bool AllowMove(bool bHasInput);

		/** 내 스킬의 쿨다운. */
		const FCooldowns& Cooldowns() const { return SkillCooldowns; }

		/** 월드를 떠날 때 비운다. */
		void Reset();

		/** 받은 개체 가운데 살아 있는 몬스터에서 (X, Z)에 직선거리가 가장 가까운 것. 없으면 0. */
		static uint32_t NearestEnemy(const FWorldState& World, int32_t X, int32_t Z);

		/** (X, Z)에서 대상을 칠 수 있는가: 사거리 안이고 선이 트였으며, 대상이 몬스터면 내 자리가 안전 지대 밖이다(안에서는 CanAttack이 거짓). */
		static bool CanStrikeFrom(const FFieldMap& Field, int32_t X, int32_t Z, const FEntity& Target, double RangeMeters);

		/** 개체의 기본 공격(사거리 m, 타격까지의 시간 ms, 발사체 속도 m/s(없으면 0), 공격 간격 ms). 플레이어는 Classes, 몬스터는 Monsters. 모르는 개체면 nullopt. */
		struct FAttack
		{
			double RangeMeters = 0;
			uint32_t HitDelayMs = 0;
			double ProjectileSpeed = 0;
			uint32_t IntervalMs = 0;
		};
		static std::optional<FAttack> AttackOf(const portfolio::mmo::EntityEnter& Info, const MmoData::FGameData& Data);

	private:
		/** 답을 기다리던 스킬을 접는다. 서버는 발동하기 전에 죽거나 기절한 스킬을 답 없이 버린다. */
		void DropAwaiting(uint32_t Me);

		/** 쏜 쪽이 죽거나 기절해 서버가 버린, 대상을 따라가는 발사체를 지운다. */
		void DropShots(uint32_t Attacker);

		void Release(std::optional<portfolio::mmo::Packet>& Stop, const FWorldState& World);

		/** PressSkill의 확인(보내기 전에 걸리는 이유). */
		portfolio::mmo::FailReason CheckSkill(uint32_t SkillId, const FWorldState& World, const MmoData::FGameData& Data, double NowSeconds) const;

		uint32_t TargetId = 0;
		bool bAttacking = false;
		bool bPredicted = false;
		/** 서버가 내 다음 공격을 시작할 수 있는 때(내 시간, 초). 멈추거나 대상을 바꿔도 남는다. */
		double NextSwingSeconds = 0;
		/** 시작한 내 평타가 맞거나 발사체가 나가는 때(내 시간, 초). */
		double SwingHitSeconds = 0;
		double RoundTripSeconds = 0;
		uint32_t Self = 0;
		/** 누른 스킬(0이면 없음)과, 보내고 답(SkillUsed, Progress, 실패)을 기다리는 스킬. */
		uint32_t Pending = 0;
		/** Pending이 앞 스킬이 끝나기를 기다린다(아직 쓰러 가지 않았음). */
		bool bQueued = false;
		/** 대상을 잡고 누른 스킬이다. */
		bool bAimed = false;
		uint32_t Awaiting = 0;
		/** 누른 스킬이 "사거리 밖"으로 거절되면 한 번은 버리지 않고 다시 쓴다. 그 사이 대상을 바꾸거나 움직이면 거짓이 된다. */
		bool bRetry = false;
		/** 사거리보다 이만큼(m) 안쪽까지 다가가서 쓴다. 누른 자리가 이미 사거리 안이면 0이다. */
		double Inside = 0;
		/** 내가 시전 중인 스킬(0이면 없음)과, 마지막으로 쓴 스킬의 동작이 끝나는 서버 틱. */
		uint32_t Casting = 0;
		uint32_t ActionEndTick = 0;
		/** 마지막으로 준 발사체 번호. */
		uint32_t LastProjectile = 0;
		/** 시전 시간이 있는 스킬을 보낼 때 쥐고 있던 이동 입력을 놓을 때까지 막는다. */
		bool bHoldMove = false;
		bool bForceAttack = false;
		bool bForceNotice = false;
		FCooldowns SkillCooldowns;
		std::vector<FCombatEvent> Events;
		std::vector<portfolio::mmo::FailReason> Notices;
		std::vector<FProjectile> Flying;
		std::vector<FLineProjectile> Lines;
		/** 쏜 쪽마다 마지막 SkillUsed의 스킬. ProjectileLaunched에는 스킬 번호가 없다. */
		std::unordered_map<uint32_t, FLastSkill> LastSkills;
	};
}
