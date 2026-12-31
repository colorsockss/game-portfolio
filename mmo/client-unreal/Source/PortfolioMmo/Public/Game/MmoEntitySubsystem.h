#pragma once

#include "CoreMinimal.h"
#include "Engine/StreamableManager.h"
#include "Subsystems/WorldSubsystem.h"
#include "World/BossWatch.h"
#include "World/CombatState.h"
#include "World/DrawSelection.h"
#include "World/Inventory.h"
#include "World/PathFinder.h"

#include "MmoEntitySubsystem.generated.h"

enum class EMmoCue : uint8;
class AStaticMeshActor;
class AMmoFxActor;
class UMmoCueSubsystem;
class UMmoGroundContacts;
class UMmoSession;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class USkeletalMeshComponent;
class UStaticMeshComponent;
class UMmoSwordWake;
class UMmoEntityVisuals;
struct FMmoEntityVisual;

namespace portfolio::mmo
{
	class EntityEnter;
}

/** 같은 상태의 종료 시각만 갱신된 경우에도 표시는 하나만 유지한다. */
struct FMmoConditionMark
{
	uint32 EndTick = 0;
	TWeakObjectPtr<AMmoFxActor> Effect;
	void Clear();
};

/** 바람살의 두 번째 섬광. 서버가 보낸 첫 화살의 직선 위에서만 짧게 보인다. */
struct FMmoArrowEcho
{
	FVector Start = FVector::ZeroVector;
	FVector Direction = FVector::ZeroVector;
	double Speed = 0.;
	/** 첫 화살과 같은 곳으로 난다(AMmoFxActor::Goal). */
	FVector2D Goal = FVector2D(800., 0.);
	TWeakObjectPtr<AMmoFxActor> Arrow;
};

/** 놓는 순간 먼저 띄우는 직선 탄. 서버의 탄이 오면 그것이 이어받는다. */
struct FMmoEarlyShot
{
	double At = 0.;
	uint32 Skill = 0;
	uint32 Target = 0;
	/** 초당 cm. */
	double Speed = 0.;
	FVector Start = FVector::ZeroVector;
	FVector Direction = FVector::ZeroVector;
};

/**
 * 개체 하나를 그리는 것(112): 액터와 그 액터에 딸린 그리기 상태. 개체가 들어올 때 만들고 나갈 때 통째로 지운다.
 * 전에는 개체 번호를 키로 하는 맵 열 개였다(나갈 때 맵마다 지웠고, 하나를 빠뜨리면 같은 번호로 다시 들어온 개체에 옛 값이 남음).
 */
USTRUCT()
struct FMmoEntityView
{
	GENERATED_BODY()

	UPROPERTY()
	TObjectPtr<AActor> Actor;

	/** 모습을 입혔으면 그 표현 줄(UMmoEntityVisuals의 줄을 가리킴). 자리 표시면 nullptr. */
	const FMmoEntityVisual* Look = nullptr;

	/** 플레이어의 손에 붙인 무기(34)와 마지막으로 그린 입은 무기(아이템 번호. 그린 적이 없으면 비어 있음). */
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Weapon;
	TOptional<uint32> ShownWeapon;

	UPROPERTY()
	TObjectPtr<UMmoSwordWake> SwordWake;

	FMmoConditionMark Snare;
	FMmoConditionMark Vines;
	FMmoConditionMark Stars;
	/** 내 캐릭터에게 걸린 공격력과 방어력 강화. */
	FMmoConditionMark Might;
	FMmoConditionMark Guard;
	/** 냉기에 느려진 동안 몸에 앉은 서리(0–1). */
	float Frost = 0.f;
	/** 느려진 동안 종아리까지 묻는 늪물(0–1). */
	float Mire = 0.f;
	/** 별빛 관통을 준비하는 동안만 들고 있는 두 고리. 발사 뒤에는 이펙트의 수명만 남는다. */
	TWeakObjectPtr<AMmoFxActor> StarLens;
	TOptional<FMmoArrowEcho> ArrowEcho;
	TOptional<FMmoEarlyShot> EarlyShot;

	/** 트는 공격·스킬이 맞는 때와 덮어도 되는 때(초), 그때까지 기다리는 다음 동작(스킬 0이면 평타)의 시작·맞는 때. */
	double StrikeAt = 0.0;
	double BusyUntil = 0.0;
	TOptional<uint32> NextStrike;
	double NextStart = 0.0;
	double NextStrikeAt = 0.0;

	/** 동작 동안 대상 쪽으로 돌려 그린다: 대상(0이면 없음)과 끝나는 때(초). */
	uint32 FaceTarget = 0;
	double FaceUntil = 0.0;
	/** 내 제자리 공격 시작점(cm). 시전이 끝난 뒤에는 적을 따라 돌지 않고 마지막 방향만 유지한다. */
	TOptional<FVector2D> AttackOrigin;
	/** 마법사가 지팡이 평타에 이어 왼손으로 쏠 수 있는 마지막 시각(초). */
	double PalmAttackUntil = 0.0;

	/** 메시가 바라보는 월드 방향(도). 고정 NPC는 손님을 향하고, 전투원은 액터 방향으로 돌아오면 비운다. 그리기만 바꾸고 액터와 보내는 Move의 방향은 그대로다. */
	TOptional<float> MeshWorldYaw;
	/** 주인의 실루엣과 겹칠 때의 정령 표시 오프셋(cm). */
	TOptional<float> SummonSlide;
	/** 소환수가 이펙트와 함께 드러나는 동안 그 주문이 발동한 때(초). 시야에 걸어 들어온 소환수는 비어 있다. */
	TOptional<double> BornAt;
	/** 가까운 일반 몬스터가 겹칠 때의 표시 위치 보정. 서버의 월드 모델에는 넣지 않는다. */
	FVector CrowdShift = FVector::ZeroVector;
	FVector CrowdGoal = FVector::ZeroVector;
	/** 선택하지 않은 짐승도 다음 공격 전에 머리를 다시 들이밀지 않게 한다. */
	double HoldSpacingUntil = 0.;

	/** 번쩍임에 덮는 머티리얼(파라미터 Flash를 줄임)과 끝나는 때(초. 번쩍이지 않으면 비어 있음). */
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> FlashMaterial;
	TOptional<double> FlashUntil;
	float FlashPeak = 0.f;
	/** 섬광 뒤에 스킬의 색으로 식는 시간(초. 평타면 0)과 그 색. */
	double GlowSeconds = 0.;
	FLinearColor Glow = FLinearColor::Transparent;
	/** 이 개체가 쓴 스킬과, 그 스킬의 피해로 보는 마지막 때(초). 피해 사건에는 직선 발사체의 스킬만 번호가 실린다. */
	uint32 StrikingSkill = 0;
	double StrikingUntil = 0.;

	/** 보이는 정도(0 안 보임 ~ 1 다 보임). 처음 그리기 전에는 비어 있고, 내 캐릭터는 쓰지 않는다(59). */
	TOptional<float> Shown;

	/** 지금 그림자를 드리우는지(바뀔 때만 컴포넌트를 고침). */
	TOptional<bool> bCastsShadow;

	/** 시전 동작을 트는 동안 그 시전이 끝나는 서버 틱(틀지 않으면 비어 있음). */
	TOptional<uint32> CastEnd;

	/** 채집이나 제작을 하는 동안 손놀림의 종류(EMmoCue::Work의 키), 손이 닿는 자리, 다음 손놀림의 때. */
	TOptional<int32> Work;
	FVector WorkPoint = FVector::ZeroVector;
	double NextWork = 0.;

	/** 그 시전의 연출(104. 시전이 끝나거나 끊기거나 개체가 나가면 흐리고 끝냄): 발밑의 문양과 손에 모이는 빛. */
	TWeakObjectPtr<AMmoFxActor> ChargeSeal;
	TWeakObjectPtr<AMmoFxActor> ChargeFocus;
	/** 시전이 끝난 순간 손에 모은 불이 있던 곳. 불덩이가 여기서 떠난다. */
	TOptional<FVector> ThrownFrom;
};

/** 펫 하나를 그리는 것(96): 액터(AMmoEntityActor. 표에 그 펫의 줄이 없으면 자리 표시 구)와 그린 자리. */
USTRUCT()
struct FMmoPetView
{
	GENERATED_BODY()

	UPROPERTY()
	TObjectPtr<AActor> Actor;

	MmoWorld::FPoint Point;
	FVector Detour = FVector::ZeroVector;
	uint32 PetId = 0;
	float Flight = 0.f;
	bool bCastsShadow = false;
};

/**
 * 월드 모델(FWorldState)의 개체를 액터로 그린다. 프레임마다 나간 개체의 액터를 지우고, 들어온 개체의 액터를 만들고,
 * 다른 개체의 액터를 보간한 자리(RenderTick)에 놓는다. 내 개체는 AMmoCharacter로 만들어 플레이어 컨트롤러에 붙이고 자리는 건드리지 않는다.
 * 액터마다 틱을 돌리지 않고 여기서 한 번에 갱신한다.
 * 모습은 표현 표(UMmoEntityVisuals)의 (종류, 키) 줄이다. 첫 시야의 캐릭터 외형을 함께 불러오고 이동 중 처음 보는 줄은 비동기로 불러온다. 그동안 자리 표시 메시를 보이며,
 * 다 불러오기 전에 개체가 나갔으면 결과를 버린다. 한 번 불러온 줄은 메모리에 남아 다음 개체에는 바로 입힌다.
 * 전투 모델(FCombatState)의 사건을 받은 순서대로 꺼내 공격·피격 동작을 틀고 OnCombatEvent로 알린다(피해 숫자는 이름표 층이 그림).
 * 기본 공격의 발사체는 표현 표에 화살이 있으면 그 메시와 잔상을, 없으면 연출 표의 반복 효과를 쓴다.
 * 다른 플레이어는 품질 단계의 그릴 캐릭터 수까지만 그린다(59. MmoWorld::FDrawSelection). 들어오고 나가는 개체와 그릴 캐릭터에 들고 빠지는 플레이어는
 * 0.3초 동안 서서히 나타나고 사라지며(개체 머티리얼의 디더 마스크), 다 사라진 개체는 액터를 감춰 그리지 않는다. 그림자는 품질 단계대로 드리운다.
 */
UCLASS()
class UMmoEntitySubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	/** 동작에 따라 흔들리지 않는 기준 키(cm). */
	double BodyHeight(uint32 Id) const;

	/** 내가 시전한 스킬이 이 개체에 접근하는 동안만 위치와 반경을 준다. */
	bool IncomingSpell(uint32 Id, FVector& Center, double& Radius) const;

	/** 첫 시야에 요청한 외형들이 모두 준비됐는지 확인한다. */
	bool EntryReady() const { return !EntryLook || EntryLook->HasLoadCompleted(); }

	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	/** 개체 번호의 액터(내 캐릭터 포함). 아직 만들지 않았으면 nullptr. */
	AActor* FindActor(uint32 Id) const
	{
		const FMmoEntityView* View = Views.Find(Id);
		return View ? View->Actor.Get() : nullptr;
	}

	DECLARE_MULTICAST_DELEGATE_OneParam(FOnCombatEvent, const MmoWorld::FCombatEvent&);

	/** 전투 사건(받은 순서). 동작을 튼 뒤에 알린다. */
	FOnCombatEvent OnCombatEvent;

	DECLARE_MULTICAST_DELEGATE_OneParam(FOnGrowthEvent, const MmoWorld::FGrowthEvent&);

	/** 성장 사건(31: 얻은 경험치, 레벨 업). 레벨 업 이펙트와 내 레벨 업 소리를 튼 뒤에 알린다(알림은 HUD가 띄움). */
	FOnGrowthEvent OnGrowthEvent;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	/** 모습을 입힌 플레이어의 손에 입은 무기를 그린다(34). 구워진 무기는 감추고, 무기가 0이면 맨손이다. */
	void ShowWeapon(uint32 Id, AActor& Actor, uint32 ItemId);

	/** 액터에 개체의 모습을 입힌다(불러오는 중이면 자리 표시). */
	void ShowEntity(uint32 Id, AActor& Actor, const portfolio::mmo::EntityEnter& Info);

	/** 모습을 입힌 개체에 표현 줄의 동작(공격, 피격)을 튼다. */
	void PlayAction(uint32 Id, TSoftObjectPtr<UAnimSequence> FMmoEntityVisual::* Action, uint32 SkillId = 0, float From = 0.f);

	/** 평타(0)나 시전 없는 스킬의 동작을 튼다. 앞의 동작이 아직 맞지 않았으면 그 뒤에 이어 튼다(MmoStrikes). */
	void PlayStrike(uint32 Id, uint32 SkillId, double HitSeconds);

	/** 평타면 공격 동작을, 스킬이면 전용 동작이나 공통 동작을 From초부터 튼다. */
	void PlayBlow(uint32 Id, uint32 SkillId, float From);

	/** 발사체(되풀이하는 이펙트)와 대상의 원, 때가 된 스킬의 맞는 연출을 그린다. */
	void DrawCombat(const MmoWorld::FWorldState& World, MmoWorld::FCombatState& Combat);

	/** 가까운 일반 몬스터의 표시 간격을 정한다. */
	void SpaceMonsters(const MmoWorld::FWorldState& World, const MmoData::FGameData& Data, uint32 Target, double Now);

	void DrawConditions(uint32 Id, FMmoEntityView& View, const portfolio::mmo::EntityEnter& Info, const MmoData::FGameData& Data, double ServerTick);
	/** 느려진 몸에 서리(Frost)나 늪물(Mire)을 입히고 걷는다. SecondsLeft는 감속이 남은 시간(0이면 걷힘). */
	void DrawCoat(FMmoEntityView& View, float& Level, const TCHAR* Name, double SecondsLeft);

	/** 몸에 덮는 섬광과 서리의 재질. 처음 쓸 때 만들고, 연출 표가 아직 없으면 nullptr. */
	UMaterialInstanceDynamic* BodyOverlay(FMmoEntityView& View);

	/** 내가 든 무기의 강화 단계에 맞춘 빛. 늘 성공하는 +3까지는 없다(nullptr). */
	UMaterialInterface* AuraOf(const MmoWorld::FInventory& Inventory);

	/**
	 * 펫(96): 나와 있는 펫이 0이 아닌 플레이어마다 펫 액터를 두고 MmoWorld::NextPetPosition의 자리에 놓는다. 내 펫은 줍는 거리 안의
	 * 주울 수 있는 드롭 쪽을 향한다. 그래픽 품질 낮음에서는 남의 펫을 그리지 않는다. 충돌이 없어 누를 수 없다.
	 */
	void DrawPets(const MmoWorld::FWorldState& World, const MmoData::FGameData& Data, double ServerTick, float DeltaTime);

	/** 개발용(104): -MmoFxPreview=101,202,…면 스킬마다 차례로 그 연출(시전, 쓰기, 맞기)만 내 캐릭터 앞에서 튼다(전투 없이 확인). */
	void PreviewEffects(const MmoWorld::FWorldState& World, const MmoData::FGameData& Data);

	/** 보스의 예고된 범위(43): 바깥 원과, 피해를 주는 틱까지 차오르는 안쪽 원. 끝난 예고는 감춘다. */
	void DrawWarnings(MmoWorld::FBossWatch& Watch, const MmoWorld::FWorldState& World, const MmoData::FGameData& Data, double ServerTick);

	/**
	 * 그릴 캐릭터를 고치고(59), 개체마다 보이는 정도를 그릴 개체는 1로, 아닌 개체는 0으로 FadeSeconds 동안 옮겨 머티리얼에 넣는다. 0이면 액터를 감춘다.
	 * 시야에서 나간 액터는 사라진 뒤 지운다. 그림자는 품질 단계대로(끔, 내 캐릭터만, 가까운 캐릭터까지) 드리운다.
	 */
	void DrawFadesAndShadows(const MmoWorld::FWorldState& World, UMmoSession& Session, float DeltaTime, double Now);

	/** 개체가 죽어 있으면 쓰러진 자세로 둔다(모습을 입히거나 불러온 뒤). */
	void ShowDeadIfDead(uint32 Id, USkeletalMeshComponent& Mesh, UStaticMeshComponent& Placeholder, const FMmoEntityVisual* Row);

	/** 연출을 트는 곳(같은 월드). */
	UMmoCueSubsystem& Cues() const;

	/** 개체의 연출 표의 (종류, 키). 받지 않은 개체면 (0, 0)이라 그 때의 기본 줄을 쓴다. */
	TPair<int32, int32> CueKey(uint32 Id) const;

	/** 발사 직전 지팡이 수정이나 살촉에 모이는 빛. Shot은 시전 없이 쏘는 스킬이고, 제 색이 없으면 평타의 색이다. */
	void GatherLight(uint32 Id, float DelaySeconds, int32 Spell = 0, int32 Shot = 0);
	void ChargeSpell(uint32 Id, const AActor& Actor, int32 Spell, float Seconds);
	void PlayCast(uint32 Id, int32 Skill, const FRotator& Direction);

	/**
	 * 스킬 동작의 시작: 동작과 시전자의 연출(SkillCast)을 틀고, 타격까지의 시간 뒤에 맞는 연출(SkillHit)을 대상(그 자리에서 쓰면 시전자)에
	 * 튼다. 범위 스킬은 중심에 범위의 원을 잠깐 둔다.
	 */
	void ShowSkill(const MmoWorld::FCombatEvent& Event, const MmoData::FGameData& Data);

	/** 전용 동작은 시전 시작부터 한 번만 재생하고, 없으면 공통 시전 또는 발동 동작을 쓴다. */
	bool TrySkillMotion(uint32 Id, int32 SkillId, bool bAlreadyCast = false);

	/** 시전의 시작. 반복 동작만 종료 틱에 중단한다. */
	void StartCast(const MmoWorld::FCombatEvent& Event, const MmoWorld::FWorldState& World, const MmoData::FGameData& Data);

	/** 동작을 끊는다(시전의 끝, 취소, 내 스킬의 실패). */
	void StopAction(uint32 Id);

	/** 공격·스킬 동작 동안 행위자를 대상 쪽으로 돌려 그린다. 행위자나 대상을 받지 않았거나 같은 개체면 돌리지 않는다. */
	void FaceTarget(uint32 Attacker, uint32 Target, double Now);

	/** 돌려 그리는 메시의 방향을 대상 쪽(동작 동안)이나 서버의 방향(그 뒤)으로 옮기고, 끝난 번쩍임을 걷는다. */
	void DrawFacingAndFlashes(double Now, float DeltaTime, const MmoData::FGameData& Data, const AActor* Viewer, uint32 Selected);

	/** 맞은 개체를 0.1초 번쩍인다(보이는 메시에 번쩍임 머티리얼을 덮음). */
	void FlashHit(uint32 Id, uint32 Skill, double Now, float Peak);

	/** 바닥에 겹치는 전투 표시는 외곽, 진행도, 선택 표식 순으로 그린다. */
	AStaticMeshActor* SpawnMarker(const TCHAR* MaterialPath, int32 SortPriority);

	/** 윤곽선을 이 몸에 두른다. nullptr이면 감춘다. */
	void OutlineTarget(USkeletalMeshComponent* Body);

	/** 펫 액터를 만든다. 표에 그 펫의 줄이 있으면 모습을 입히고, 없으면 펫마다 색이 다른 작은 구다. 그림자는 드리우지 않는다. */
	AActor* SpawnPet(uint32 PetId, const FVector& Location);

	/** 개체 번호 → 그 개체의 액터(내 캐릭터 포함)와 그리기 상태. 들어올 때 만들고 나갈 때 통째로 지운다. */
	UPROPERTY()
	TMap<uint32, FMmoEntityView> Views;

	/** 모습을 입힌 개체의 표현 줄. 자리 표시이거나 없는 개체면 nullptr. */
	const FMmoEntityVisual* LookOf(uint32 Id) const
	{
		const FMmoEntityView* View = Views.Find(Id);
		return View ? View->Look : nullptr;
	}

	/** 표현 표. 처음 개체를 그릴 때 읽는다(소프트 참조만 있어 작음). */
	UPROPERTY()
	TObjectPtr<UMmoEntityVisuals> Visuals;

	/** 캐릭터 메시에 구워진 무기를 감추는 투명한 재질(피격 번쩍임의 재질을 0으로). */
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> HiddenWeaponMaterial;

	UPROPERTY()
	TObjectPtr<AStaticMeshActor> TargetMarker;

	/** 고른 대상의 몸을 따라 움직이는 윤곽선. TargetMarker의 것이라 표식과 함께 숨는다. */
	UPROPERTY()
	TObjectPtr<USkeletalMeshComponent> TargetOutline;

	/** 내 캐릭터를 소유자로 삼아 월드 이탈 시 함께 사라지는 접촉 그림자 묶음. */
	UPROPERTY()
	TObjectPtr<UMmoGroundContacts> GroundContacts;

	/** 가까운 몬스터가 가린 내 캐릭터의 윤곽과 피격 섬광을 한 번에 그린다. */
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> OccludedPlayer;

	/** 내가 든 강화한 무기의 빛(M_WeaponAura). 처음 필요할 때 만든다. */
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> WeaponAura;

	/** WeaponAura에 넣어 둔 강화 단계. */
	uint32 AuraEnchant = 0;

	/** 시야에서 공격자가 나가도 이미 날아간 화살과 발광탄은 도착까지 유지한다. */
	UPROPERTY()
	TMap<uint32, TObjectPtr<AMmoFxActor>> ProjectileEffects;

	/** 직선 발사체는 서버가 매긴 번호를 쓰므로 따라가는 발사체와 번호 공간을 분리한다. */
	UPROPERTY()
	TMap<uint32, TObjectPtr<AMmoFxActor>> LineEffects;

	/** 먼저 띄웠고 아직 서버의 탄을 받지 못한 것. 키는 쏜 쪽이다. */
	UPROPERTY()
	TMap<uint32, TObjectPtr<AMmoFxActor>> EarlyEffects;

	/** 타격까지의 시간 뒤에 틀 스킬의 맞는 연출: 틀 때(초), 스킬, 그 자리의 개체, 시전자(연출의 방향. 104). */
	struct FPendingHit
	{
		double At = 0.0;
		uint32 Skill = 0;
		uint32 Anchor = 0;
		uint32 Caster = 0;

		// 손을 떠난 화살이나 불덩이. 닿을 때(화살비는 하늘로 사라질 때) 없앤다.
		TWeakObjectPtr<AMmoFxActor> Shot = nullptr;
		FVector Origin = FVector::ZeroVector;
		FVector Aim = FVector::ZeroVector;
	};
	void DrawFlight(FPendingHit& Hit, double Remaining);
	void DrawArrowEcho(FMmoEntityView& View);
	TArray<FPendingHit> PendingHits;

	/** 보스의 예고된 범위의 바깥 원과 차오르는 안쪽 원(43). 예고마다 하나씩 쓰고 남는 것은 감춘다. */
	UPROPERTY()
	TArray<TObjectPtr<AStaticMeshActor>> WarningRings;

	UPROPERTY()
	TArray<TObjectPtr<AStaticMeshActor>> WarningFills;

	/** 주인 → 펫의 액터와 그린 자리(96). 주인이 시야에서 나가도 펫은 사라지는 동안 남으므로 Views와 따로 둔다. */
	UPROPERTY()
	TMap<uint32, FMmoPetView> Pets;


	/** PreviewEffects의 남은 스킬과 다음 차례의 때(초), 지금 스킬의 쓰기·맞기 때. */
	TArray<int32> PreviewSkills;
	/** 접속하거나 옮겨 간 뒤에는 둘레의 몬스터가 한꺼번에 들어온다. 이 시각까지는 나타나는 연출(Emerge)을 내지 않는다. */
	double SettledAt = 0.0;
	FVector SettledSpot = FVector::ZeroVector;
	double PreviewNext = 0.0;
	double PreviewCastAt = -1.0;
	double PreviewHitAt = -1.0;
	int32 PreviewSkill = 0;

	/** 내 시전에서만 미리 아는 대상에 붙이는 효과. 시전자나 대상이 사라져도 바로 끈다. */
	TWeakObjectPtr<AMmoFxActor> ApproachEffect;
	uint32 ApproachCaster = 0;
	uint32 ApproachTarget = 0;

	/** 시전의 연출을 끝낸다. */
	void EndCharge(uint32 Id, bool bLeaving = false);

	/** 시전자가 그 개체를 보는 방향(같거나 없으면 시전자의 방향). */
	FRotator FacingOf(uint32 Caster, uint32 Target) const;

	/** 방금 불러낸 소환수를 빛의 틈에서 내보낸다: 이펙트를 그 자리에서 틀고, 틈이 벌어질 때까지 감췄다가 작게 나타나 제 크기로 커진다. */
	void ArriveSummon(FMmoEntityView& View, uint32 Owner, const FVector& Location, double Now, const MmoData::FGameData& Data);

	/** 그 기사가 휘두르는 칼의 자취. 없으면 null이다. */
	const UMmoSwordWake* SwordOf(uint32 Id) const;

	/** Attacker가 Target(Actor)을 때린 자리. 공격자 쪽 몸의 표면이다. */
	FVector ImpactOf(uint32 Attacker, uint32 Target, AActor& Actor) const;

	/** 스킬이 맞는 연출. 한 대상을 맞히는 스킬은 섬광과 불꽃을 맞은 자리로 옮긴다. */
	void PlaySkillHit(uint32 Skill, uint32 Caster, uint32 Anchor, EMmoCue Cue);

	/** 그릴 다른 플레이어(59). */
	MmoWorld::FDrawSelection Drawing;

	/** 시야에서 나가 사라지는 중인 액터(개체, 펫)와 저마다 남은 보이는 정도. */
	UPROPERTY()
	TArray<TObjectPtr<AActor>> LeavingActors;
	TArray<float> LeavingShown;

	FStreamableManager Streamable;
	/** 입장 직후 동작도 재생할 수 있게 첫 시야의 소프트 참조를 월드에 있는 동안 유지한다. */
	TSharedPtr<FStreamableHandle> EntryLook;
	/**
	 * 줄 → 그 줄의 에셋을 불러온 핸들. 월드에 있는 동안 잡아 둔다(연출 표 UMmoCueSubsystem과 같은 방식). 메시와 애니메이션 블루프린트는
	 * 컴포넌트가 잡지만 공격·피격·죽음·스킬·시전 동작은 틀 때만 쓰여, 핸들을 버리면 GC가 내리고 다음 개체가 다시 불러올 때까지 동작이 나오지 않는다.
	 * 줄은 수십 개라 한 번 본 것을 월드를 나갈 때까지 둔다.
	 */
	TMap<const FMmoEntityVisual*, TSharedPtr<FStreamableHandle>> LookLoads;

	/** 줄의 에셋을 비동기로 불러오고 핸들을 잡아 둔다. */
	void LoadLook(const FMmoEntityVisual& Row, FStreamableDelegate Loaded);
};
