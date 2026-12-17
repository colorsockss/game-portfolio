#pragma once

#include "CoreMinimal.h"
#include "Engine/StreamableManager.h"
#include "Subsystems/WorldSubsystem.h"
#include "World/BossWatch.h"
#include "World/CombatState.h"
#include "World/DrawSelection.h"
#include "World/PathFinder.h"

#include "MmoEntitySubsystem.generated.h"

class AStaticMeshActor;
class AMmoFxActor;
class UMmoCueSubsystem;
class UMmoSession;
class UNiagaraComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class USkeletalMeshComponent;
class UStaticMeshComponent;
class UMmoEntityVisuals;
struct FMmoEntityVisual;

namespace portfolio::mmo
{
	class EntityEnter;
}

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

	/** 동작 동안 대상 쪽으로 돌려 그린다: 대상(0이면 없음)과 끝나는 때(초). */
	uint32 FaceTarget = 0;
	double FaceUntil = 0.0;

	/** 메시를 서버의 방향에서 돌린 각(도). 0으로 돌아오면 비운다. 그리기만 바꾸고 액터와 보내는 Move의 방향은 그대로다. */
	TOptional<float> MeshYaw;

	/** 번쩍임에 덮는 머티리얼(파라미터 Flash를 줄임)과 끝나는 때(초. 번쩍이지 않으면 비어 있음). */
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> FlashMaterial;
	TOptional<double> FlashUntil;

	/** 보이는 정도(0 안 보임 ~ 1 다 보임). 처음 그리기 전에는 비어 있고, 내 캐릭터는 쓰지 않는다(59). */
	TOptional<float> Shown;

	/** 지금 그림자를 드리우는지(바뀔 때만 컴포넌트를 고침). */
	TOptional<bool> bCastsShadow;
};

/** 펫 하나를 그리는 것(96): 액터(AMmoEntityActor. 표에 그 펫의 줄이 없으면 자리 표시 구)와 그린 자리. */
USTRUCT()
struct FMmoPetView
{
	GENERATED_BODY()

	UPROPERTY()
	TObjectPtr<AActor> Actor;

	MmoWorld::FPoint Point;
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
	void PlayAction(uint32 Id, TSoftObjectPtr<UAnimSequence> FMmoEntityVisual::* Action);

	/** 발사체(되풀이하는 이펙트)와 대상의 원, 때가 된 스킬의 맞는 연출을 그린다. */
	void DrawCombat(const MmoWorld::FWorldState& World, MmoWorld::FCombatState& Combat);

	/**
	 * 펫(96): 나와 있는 펫이 0이 아닌 플레이어마다 자리 표시(펫마다 색이 다른 작은 구)를 두고 MmoWorld::NextPetPosition의 자리에 놓는다. 내 펫은 줍는 거리 안의
	 * 주울 수 있는 드롭 쪽을 향한다. 그래픽 품질 낮음에서는 남의 펫을 그리지 않는다. 충돌이 없어 누를 수 없다.
	 */
	void DrawPets(const MmoWorld::FWorldState& World, const MmoData::FGameData& Data, double ServerTick, float DeltaTime);

	/** 개발용(104): -MmoFxPreview=101,202,…면 스킬마다 차례로 그 연출(시전, 쓰기, 맞기)만 내 캐릭터 앞에서 튼다(전투 없이 확인). */
	void PreviewEffects(const MmoWorld::FWorldState& World, const MmoData::FGameData& Data, double Now);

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
	void DrawFacingAndFlashes(double Now, float DeltaTime);

	/** 맞은 개체를 0.1초 번쩍인다(보이는 메시에 번쩍임 머티리얼을 덮음). */
	void FlashHit(uint32 Id, double Now);

	/** 자리 표시 액터 하나(엔진의 기본 도형, 색은 커스텀 프리미티브 데이터). Material이 없으면 맵의 자리 표시와 같은 불투명한 머티리얼이다. */
	AStaticMeshActor* SpawnMarker(const TCHAR* Shape, const FVector& Scale, const FLinearColor& Color, UMaterialInterface* Material = nullptr);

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

	/** 발사체 번호 → 그 발사체에 붙인 이펙트. 발사체가 끝나면 풀로 돌려놓는다. */
	UPROPERTY()
	TMap<uint32, TObjectPtr<UNiagaraComponent>> ProjectileEffects;

	/** 시야에서 궁수가 나가도 이미 날아간 화살은 도착까지 유지한다. */
	UPROPERTY()
	TMap<uint32, TObjectPtr<AMmoFxActor>> Arrows;

	/** 직선 발사체(서버의 번호) → 그 발사체에 붙인 이펙트. 따라가는 발사체와 번호 공간이 달라 따로 둔다. */
	UPROPERTY()
	TMap<uint32, TObjectPtr<UNiagaraComponent>> LineEffects;

	/** 타격까지의 시간 뒤에 틀 스킬의 맞는 연출: 틀 때(초), 스킬, 그 자리의 개체, 시전자(연출의 방향. 104). */
	struct FPendingHit
	{
		double At = 0.0;
		uint32 Skill = 0;
		uint32 Anchor = 0;
		uint32 Caster = 0;
	};
	TArray<FPendingHit> PendingHits;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> MarkerMaterial;


	/** 보스의 예고된 범위의 바깥 원과 차오르는 안쪽 원(43). 예고마다 하나씩 쓰고 남는 것은 감춘다. */
	UPROPERTY()
	TArray<TObjectPtr<AStaticMeshActor>> WarningRings;

	UPROPERTY()
	TArray<TObjectPtr<AStaticMeshActor>> WarningFills;

	/** 주인 → 펫의 액터와 그린 자리(96). 주인이 시야에서 나가도 펫은 사라지는 동안 남으므로 Views와 따로 둔다. */
	UPROPERTY()
	TMap<uint32, FMmoPetView> Pets;


	/** 시전 동작을 트는 개체 → 시전이 끝나는 서버 틱. */
	TMap<uint32, uint32> CastEnds;

	/** PreviewEffects의 남은 스킬과 다음 차례의 때(초), 지금 스킬의 쓰기·맞기 때. */
	TArray<int32> PreviewSkills;
	double PreviewNext = 0.0;
	double PreviewCastAt = -1.0;
	double PreviewHitAt = -1.0;
	int32 PreviewSkill = 0;

	/** 시전하는 개체 → 그 시전의 연출(104. 시전이 끝나거나 끊기면 흐리고 끝냄). */
	TMap<uint32, TWeakObjectPtr<AMmoFxActor>> ChargeEffects;

	/** 시전의 연출을 끝낸다. */
	void EndCharge(uint32 Id);

	/** 시전자가 그 개체를 보는 방향(같거나 없으면 시전자의 방향). */
	FRotator FacingOf(uint32 Caster, uint32 Target) const;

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
