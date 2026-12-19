#include "Game/MmoEntitySubsystem.h"

#include "Game/MmoDev.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Game/MmoCharacter.h"
#include "Game/MmoCharacterLook.h"
#include "Game/MmoCoordinates.h"
#include "Game/MmoCueSubsystem.h"
#include "NiagaraComponent.h"
#include "Game/MmoEntityActor.h"
#include "Game/MmoEntityVisuals.h"
#include "Game/MmoFxActor.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"
#include "Game/MmoAnimInstance.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformTime.h"
#include "Net/MmoConnection.h"
#include "Net/MmoSession.h"
#include "Game/MmoGameUserSettings.h"
#include "World/Interaction.h"
#include "World/PetFollow.h"
#include "World/Units.h"

namespace
{
	/** 바닥 표시의 색: 내 대상의 원(노랑). 범위 스킬의 원은 104부터 스킬마다의 연출(땅의 고리)이 그린다. */
	const FLinearColor TargetColor(1.0f, 0.85f, 0.2f);
	/** 보스의 예고된 범위(43): 바깥 원(어두운 빨강)과 차오르는 안쪽 원(빨강). */
	const FLinearColor WarningRingColor(0.35f, 0.05f, 0.05f);
	const FLinearColor WarningFillColor(1.0f, 0.15f, 0.1f);
	/** 공격·스킬 동작 동안 대상 쪽을 보는 시간(초). 동작(0.75–1.2초)의 휘두름이 끝날 즈음까지이고, 그 뒤 서버의 방향으로 돌아온다. */
	constexpr double FaceSeconds = 0.7;
	/** 돌려 그리는 메시가 도는 빠르기(FInterpTo의 속도). */
	constexpr float FaceTurnSpeed = 15.0f;
	/** 피격 번쩍임의 길이(초)와 처음 불투명도. */
	constexpr double HitFlashSeconds = 0.085;
	constexpr float HitFlashOpacity = 0.19f;
	/** 연출을 트는 높이(언리얼 단위): 가슴(1 m). */
	const FVector Chest(0.0, 0.0, 100.0);

	/** 액터의 가슴. 내 캐릭터(ACharacter)는 액터의 자리가 캡슐의 가운데라 발로 내린 뒤 올린다(그러지 않으면 내 연출만 0.9 m 떠 있었음. 105). */
	FVector ChestOf(const AActor& Actor)
	{
		const ACharacter* Character = Cast<ACharacter>(&Actor);
		return Actor.GetActorLocation() + Chest - FVector(0.0, 0.0, Character ? Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 0.0);
	}
	using MmoCharacterLook::FadeSeconds;
	using MmoCharacterLook::MeshFadeIndex;
	using MmoCharacterLook::PlaceholderFadeIndex;
	/** 품질 높음에서 그림자를 드리우는 다른 개체의 거리(언리얼 단위, 15 m. 59의 처음 값). */
	constexpr double ShadowDistance = 1500.0;

	/** 액터의 메시들에 보이는 정도(0–1)를 넣는다. 머티리얼이 사라진 정도(1 - Shown)를 디더 마스크로 거른다. */
	void SetFade(AActor& Actor, float Visible)
	{
		Actor.ForEachComponent<UPrimitiveComponent>(false, [Visible](UPrimitiveComponent* Component)
		{
			if (Component->IsA<USkeletalMeshComponent>())
			{
				Component->SetCustomPrimitiveDataFloat(MeshFadeIndex, 1.0f - Visible);
			}
			else if (Component->IsA<UStaticMeshComponent>())
			{
				Component->SetCustomPrimitiveDataFloat(PlaceholderFadeIndex, 1.0f - Visible);
			}
		});
	}

	/** 개체의 몸(스켈레탈 메시와 자리 표시)이 그림자를 드리우는지 정한다. 손의 무기는 늘 드리우지 않는다(MmoCharacterLook). */
	void SetShadow(USkeletalMeshComponent& Mesh, UStaticMeshComponent& Placeholder, bool bCast)
	{
		Mesh.SetCastShadow(bCast);
		Placeholder.SetCastShadow(bCast);
	}

	/** 표현 표에서 개체를 찾는 키: 플레이어는 직업, 몬스터·NPC·채집물은 템플릿 번호, 바닥 아이템은 아이템 번호. */
	int32 KeyOf(const portfolio::mmo::EntityEnter& Info)
	{
		switch (Info.kind())
		{
		case portfolio::mmo::ENTITY_KIND_PLAYER:
			return Info.character_class();
		case portfolio::mmo::ENTITY_KIND_GROUND_ITEM:
			return static_cast<int32>(Info.item_id());
		default:
			return static_cast<int32>(Info.template_id());
		}
	}

	/** 액터의 스켈레탈 메시와 자리 표시 메시. 내 캐릭터와 다른 개체의 액터 클래스가 다르다. */
	TPair<USkeletalMeshComponent*, UStaticMeshComponent*> ComponentsOf(AActor& Actor)
	{
		if (AMmoCharacter* Self = Cast<AMmoCharacter>(&Actor))
		{
			return { Self->GetMesh(), &Self->PlaceholderMesh() };
		}
		AMmoEntityActor& Other = *CastChecked<AMmoEntityActor>(&Actor);
		return { &Other.Mesh(), &Other.PlaceholderMesh() };
	}
}

void UMmoEntitySubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	MmoWorld::FWorldState& World = GetWorld()->GetGameInstance()->GetSubsystem<UMmoSession>()->World();

	// 나간 것을 먼저 지워야, 같은 프레임에 나갔다가 다시 들어온 개체가 새 액터로 만들어진다.
	for (const uint32 Id : World.TakeLeft())
	{
		// 그 개체의 그리기 상태(모습, 무기, 돌린 각, 번쩍임, 그림자)는 액터와 함께 통째로 없어진다.
		FMmoEntityView View;
		const float Visible = Views.RemoveAndCopyValue(Id, View) ? View.Shown.Get(0.0f) : 0.0f;
		if (View.Charge.IsValid())
		{
			View.Charge->Finish();
		}
		if (AActor* Actor = View.Actor)
		{
			// 다른 개체는 그 자리에서 서서히 사라진 뒤 지운다(누를 수 없게 충돌을 끔). 내 캐릭터(월드를 떠남)는 바로 지운다.
			if (Cast<AMmoEntityActor>(Actor) && Visible > 0.0f)
			{
				Actor->SetActorEnableCollision(false);
				LeavingActors.Add(Actor);
				LeavingShown.Add(Visible);
			}
			else
			{
				Actor->Destroy();
			}
		}
	}

	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const auto Entered = World.TakeEntered();
	if (!Entered.empty() && !Visuals)
	{
		Visuals = LoadObject<UMmoEntityVisuals>(nullptr, UMmoEntityVisuals::Path);
		if (!Visuals)
		{
			UE_LOG(LogMmoNet, Error, TEXT("Missing visuals: %s"), UMmoEntityVisuals::Path);
		}
	}
	// 월드에 들어올 때만 첫 시야의 외형과 첫 동작을 한 묶음으로 확보한다.
	// 같은 종류의 무리는 한 번만 요청하고 이동 중 시야에 들어온 개체는 계속 비동기로 그린다.
	if (Visuals && !Entered.empty() && World.SelfEntity() && !Views.Contains(World.SelfId()))
	{
		TArray<FSoftObjectPath> Paths;
		for (const auto& [Id, Entity] : World.Entities())
		{
			const FMmoEntityVisual* Row = Visuals->Find(Entity.Info.kind(), KeyOf(Entity.Info));
			if (!Row || Row->Mesh.IsNull())
			{
				continue;
			}
			for (const FSoftObjectPath& Path : Row->Paths())
			{
				Paths.AddUnique(Path);
			}
		}
		if (!Paths.IsEmpty())
		{
			// 로딩 화면과 네트워크 처리가 멈추지 않도록 입장 묶음을 먼저 비동기로 요청한다.
			EntryLook = Streamable.RequestAsyncLoad(Paths, FStreamableDelegate(), FStreamableManager::AsyncLoadHighPriority);
		}
	}
	else if (!World.SelfEntity())
	{
		EntryLook.Reset();
		LookLoads.Empty();
	}
	for (const uint32 Id : Entered)
	{
		const auto Found = World.Entities().find(Id);
		if (Found == World.Entities().end() || Views.Contains(Id))
		{
			continue;
		}
		const MmoWorld::FEntity& Entity = Found->second;
		const FVector Location = MmoCoordinates::ToWorld(Entity.X, Entity.Z);
		const FRotator Rotation = MmoCoordinates::ToRotator(Entity.Yaw);
		if (Id == World.SelfId())
		{
			AMmoCharacter* Self = GetWorld()->SpawnActor<AMmoCharacter>(Location, Rotation, Spawn);
			Self->Teleport(Location);
			GetWorld()->GetFirstPlayerController()->Possess(Self);
			Views.Add(Id).Actor = Self;
			ShowEntity(Id, *Self, Entity.Info);
		}
		else
		{
			AMmoEntityActor* Other = GetWorld()->SpawnActor<AMmoEntityActor>(Location, Rotation, Spawn);
			Other->EntityId = Id;
#if WITH_EDITOR
			// 에디터의 아웃라이너에서 찾기 쉽게 한다. 머리 위의 이름은 이름표 층(backlog 16)이 그린다.
			if (!Entity.Info.name().empty())
			{
				Other->SetActorLabel(UTF8_TO_TCHAR(Entity.Info.name().c_str()));
			}
#endif
			Views.Add(Id).Actor = Other;
			ShowEntity(Id, *Other, Entity.Info);
		}
	}

	const double Now = FPlatformTime::Seconds();
	for (const TPair<uint32, FMmoEntityView>& Pair : Views)
	{
		if (Pair.Key == World.SelfId())
		{
			// 내 캐릭터는 이동 컴포넌트가 옮기므로 그 속도로 달리고, 그 자리를 모델에 넣는다(발사체가 여기서 나가고 여기로 옴).
			AMmoCharacter* Self = CastChecked<AMmoCharacter>(Pair.Value.Actor);
			MmoCharacterLook::SetSpeed(*Self->GetMesh(), Self->GetVelocity().Size2D());
			const FVector SelfLocation = Self->GetActorLocation();
			Cues().Walk(Pair.Key, CueKey(Pair.Key).Key, CueKey(Pair.Key).Value, SelfLocation, Self->GetVelocity().Size2D() * DeltaTime);
			World.SetSelfPosition(MmoCoordinates::ToX(SelfLocation), MmoCoordinates::ToZ(SelfLocation), MmoCoordinates::ToYaw(Self->GetActorRotation()));
			continue;
		}
		AMmoEntityActor* Other = CastChecked<AMmoEntityActor>(Pair.Value.Actor);
		const MmoWorld::FPose Pose = World.DrawnPose(World.Entities().at(Pair.Key), Now);
		const FVector Location = MmoCoordinates::ToWorld(Pose.X, Pose.Z);
		// 다른 캐릭터는 이번 프레임에 보간이 옮긴 거리로 달리는 속도를 정한다.
		const double Speed = DeltaTime > 0 ? FVector::Dist2D(Location, Other->GetActorLocation()) / DeltaTime : 0;
		MmoCharacterLook::SetSpeed(Other->Mesh(), Speed);
		Other->SetActorLocationAndRotation(Location, MmoCoordinates::ToRotator(Pose.Yaw));
		const portfolio::mmo::EntityEnter& Info = World.Entities().at(Pair.Key).Info;
		if (Info.kind() == portfolio::mmo::ENTITY_KIND_MONSTER)
		{
			// 원거리 포즈 보간 중에도 잔상은 매 프레임 진행해 무기보다 앞선다.
			// 몽타주 동안만 본을 매번 갱신하고 이동과 대기에서는 다시 최적화한다.
			const UAnimInstance* Animation = Other->Mesh().GetAnimInstance();
			Other->Mesh().bEnableUpdateRateOptimizations = Info.dead() || !Animation || !Animation->IsAnyMontagePlaying();
		}
		// 그리지 않는 개체(그릴 캐릭터 수를 넘음. 59)는 발소리도 내지 않는다.
		if (!Info.dead() && Pair.Value.Shown.Get(0.0f) > 0.0f
			&& (Info.kind() == portfolio::mmo::ENTITY_KIND_PLAYER || Info.kind() == portfolio::mmo::ENTITY_KIND_MONSTER))
		{
			Cues().Walk(Pair.Key, Info.kind(), KeyOf(Info), Location, Speed * DeltaTime);
		}
	}

	// 입은 무기가 바뀌었거나 모습을 막 입힌 플레이어의 손에 무기를 그린다(34).
	for (const TPair<uint32, FMmoEntityView>& Pair : Views)
	{
		const uint32 Id = Pair.Key;
		const auto Found = World.Entities().find(Id);
		AActor* Actor = Pair.Value.Actor;
		if (!Pair.Value.Look || Found == World.Entities().end() || !Actor || Found->second.Info.kind() != portfolio::mmo::ENTITY_KIND_PLAYER)
		{
			continue;
		}
		const uint32 Worn = Found->second.Info.weapon_item_id();
		if (!Pair.Value.ShownWeapon.IsSet() || Pair.Value.ShownWeapon.GetValue() != Worn)
		{
			ShowWeapon(Id, *Actor, Worn);
		}
	}

	// 사건은 받은 순서대로: 공격 동작은 시작 사건에서, 피격 동작은 피해에서 튼다(피해 숫자는 OnCombatEvent를 듣는 이름표 층).
	UMmoSession* Session = GetWorld()->GetGameInstance()->GetSubsystem<UMmoSession>();
	MmoWorld::FCombatState& Combat = Session->Combat();
	World.Expire(Now);
	for (const MmoWorld::FCombatEvent& Event : Combat.TakeEvents())
	{
		// 나를 대상으로 한 공격의 공격자는 그릴 캐릭터를 고를 때 앞에 둔다(59).
		if ((Event.Kind == MmoWorld::ECombatEventKind::Swing || Event.Kind == MmoWorld::ECombatEventKind::Damage) && Event.Target == World.SelfId())
		{
			Drawing.NoteAttack(Event.Attacker, Now);
		}
		if (Event.Kind == MmoWorld::ECombatEventKind::Swing)
		{
			PlayAction(Event.Attacker, &FMmoEntityVisual::Attack);
			FaceTarget(Event.Attacker, Event.Target, Now);
		}
		else if (Event.Kind == MmoWorld::ECombatEventKind::Skill)
		{
			ShowSkill(Event, Session->Data());
		}
		else if (Event.Kind == MmoWorld::ECombatEventKind::ProgressStart)
		{
			StartCast(Event, World, Session->Data());
		}
		else if (Event.Kind == MmoWorld::ECombatEventKind::Interrupt)
		{
			StopAction(Event.Target);
		}
		else if (Event.Kind == MmoWorld::ECombatEventKind::Damage)
		{
			PlayAction(Event.Target, &FMmoEntityVisual::Hit);
			FlashHit(Event.Target, Now);
			if (AMmoCharacter* Self = Event.Target == World.SelfId() && Event.Damage > 0 ? Cast<AMmoCharacter>(FindActor(Event.Target)) : nullptr)
			{
				Self->Shake();
			}
			if (const AActor* Target = FindActor(Event.Target))
			{
				// 큰 몸의 중심에 파묻히지 않도록 공격자가 있는 쪽 표면으로 타격점을 당긴다.
				const FRotator Direction = FacingOf(Event.Attacker, Event.Target);
				const double Height = BodyHeight(Event.Target);
				const FVector Impact = ChestOf(*Target) + FVector(0., 0., Height * .53 - 100.) - Direction.Vector() * FMath::Min(Height * .22, 110.);
				Cues().Play(EMmoCue::Hit, CueKey(Event.Attacker).Key, CueKey(Event.Attacker).Value, Impact, Direction);
			}
		}
		else if (Event.Kind == MmoWorld::ECombatEventKind::Death || Event.Kind == MmoWorld::ECombatEventKind::Revive)
		{
			const bool bDead = Event.Kind == MmoWorld::ECombatEventKind::Death;
			if (AActor* Actor = FindActor(Event.Target))
			{
				const FMmoEntityVisual* Row = LookOf(Event.Target);
				const auto [Mesh, Placeholder] = ComponentsOf(*Actor);
				MmoCharacterLook::SetDead(*Mesh, *Placeholder, Row ? Row->Death.Get() : nullptr, bDead, false);
				if (!bDead)
				{
					Cues().Play(EMmoCue::Revive, 0, 0, ChestOf(*Actor));
				}
			}
		}
		OnCombatEvent.Broadcast(Event);
	}
	for (const MmoWorld::FGrowthEvent& Event : World.TakeGrowth())
	{
		if (Event.Kind == MmoWorld::FGrowthEvent::EKind::LevelUp)
		{
			if (const AActor* Actor = FindActor(Event.Id))
			{
				Cues().Play(EMmoCue::LevelUp, 0, 0, ChestOf(*Actor));
			}
			if (Event.bMine)
			{
				Cues().PlayUi(EMmoCue::UiLevelUp);
			}
		}
		OnGrowthEvent.Broadcast(Event);
	}
	DrawFacingAndFlashes(Now, DeltaTime);

	const double ServerTick = World.Clock().Now(Now);
	for (const TPair<uint32, FMmoEntityView>& Pair : Views)
	{
		if (Pair.Value.CastEnd.IsSet() && ServerTick >= Pair.Value.CastEnd.GetValue())
		{
			StopAction(Pair.Key);
		}
	}
	DrawCombat(World, Combat);
	DrawWarnings(Session->Bosses(), World, Session->Data(), ServerTick);
	DrawFadesAndShadows(World, *Session, DeltaTime, Now);
	DrawPets(World, Session->Data(), ServerTick, DeltaTime);
#if !UE_BUILD_SHIPPING
	PreviewEffects(World, Session->Data(), Now);
#endif
}

void UMmoEntitySubsystem::DrawFadesAndShadows(const MmoWorld::FWorldState& World, UMmoSession& Session, float DeltaTime, double Now)
{
	const UMmoGameUserSettings::FLevel& Level = UMmoGameUserSettings::Levels[UMmoGameUserSettings::Get().QualityLevel()];
	std::vector<uint32_t> Party;
	for (const MmoWorld::FPartyMember& Member : Session.Party().Members())
	{
		Party.push_back(Member.Id);
	}
	const MmoWorld::FEntity* Self = World.SelfEntity();
	Drawing.Update(MmoWorld::FDrawSelection::Candidates(World), Self ? Self->X : 0, Self ? Self->Z : 0, Party, Session.Combat().Target(), static_cast<size_t>(Level.DrawCharacters), Now);

	const AActor* SelfActor = FindActor(World.SelfId());
	const float Step = DeltaTime / FadeSeconds;
	for (TPair<uint32, FMmoEntityView>& Pair : Views)
	{
		FMmoEntityView& View = Pair.Value;
		AActor* Actor = View.Actor;
		if (!Actor)
		{
			continue;
		}
		const bool bSelf = Pair.Key == World.SelfId();
		if (!bSelf)
		{
			// 막 들어온 개체는 감춘 채 0에서 시작한다(그리지 않는 개체는 그대로 감춰 둠).
			if (!View.Shown.IsSet())
			{
				View.Shown = 0.0f;
				Actor->SetActorHiddenInGame(true);
				SetFade(*Actor, 0.0f);
			}
			float& Visible = View.Shown.GetValue();
			const float Goal = Drawing.Draws(World, Pair.Key) ? 1.0f : 0.0f;
			if (Visible != Goal)
			{
				Visible = Goal > Visible ? FMath::Min(Goal, Visible + Step) : FMath::Max(Goal, Visible - Step);
				Actor->SetActorHiddenInGame(Visible <= 0.0f);
				SetFade(*Actor, Visible);
			}
		}

		// 그림자: 낮음은 끔(엔진의 그림자 품질 0), 중간은 내 캐릭터만, 높음은 내 캐릭터와 가까운 개체까지.
		const bool bCast = Level.Shadows == 1 ? bSelf
			: Level.Shadows == 2 && (bSelf || (SelfActor && FVector::DistSquared2D(Actor->GetActorLocation(), SelfActor->GetActorLocation()) <= ShadowDistance * ShadowDistance));
		if (!View.bCastsShadow.IsSet() || View.bCastsShadow.GetValue() != bCast)
		{
			const auto [Mesh, Placeholder] = ComponentsOf(*Actor);
			SetShadow(*Mesh, *Placeholder, bCast);
			View.bCastsShadow = bCast;
		}
	}

	for (int32 Index = LeavingActors.Num() - 1; Index >= 0; --Index)
	{
		LeavingShown[Index] -= Step;
		AActor* Actor = LeavingActors[Index];
		if (!Actor || LeavingShown[Index] <= 0.0f)
		{
			if (Actor)
			{
				Actor->Destroy();
			}
			LeavingActors.RemoveAtSwap(Index);
			LeavingShown.RemoveAtSwap(Index);
			continue;
		}
		SetFade(*Actor, LeavingShown[Index]);
	}
}

void UMmoEntitySubsystem::DrawPets(const MmoWorld::FWorldState& World, const MmoData::FGameData& Data, double ServerTick, float DeltaTime)
{
	UMmoSession* Session = GetWorld()->GetGameInstance()->GetSubsystem<UMmoSession>();
	const MmoWorld::FFieldMap* Field = Session->Field();
	const bool bOthers = UMmoGameUserSettings::Get().QualityLevel() > 0;
	TSet<uint32> Seen;
	for (const auto& [Id, Entity] : World.Entities())
	{
		const uint32 PetId = Entity.Info.kind() == portfolio::mmo::ENTITY_KIND_PLAYER ? Entity.Info.pet_id() : 0;
		const portfolio::mmo::data::PetsRow* Pet = Data.Pet(PetId);
		const FMmoEntityView* OwnerView = Views.Find(Id);
		const AActor* Owner = OwnerView ? OwnerView->Actor.Get() : nullptr;
		// 펫은 주인과 함께 나타나고 사라진다(59). 그리지 않는 주인(다 사라짐)의 펫은 없다.
		const float OwnerShown = Id == World.SelfId() ? 1.0f : OwnerView ? OwnerView->Shown.Get(0.0f) : 0.0f;
		if (!Pet || !Owner || !Field || (Id != World.SelfId() && !bOthers) || OwnerShown <= 0.0f)
		{
			continue;
		}

		Seen.Add(Id);
		const FVector OwnerLocation = Owner->GetActorLocation();
		const MmoWorld::FPoint OwnerPoint{ MmoCoordinates::ToX(OwnerLocation), MmoCoordinates::ToZ(OwnerLocation) };
		// 처음 그리는 펫은 주인의 자리에서 시작한다.
		const FMmoPetView* Drawn = Pets.Find(Id);
		MmoWorld::FPetStep Step{ OwnerPoint.X, OwnerPoint.Z, MmoCoordinates::ToYaw(Owner->GetActorRotation()), Drawn ? Drawn->Point : OwnerPoint, DeltaTime, std::nullopt };
		// 내 펫은 줍는 거리 안의 주울 수 있는 드롭(플레이어가 떨어뜨리지 않은 것) 쪽을 향한다. 줍는 것은 서버다.
		if (Id == World.SelfId())
		{
			const double Range = Pet->pick_range() * MmoWorld::Units::PerMeter;
			double Best = Range * Range;
			for (const auto& [ItemId, Item] : World.Entities())
			{
				const double DX = static_cast<double>(Item.X) - OwnerPoint.X;
				const double DZ = static_cast<double>(Item.Z) - OwnerPoint.Z;
				if (Item.Info.kind() == portfolio::mmo::ENTITY_KIND_GROUND_ITEM && !Item.Info.dropped_by_player() && DX * DX + DZ * DZ <= Best
					&& MmoWorld::FInteraction::CanPickUp(Item.Info, World.SelfId(), ServerTick, Session->Party().Id()))
				{
					Best = DX * DX + DZ * DZ;
					Step.Lure = MmoWorld::FPoint{ Item.X, Item.Z };
				}
			}
		}
		const MmoWorld::FPoint Next = MmoWorld::NextPetPosition(*Field, Step);
		const FVector Location = MmoCoordinates::ToWorld(Next.X, Next.Z);
		FMmoPetView& PetView = Pets.FindOrAdd(Id);
		PetView.Point = Next;
		if (!PetView.Actor)
		{
			PetView.Actor = SpawnPet(PetId, Location);
		}
		AActor* Actor = PetView.Actor;
		// 움직인 만큼 걷기와 대기를 섞고 가는 쪽을 본다(펫의 걸음은 주인을 따르는 클라이언트의 계산이라 서버의 속도가 없다).
		const FVector Moved = Location - Actor->GetActorLocation();
		const double Speed = DeltaTime > 0.0f ? Moved.Size2D() / DeltaTime : 0.0;
		Actor->SetActorHiddenInGame(false);
		Actor->SetActorLocation(Location);
		if (Speed > 1.0)
		{
			Actor->SetActorRotation(FRotator(0.0, Moved.Rotation().Yaw, 0.0));
		}
		MmoCharacterLook::SetSpeed(*ComponentsOf(*Actor).Key, Speed);
		SetFade(*Actor, OwnerShown);
	}
	for (auto It = Pets.CreateIterator(); It; ++It)
	{
		if (!Seen.Contains(It.Key()))
		{
			// 주인이 시야에서 나갔으면 그 자리에서 서서히 사라지고, 주인을 다 감췄거나 펫을 넣었으면 바로 지운다.
			if (AActor* Pet = It.Value().Actor; Pet && !World.Entities().contains(It.Key()))
			{
				LeavingActors.Add(Pet);
				LeavingShown.Add(1.0f);
			}
			else if (Pet)
			{
				Pet->Destroy();
			}
			It.RemoveCurrent();
		}
	}
}

void UMmoEntitySubsystem::DrawWarnings(MmoWorld::FBossWatch& Watch, const MmoWorld::FWorldState& World, const MmoData::FGameData& Data, double ServerTick)
{
	Watch.Expire(ServerTick, World);
	int32 Used = 0;
	for (const MmoWorld::FAreaWarning& Area : Watch.Warnings())
	{
		const portfolio::mmo::data::SkillsRow* Skill = Data.Skill(Area.SkillId);
		if (!Skill)
		{
			continue;
		}
		if (Used == WarningRings.Num())
		{
			WarningRings.Add(SpawnMarker(TEXT("Cylinder"), FVector::OneVector, WarningRingColor));
			WarningFills.Add(SpawnMarker(TEXT("Cylinder"), FVector::OneVector, WarningFillColor));
		}
		// 엔진의 원기둥은 지름 1 m라 지름(m)을 그대로 배율로 쓴다. 안쪽 원은 받은 때부터 피해를 주는 틱까지 0에서 가득으로 자라고, 바깥 원보다 조금 위다.
		const double Diameter = Skill->radius() * 2.0;
		const double Span = FMath::Max(1.0, Area.HitTick - Area.ShownTick);
		const double Ratio = FMath::Clamp((ServerTick - Area.ShownTick) / Span, 0.0, 1.0);
		const FVector Center = MmoCoordinates::ToWorld(Area.X, Area.Z);
		WarningRings[Used]->SetActorLocation(Center + FVector(0.0, 0.0, 2.5));
		WarningRings[Used]->SetActorScale3D(FVector(Diameter, Diameter, 0.02));
		WarningRings[Used]->SetActorHiddenInGame(false);
		WarningFills[Used]->SetActorLocation(Center + FVector(0.0, 0.0, 3.5));
		WarningFills[Used]->SetActorScale3D(FVector(Diameter * Ratio, Diameter * Ratio, 0.02));
		WarningFills[Used]->SetActorHiddenInGame(Ratio <= 0.0);
		++Used;
	}
	for (int32 Index = Used; Index < WarningRings.Num(); ++Index)
	{
		WarningRings[Index]->SetActorHiddenInGame(true);
		WarningFills[Index]->SetActorHiddenInGame(true);
	}
}

bool UMmoEntitySubsystem::TrySkillMotion(uint32 Id, int32 SkillId, bool bAlreadyCast)
{
	const FMmoEntityVisual* Row = LookOf(Id);
	UAnimSequence* Motion = Row ? Row->SkillMotions.FindRef(SkillId).Get() : nullptr;
	AActor* Actor = FindActor(Id);
	if (!Motion || !Actor)
	{
		return false;
	}
	// 시전 완료 통지는 이미 진행 중인 동작의 발동 지점이다. 회수 동작을 덮어쓰지 않는다.
	if (!bAlreadyCast)
	{
		MmoCharacterLook::PlayAction(*ComponentsOf(*Actor).Key, Motion);
		UE_LOG(LogTemp, Verbose, TEXT("Skill motion %d %s %.3fs"), SkillId, *Motion->GetName(), Motion->GetPlayLength());
	}
	return true;
}

void UMmoEntitySubsystem::ShowSkill(const MmoWorld::FCombatEvent& Event, const MmoData::FGameData& Data)
{
	if (FMmoEntityView* View = Views.Find(Event.Attacker))
	{
		View->CastEnd.Reset();
	}
	FaceTarget(Event.Attacker, Event.Target, FPlatformTime::Seconds());
	const portfolio::mmo::data::SkillsRow* Skill = Data.Skill(Event.Skill);
	if (!TrySkillMotion(Event.Attacker, Event.Skill, Skill && Skill->cast_ms() > 0))
	{
		const FMmoEntityVisual* Row = LookOf(Event.Attacker);
		PlayAction(Event.Attacker, Row && !Row->Skill.IsNull() ? &FMmoEntityVisual::Skill : &FMmoEntityVisual::Attack);
	}

	EndCharge(Event.Attacker);
	if (const AActor* Caster = FindActor(Event.Attacker))
	{
		Cues().Play(EMmoCue::SkillCast, 0, static_cast<int32>(Event.Skill), ChestOf(*Caster), FacingOf(Event.Attacker, Event.Target));
	}

	if (!Skill)
	{
		return;
	}
	// 자기 중심의 범위와 그 자리에서 쓰는 스킬은 시전자에, 나머지는 대상에 둔다. 시전자를 받지 않았으면(0) 대상 쪽만.
	// 직선 발사체의 스킬은 빗나갈 수 있어 맞는 연출을 미리 두지 않는다(맞으면 피해의 연출이 남).
	const uint32 Anchor = !MmoWorld::FCombatState::TargetsOther(*Skill) && Event.Attacker != 0 ? Event.Attacker : Event.Target;
	if (!MmoWorld::FCombatState::Launches(*Skill))
	{
		PendingHits.Add({ FPlatformTime::Seconds() + Skill->hit_delay_ms() / 1000.0, Event.Skill, Anchor, Event.Attacker });
	}
}

void UMmoEntitySubsystem::FaceTarget(uint32 Attacker, uint32 Target, double Now)
{
	// 받지 않은 행위자(번호 0)나 대상(직선 발사체의 SkillUsed가 받지 않은 대상을 실을 수 있음), 자기에게 쓴 스킬은 돌리지 않는다.
	if (FMmoEntityView* View = Attacker != 0 && Target != Attacker && Views.Contains(Target) ? Views.Find(Attacker) : nullptr)
	{
		View->FaceTarget = Target;
		View->FaceUntil = Now + FaceSeconds;
	}
}

void UMmoEntitySubsystem::DrawFacingAndFlashes(double Now, float DeltaTime)
{
	for (TPair<uint32, FMmoEntityView>& Pair : Views)
	{
		FMmoEntityView& View = Pair.Value;
		AActor* Actor = View.Actor;
		if (!Actor)
		{
			continue;
		}
		// 동작이 끝났거나 대상이 나갔으면 서버의 방향으로 돌아간다.
		const AActor* Faced = View.FaceTarget != 0 && Now < View.FaceUntil ? FindActor(View.FaceTarget) : nullptr;
		if (!Faced)
		{
			View.FaceTarget = 0;
		}
		else if (!View.MeshYaw.IsSet())
		{
			View.MeshYaw = 0.0f;
		}
		if (View.MeshYaw.IsSet())
		{
			// 대상 쪽(동작 동안)과 서버의 방향(액터의 방향, 그 뒤) 사이의 각을 돌린다.
			float Goal = 0.0f;
			if (const FVector ToTarget = Faced ? Faced->GetActorLocation() - Actor->GetActorLocation() : FVector::ZeroVector; !ToTarget.IsNearlyZero(1.0))
			{
				Goal = FMath::FindDeltaAngleDegrees(Actor->GetActorRotation().Yaw, ToTarget.Rotation().Yaw);
			}
			float& Yaw = View.MeshYaw.GetValue();
			Yaw = FMath::FInterpTo(Yaw, Goal, DeltaTime, FaceTurnSpeed);
			USkeletalMeshComponent* Mesh = ComponentsOf(*Actor).Key;
			// 들여온 메시는 −90° 돌려 둔다(MmoCharacterLook::SetUpBody). 그 위에 더한다.
			Mesh->SetRelativeRotation(FRotator(0.0, -90.0 + Yaw, 0.0));
			if (!Faced && FMath::Abs(Yaw) < 0.5f)
			{
				Mesh->SetRelativeRotation(FRotator(0.0, -90.0, 0.0));
				View.MeshYaw.Reset();
			}
		}
		if (View.FlashUntil.IsSet())
		{
			const double Left = View.FlashUntil.GetValue() - Now;
			if (View.FlashMaterial)
			{
				View.FlashMaterial->SetScalarParameterValue(TEXT("Flash"), Left > 0.0 ? HitFlashOpacity * static_cast<float>(Left / HitFlashSeconds) : 0.0f);
			}
			if (Left <= 0.0)
			{
				const auto [Mesh, Placeholder] = ComponentsOf(*Actor);
				Mesh->SetOverlayMaterial(nullptr);
				Placeholder->SetOverlayMaterial(nullptr);
				View.FlashUntil.Reset();
			}
		}
	}
}

void UMmoEntitySubsystem::ShowWeapon(uint32 Id, AActor& Actor, uint32 ItemId)
{
	FMmoEntityView* View = Views.Find(Id);
	if (!View)
	{
		return;
	}
	View->ShownWeapon = ItemId;
	const auto [Mesh, Placeholder] = ComponentsOf(Actor);
	if (!Mesh->GetSkeletalMeshAsset())
	{
		View->ShownWeapon.Reset();
		return;
	}
	if (!HiddenWeaponMaterial && Cues().HitFlashMaterial())
	{
		HiddenWeaponMaterial = UMaterialInstanceDynamic::Create(Cues().HitFlashMaterial(), this);
		HiddenWeaponMaterial->SetScalarParameterValue(TEXT("Flash"), 0.0f);
	}
	const portfolio::mmo::data::ItemsRow* Item = ItemId != 0 ? GetWorld()->GetGameInstance()->GetSubsystem<UMmoSession>()->Data().Item(ItemId) : nullptr;
	MmoCharacterLook::ShowWeapon(*Mesh, View->Weapon, Item, Visuals, HiddenWeaponMaterial);
}

void UMmoEntitySubsystem::FlashHit(uint32 Id, double Now)
{
	FMmoEntityView* View = Views.Find(Id);
	AActor* Actor = View ? View->Actor.Get() : nullptr;
	UMaterialInterface* Base = Actor ? Cues().HitFlashMaterial() : nullptr;
	if (!Base)
	{
		return;
	}
	TObjectPtr<UMaterialInstanceDynamic>& Material = View->FlashMaterial;
	if (!Material)
	{
		Material = UMaterialInstanceDynamic::Create(Base, this);
	}
	Material->SetScalarParameterValue(TEXT("Flash"), HitFlashOpacity);
	// 모습을 입힌 메시와 자리 표시 가운데 보이는 쪽에 덮는다.
	const auto [Mesh, Placeholder] = ComponentsOf(*Actor);
	(Mesh->IsVisible() ? static_cast<UMeshComponent*>(Mesh) : static_cast<UMeshComponent*>(Placeholder))->SetOverlayMaterial(Material);
	View->FlashUntil = Now + HitFlashSeconds;
}

UMmoCueSubsystem& UMmoEntitySubsystem::Cues() const
{
	return *GetWorld()->GetSubsystem<UMmoCueSubsystem>();
}

TPair<int32, int32> UMmoEntitySubsystem::CueKey(uint32 Id) const
{
	const auto& Entities = GetWorld()->GetGameInstance()->GetSubsystem<UMmoSession>()->World().Entities();
	const auto Found = Entities.find(Id);
	return Found != Entities.end() ? TPair<int32, int32>(Found->second.Info.kind(), KeyOf(Found->second.Info)) : TPair<int32, int32>(0, 0);
}

void UMmoEntitySubsystem::StartCast(const MmoWorld::FCombatEvent& Event, const MmoWorld::FWorldState& World, const MmoData::FGameData& Data)
{
	FMmoEntityView* View = Views.Find(Event.Target);
	const auto Found = World.Entities().find(Event.Target);
	if (Found != World.Entities().end() && (Found->second.Info.progress().kind() == portfolio::mmo::PROGRESS_KIND_GATHER
		|| Found->second.Info.progress().kind() == portfolio::mmo::PROGRESS_KIND_CRAFT))
	{
		// 채집(47)과 제작(48. 팩에 제작 동작이 없어 같은 줍는 동작): 끝나는 틱까지 그 동작을 되풀이한다(남의 것도 보임).
		if (View)
		{
			View->CastEnd = Found->second.Info.progress().end_tick();
		}
		const FMmoEntityVisual* Row = LookOf(Event.Target);
		AActor* Actor = FindActor(Event.Target);
		if (Row && Actor && !Row->Gather.IsNull() && Row->Gather.Get())
		{
			MmoCharacterLook::PlayAction(*ComponentsOf(*Actor).Key, Row->Gather.Get(), true);
		}
		return;
	}
	const portfolio::mmo::data::SkillsRow* Skill = Data.Skill(Event.Skill);
	if (Found == World.Entities().end() || !Skill)
	{
		return;
	}
	AActor* Actor = FindActor(Event.Target);
	if (TrySkillMotion(Event.Target, Event.Skill))
	{
		if (View)
		{
			View->CastEnd.Reset();
		}
	}
	else if (View)
	{
		// 내 예측은 아직 Progress가 없어 시전 시간으로 어림한다.
		const portfolio::mmo::EntityEnter& Info = Found->second.Info;
		View->CastEnd = Info.has_progress() ? Info.progress().end_tick()
			: static_cast<uint32>(World.Clock().Now(FPlatformTime::Seconds())) + MmoWorld::Units::TicksFromMilliseconds(Skill->cast_ms());
		const FMmoEntityVisual* Row = LookOf(Event.Target);
		if (Actor && Row && !Row->Cast.IsNull())
		{
			MmoCharacterLook::PlayAction(*ComponentsOf(*Actor).Key, Row->Cast.Get(), true);
		}
	}
	if (Actor)
	{
		EndCharge(Event.Target);
		AMmoFxActor* Charge = Cues().Play(EMmoCue::SkillCharge, 0, static_cast<int32>(Event.Skill), ChestOf(*Actor), Actor->GetActorRotation(),
			Skill->cast_ms() / 1000.0f);
		if (Charge && View)
		{
			View->Charge = Charge;
		}
	}
}

void UMmoEntitySubsystem::PreviewEffects(const MmoWorld::FWorldState& World, const MmoData::FGameData& Data, double Now)
{
	FString List;
	const AActor* Self = FindActor(World.SelfId());
	if (!Self || !MmoDev::List(TEXT("MmoFxPreview="), List))
	{
		return;
	}
	if (PreviewNext == 0.0)
	{
		// 처음: 목록을 읽고(되풀이) 3초 뒤에 시작한다.
		TArray<FString> Ids;
		List.ParseIntoArray(Ids, TEXT(","));
		for (const FString& Id : Ids)
		{
			PreviewSkills.Add(FCString::Atoi(*Id));
		}
		PreviewNext = Now + 3.0;
	}
	const FVector Forward = Self->GetActorForwardVector() * 400.0;
	const portfolio::mmo::data::SkillsRow* Skill = Data.Skill(PreviewSkill);
	if (PreviewCastAt >= 0.0 && Now >= PreviewCastAt)
	{
		PreviewCastAt = -1.0;
		EndCharge(World.SelfId());
		Cues().Play(EMmoCue::SkillCast, 0, PreviewSkill, ChestOf(*Self), Self->GetActorRotation());
	}
	if (PreviewHitAt >= 0.0 && Now >= PreviewHitAt && Skill)
	{
		PreviewHitAt = -1.0;
		const FVector At = ChestOf(*Self) + (MmoWorld::FCombatState::TargetsOther(*Skill) ? Forward : FVector::ZeroVector);
		Cues().Play(EMmoCue::SkillHit, 0, PreviewSkill, At, Self->GetActorRotation());
	}
	if (PreviewSkills.IsEmpty() || Now < PreviewNext)
	{
		return;
	}
	PreviewSkill = PreviewSkills[0];
	PreviewSkills.RemoveAt(0);
	PreviewSkills.Add(PreviewSkill);
	Skill = Data.Skill(PreviewSkill);
	const double Cast = Skill ? Skill->cast_ms() / 1000.0 : 0.0;
	if (AMmoFxActor* Charge = Cast > 0.0 ? Cues().Play(EMmoCue::SkillCharge, 0, PreviewSkill, ChestOf(*Self), Self->GetActorRotation(), Cast) : nullptr)
	{
		Views.FindChecked(World.SelfId()).Charge = Charge;
	}
	TrySkillMotion(World.SelfId(), PreviewSkill);
	UE_LOG(LogTemp, Display, TEXT("FxPreview: skill %d"), PreviewSkill);
	PreviewCastAt = Now + Cast;
	PreviewHitAt = PreviewCastAt + (Skill ? Skill->hit_delay_ms() / 1000.0 : 0.0);
	PreviewNext = PreviewHitAt + 3.0;
}

void UMmoEntitySubsystem::EndCharge(uint32 Id)
{
	if (FMmoEntityView* View = Views.Find(Id))
	{
		if (View->Charge.IsValid())
		{
			View->Charge->Finish();
		}
		View->Charge.Reset();
	}
}

FRotator UMmoEntitySubsystem::FacingOf(uint32 Caster, uint32 Target) const
{
	const AActor* From = FindActor(Caster);
	const AActor* To = FindActor(Target);
	if (!From)
	{
		return To ? To->GetActorRotation() : FRotator::ZeroRotator;
	}
	const FVector Direction = To && To != From ? (To->GetActorLocation() - From->GetActorLocation()).GetSafeNormal2D() : FVector::ZeroVector;
	return Direction.IsNearlyZero() ? From->GetActorRotation() : Direction.Rotation();
}

void UMmoEntitySubsystem::StopAction(uint32 Id)
{
	if (FMmoEntityView* View = Views.Find(Id))
	{
		View->CastEnd.Reset();
	}
	EndCharge(Id);
	if (AActor* Actor = FindActor(Id); Actor && LookOf(Id))
	{
		MmoCharacterLook::StopAction(*ComponentsOf(*Actor).Key);
	}
}

void UMmoEntitySubsystem::PlayAction(uint32 Id, TSoftObjectPtr<UAnimSequence> FMmoEntityVisual::* Action)
{
	const FMmoEntityVisual* Row = LookOf(Id);
	AActor* Actor = FindActor(Id);
	if (Row && Actor)
	{
		USkeletalMeshComponent& Mesh = *ComponentsOf(*Actor).Key;
		// 시전 동작(되풀이)은 누구든 피격 동작으로 덮지 않는다. 덮으면 시전이 끝날 때까지 시전 동작이 돌아오지 않는다.
		if (const FMmoEntityView* View = Views.Find(Id); Action == &FMmoEntityVisual::Hit && View && View->CastEnd.IsSet())
		{
			return;
		}
		// 몬스터도 타격 전에 피격 몽타주로 바꾸면 공격과 무기 잔상이 함께 끊긴다.
		// 재생 중인 동작을 마칠 때까지 피격 섬광만 표시한다. 사망은 별도로 즉시 처리한다.
		if (Action == &FMmoEntityVisual::Hit)
		{
			const UAnimInstance* Animation = Mesh.GetAnimInstance();
			if (Animation && Animation->IsAnyMontagePlaying())
			{
				return;
			}
		}
		MmoCharacterLook::PlayAction(Mesh, (Row->*Action).Get());
	}
}

void UMmoEntitySubsystem::DrawCombat(const MmoWorld::FWorldState& World, MmoWorld::FCombatState& Combat)
{
	const double Now = FPlatformTime::Seconds();
	Combat.UpdateProjectiles(World, Now);
	// 발사체 번호로 연출을 유지한다. 화살을 그리는 발사체는 기본 파티클을 만들지 않는다.
	TSet<uint32> Flying;
	for (const MmoWorld::FProjectile& Projectile : Combat.Projectiles())
	{
		if (!Projectile.bLaunched)
		{
			continue;
		}
		const FVector Location = MmoCoordinates::ToWorld(Projectile.X, Projectile.Z) + Chest;
		Flying.Add(Projectile.Id);
		const auto Key = CueKey(Projectile.Attacker);
		const FMmoEntityVisual* Look = Visuals ? Visuals->Find(Key.Key, Key.Value) : nullptr;
		if (Arrows.Contains(Projectile.Id) || (Look && Look->Arrow))
		{
			TObjectPtr<AMmoFxActor>& Arrow = Arrows.FindOrAdd(Projectile.Id);
			if (!Arrow && Look)
			{
				Arrow = Cues().StartArrow(Look->Arrow, Look->ArrowTrail, Location);
			}
			if (Arrow)
			{
				const double Travel = MmoWorld::Units::ToMeters(Projectile.Speed * (Now - Projectile.LaunchSeconds)) * 100.;
				Arrow->MoveArrow(Location, MmoCoordinates::ToWorld(Projectile.TargetX, Projectile.TargetZ) + Chest, Travel);
			}
			continue;
		}
		TObjectPtr<UNiagaraComponent>& Effect = ProjectileEffects.FindOrAdd(Projectile.Id);
		if (!Effect)
		{
			// 불러오는 중이거나 이펙트가 상한이면 다음 프레임에 다시 본다.
			Effect = Cues().StartLoop(EMmoCue::Projectile, Key.Key, Key.Value, Location);
		}
		if (Effect)
		{
			Effect->SetWorldLocation(Location);
		}
	}
	for (auto It = Arrows.CreateIterator(); It; ++It)
	{
		if (!Flying.Contains(It.Key()))
		{
			if (It.Value())
			{
				It.Value()->Destroy();
			}
			It.RemoveCurrent();
		}
	}
	for (auto It = ProjectileEffects.CreateIterator(); It; ++It)
	{
		if (!Flying.Contains(It.Key()))
		{
			Cues().StopLoop(It.Value());
			It.RemoveCurrent();
		}
	}

	// 직선 발사체는 모델이 답한 자리(나간 자리와 틱에서 어림한 서버 틱까지)에 그리고, 끝 사건이나 쏜 쪽의 나감으로 목록에서 빠지면 그 자리에서 지운다.
	const double ServerTick = World.Clock().Now(Now);
	TSet<uint32> Lines;
	for (const MmoWorld::FLineProjectile& Line : Combat.LineProjectiles())
	{
		const MmoWorld::FPose Pose = Line.At(ServerTick);
		const FVector Location = MmoCoordinates::ToWorld(Pose.X, Pose.Z) + Chest;
		TObjectPtr<UNiagaraComponent>& Effect = LineEffects.FindOrAdd(Line.Id);
		if (!Effect)
		{
			Effect = Cues().StartLoop(EMmoCue::Projectile, CueKey(Line.Caster).Key, CueKey(Line.Caster).Value, Location);
		}
		if (Effect)
		{
			Effect->SetWorldLocation(Location);
		}
		Lines.Add(Line.Id);
	}
	for (auto It = LineEffects.CreateIterator(); It; ++It)
	{
		if (!Lines.Contains(It.Key()))
		{
			Cues().StopLoop(It.Value());
			It.RemoveCurrent();
		}
	}

	// 때가 된 스킬의 맞는 연출을 튼다(그 자리의 개체가 나갔으면 버림).
	for (int32 Index = PendingHits.Num() - 1; Index >= 0; --Index)
	{
		if (Now < PendingHits[Index].At)
		{
			continue;
		}
		if (const AActor* At = FindActor(PendingHits[Index].Anchor))
		{
			Cues().Play(EMmoCue::SkillHit, 0, static_cast<int32>(PendingHits[Index].Skill), ChestOf(*At),
				FacingOf(PendingHits[Index].Caster, PendingHits[Index].Anchor));
		}
		PendingHits.RemoveAtSwap(Index);
	}

	// 대상의 발밑에 납작한 원을 둔다.
	const AActor* Target = Combat.Target() != 0 ? FindActor(Combat.Target()) : nullptr;
	if (!TargetMarker && Target)
	{
		TargetMarker = SpawnMarker(TEXT("Cylinder"), FVector(1.2, 1.2, 0.02), TargetColor);
	}
	if (TargetMarker)
	{
		TargetMarker->SetActorHiddenInGame(!Target);
		if (Target)
		{
			TargetMarker->SetActorLocation(Target->GetActorLocation() + FVector(0.0, 0.0, 2.0));
		}
	}
}

AStaticMeshActor* UMmoEntitySubsystem::SpawnMarker(const TCHAR* Shape, const FVector& Scale, const FLinearColor& Color, UMaterialInterface* Material)
{
	if (!MarkerMaterial)
	{
		// 맵의 자리 표시와 같은 머티리얼(커스텀 프리미티브 데이터 0–2가 색. create_content.py).
		MarkerMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Placeholder.M_Placeholder"));
	}
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AStaticMeshActor* Marker = GetWorld()->SpawnActor<AStaticMeshActor>(FVector::ZeroVector, FRotator::ZeroRotator, Spawn);
	Marker->SetMobility(EComponentMobility::Movable);
	UStaticMeshComponent* Mesh = Marker->GetStaticMeshComponent();
	Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), Shape, Shape)));
	Mesh->SetMaterial(0, Material ? Material : MarkerMaterial.Get());
	Mesh->SetDefaultCustomPrimitiveDataVector4(0, FVector4(Color.R, Color.G, Color.B, 1.0));
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(false);
	Marker->SetActorScale3D(Scale);
	return Marker;
}

AActor* UMmoEntitySubsystem::SpawnPet(uint32 PetId, const FVector& Location)
{
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AMmoEntityActor* Pet = GetWorld()->SpawnActor<AMmoEntityActor>(Location, FRotator::ZeroRotator, Spawn);
	const FMmoEntityVisual* Row = Visuals ? Visuals->Find(UMmoEntityVisuals::PetKind(), static_cast<int32>(PetId)) : nullptr;
	// 펫의 모습은 둘뿐이고 처음 꺼낼 때 한 번만 불러오므로 기다려 불러온다.
	if (Row && Row->Mesh.LoadSynchronous() && Row->Animation.LoadSynchronous())
	{
		MmoCharacterLook::Apply(Pet->Mesh(), Pet->PlaceholderMesh(), Row->Mesh.Get(), Row->Animation.Get(), Row->Scale);
	}
	else
	{
		MmoCharacterLook::ShowPlaceholder(Pet->Mesh(), Pet->PlaceholderMesh(), LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")),
			Visuals ? Visuals->PlaceholderMaterial.Get() : nullptr, PetId == 1 ? FLinearColor(1.0f, 0.75f, 0.35f) : FLinearColor(0.85f, 0.9f, 1.0f), FVector(0.35));
	}
	Pet->Mesh().SetCastShadow(false);
	Pet->PlaceholderMesh().SetCastShadow(false);
	return Pet;
}

double UMmoEntitySubsystem::BodyHeight(uint32 Id) const
{
	const FMmoEntityVisual* Row = LookOf(Id);
	const USkeletalMesh* Mesh = Row ? Row->Mesh.Get() : nullptr;
	return Mesh ? Mesh->GetImportedBounds().BoxExtent.Z * 2.0 * Row->Scale : 180.0;
}

void UMmoEntitySubsystem::LoadLook(const FMmoEntityVisual& Row, FStreamableDelegate Loaded)
{
	const TSharedPtr<FStreamableHandle> Handle = Streamable.RequestAsyncLoad(Row.Paths(), MoveTemp(Loaded));
	// 같은 줄의 다음 요청은 같은 에셋이라 첫 핸들만 잡아 두면 된다.
	if (!LookLoads.Contains(&Row))
	{
		LookLoads.Add(&Row, Handle);
	}
}

void UMmoEntitySubsystem::ShowEntity(uint32 Id, AActor& Actor, const portfolio::mmo::EntityEnter& Info)
{
	if (!Visuals)
	{
		return;
	}
	const auto [Mesh, Placeholder] = ComponentsOf(Actor);
	const FMmoEntityVisual* Row = Visuals->Find(Info.kind(), KeyOf(Info));
	// 움직이지 않는 개체(채집물, 바닥 아이템)는 스태틱 메시 하나다. 불러오는 동안은 종류의 자리 표시다.
	if (Row && !Row->Prop.IsNull())
	{
		if (UStaticMesh* Prop = Row->Prop.Get())
		{
			MmoCharacterLook::ApplyProp(*Mesh, *Placeholder, Prop, Row->Scale);
			return;
		}
		const FMmoPlaceholder* Look = Visuals->PlaceholderOf(Info.kind());
		MmoCharacterLook::ShowPlaceholder(*Mesh, *Placeholder, Look ? Look->Mesh.Get() : nullptr, Visuals->PlaceholderMaterial, Look ? Look->Color : FLinearColor::White,
			Look ? Look->Scale : FVector(0.6, 0.6, 1.8));
		const TWeakObjectPtr<AActor> Requested(&Actor);
		LoadLook(*Row, FStreamableDelegate::CreateWeakLambda(this, [this, Id, Requested, Row]()
		{
			AActor* Current = FindActor(Id);
			if (Requested.IsValid() && Current == Requested.Get() && Row->Prop.Get())
			{
				const auto [LoadedMesh, LoadedPlaceholder] = ComponentsOf(*Current);
				MmoCharacterLook::ApplyProp(*LoadedMesh, *LoadedPlaceholder, Row->Prop.Get(), Row->Scale);
			}
		}));
		return;
	}
	// 피격 동작이 없는 모델도 있다(슬라임, 해골. 91).
	if (Row && Row->Mesh.Get() && Row->Animation.Get() && Row->Attack.Get() && (Row->Hit.IsNull() || Row->Hit.Get()) && Row->Death.Get())
	{
		MmoCharacterLook::Apply(*Mesh, *Placeholder, Row->Mesh.Get(), Row->Animation.Get(), Row->Scale);
		Views.FindChecked(Id).Look = Row;
		ShowDeadIfDead(Id, *Mesh, *Placeholder, Row);
		return;
	}

	const FMmoPlaceholder* Look = Visuals->PlaceholderOf(Info.kind());
	MmoCharacterLook::ShowPlaceholder(*Mesh, *Placeholder, Look ? Look->Mesh.Get() : nullptr, Visuals->PlaceholderMaterial, Look ? Look->Color : FLinearColor::White,
		Look ? Look->Scale : FVector(0.6, 0.6, 1.8));
	ShowDeadIfDead(Id, *Mesh, *Placeholder, nullptr);
	if (!Row)
	{
		// 표에 줄이 없는 템플릿은 종류의 자리 표시로 남는다(그림은 91이 줄을 더함).
		return;
	}

	const TWeakObjectPtr<AActor> Requested(&Actor);
	const double Started = FPlatformTime::Seconds();
	LoadLook(
		*Row,
		FStreamableDelegate::CreateWeakLambda(this, [this, Id, Requested, Row, Started]()
		{
			// 그동안 개체가 나갔거나 다시 들어와 다른 액터가 되었으면 버린다(새 액터는 자기 요청을 따로 했다).
			AActor* Current = FindActor(Id);
			if (!Requested.IsValid() || Current != Requested.Get() || !Row->Mesh.Get() || !Row->Animation.Get())
			{
				return;
			}

			const auto [LoadedMesh, LoadedPlaceholder] = ComponentsOf(*Current);
			MmoCharacterLook::Apply(*LoadedMesh, *LoadedPlaceholder, Row->Mesh.Get(), Row->Animation.Get(), Row->Scale);
			Views.FindChecked(Id).Look = Row;
			ShowDeadIfDead(Id, *LoadedMesh, *LoadedPlaceholder, Row);
			UE_LOG(LogMmoNet, Display, TEXT("Loaded the look of entity %u in %.0f ms"), Id, (FPlatformTime::Seconds() - Started) * 1000.0);
		}));
}

void UMmoEntitySubsystem::ShowDeadIfDead(uint32 Id, USkeletalMeshComponent& Mesh, UStaticMeshComponent& Placeholder, const FMmoEntityVisual* Row)
{
	// 죽은 채 시야에 들어온 개체(EntityEnter의 "죽었는지")는 처음부터 쓰러진 자세다.
	const auto& Entities = GetWorld()->GetGameInstance()->GetSubsystem<UMmoSession>()->World().Entities();
	const auto Found = Entities.find(Id);
	if (Found != Entities.end() && Found->second.Info.dead())
	{
		MmoCharacterLook::SetDead(Mesh, Placeholder, Row ? Row->Death.Get() : nullptr, true, true);
	}
}

TStatId UMmoEntitySubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UMmoEntitySubsystem, STATGROUP_Tickables);
}

bool UMmoEntitySubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}
