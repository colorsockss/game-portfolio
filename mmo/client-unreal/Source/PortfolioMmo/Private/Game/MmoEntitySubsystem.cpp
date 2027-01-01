#include "Game/MmoEntitySubsystem.h"

#include "Game/MmoDev.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Game/MmoCharacter.h"
#include "Game/MmoCharacterLook.h"
#include "Game/MmoCoordinates.h"
#include "Game/MmoCueSubsystem.h"
#include "Game/MmoEntityActor.h"
#include "Game/MmoGroundContacts.h"
#include "Game/MmoEntityVisuals.h"
#include "Game/MmoFxActor.h"
#include "Game/MmoCombatFacing.h"
#include "Game/MmoNpcFacing.h"
#include "Game/MmoPlayerCover.h"
#include "Game/MmoCompanionPlacement.h"
#include "Game/MmoCrowdSpacing.h"
#include "Game/MmoSwordWake.h"
#include "Game/MmoArrowFlight.h"
#include "Game/MmoStrikes.h"
#include "Camera/PlayerCameraManager.h"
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
#include "Screen/LootLayout.h"
#include "UI/ViewModels/MmoItemSlotViewModel.h"
#include "World/FieldMap.h"
#include "World/Interaction.h"
#include "World/PetFollow.h"
#include "World/Units.h"

namespace
{
	/** 공격·스킬 동작 동안 대상 쪽을 보는 시간(초). 동작(0.75–1.2초)의 휘두름이 끝날 즈음까지이고, 그 뒤 서버의 방향으로 돌아온다. */
	constexpr double FaceSeconds = 0.7;
	/** 피격 번쩍임의 길이(초)와 처음 불투명도. 여럿에게 맞을 때 내 캐릭터가 계속 하얗게 뜨지 않게 나는 약하게 둔다. */
	constexpr double HitFlashSeconds = 0.085;
	/** 스킬에 맞은 몸이 그 스킬의 색으로 식는 시간(초). */
	constexpr double SkillGlowSeconds = 0.26;
	constexpr double BuffGlowDelay = 0.2;
	constexpr float SelfFlashOpacity = 0.19f;
	constexpr float HitFlashOpacity = 0.5f;
	/** 스킬이 맞는 때가 지나도 이만큼(초)은 들어온 피해를 그 스킬의 것으로 본다. */
	constexpr double StrikingSlack = .15;

	/** 맞은 몸의 키(cm)에 맞춘 타격 이펙트의 배율(AMmoFxActor::Grow). 사람의 키가 1이다. */
	double HitSize(double Height)
	{
		return FMath::Clamp(Height / 180., .8, 1.25);
	}

	constexpr float CriticalFlashOpacity = 0.9f;

	float FlashOpacity(double SecondsLeft, float Peak)
	{
		return Peak * static_cast<float>(FMath::Clamp(SecondsLeft / HitFlashSeconds, 0., 1.));
	}

	/** 스킬을 받은 몸의 빛. A가 0.6에서 0으로 식는다(더 세면 몸의 음영이 지워져 한 색의 덩어리로 보임). 강화처럼 나중에 켜지는 빛은 그때까지 0이다. */
	FLinearColor GlowAt(const FMmoEntityView& View, double SecondsLeft)
	{
		const bool bLit = View.GlowSeconds > 0. && SecondsLeft <= View.GlowSeconds + HitFlashSeconds;
		return View.Glow.CopyWithNewOpacity(bLit ? .6f * static_cast<float>(FMath::Square(FMath::Clamp(SecondsLeft / View.GlowSeconds, 0., 1.))) : 0.f);
	}

	/** 냉기가 거는 감속(Effects의 줄)과 그 서리가 몸에 앉고 떨어지는 시간(초). */
	constexpr uint32 FrostSlow = 5;
	constexpr float CoatRiseSeconds = 0.12f;
	constexpr float CoatMeltSeconds = 0.35f;

	/** 연출을 트는 높이(언리얼 단위): 가슴(1 m). */
	const FVector Chest(0.0, 0.0, 100.0);

	/** 채집과 제작에서 손놀림 하나의 간격(초). */
	constexpr double WorkSeconds = 1.;

	/** 회오리가 한 바퀴를 다 도는 동작의 자리(초)와, 빨라진 재생에서 그때까지 걸리는 시간(초). */
	constexpr float WhirlSeconds = 24.f / 30.f;
	constexpr double WhirlBusy = .64;

	/** 동작을 다른 평타로 덮어도 되는 때(초). */
	double BusyAfter(uint32 SkillId, double Start, double Strike)
	{
		return SkillId == 104 ? Start + WhirlBusy : Strike + MmoStrikes::FollowThrough;
	}

	bool IsPlayerMage(const FMmoEntityVisual* Look)
	{
		return Look && Look->Kind == UMmoEntityVisuals::PlayerKind() && Look->Key == UMmoEntityVisuals::MageKey();
	}

	// 충전광과 탄이 같은 자리에서 이어지도록 실제 재생 중인 평타로 발사 위치를 고른다.
	FName AttackFocus(const FMmoEntityVisual* Look, const USkeletalMeshComponent* Body)
	{
		if (Body && IsPlayerMage(Look))
		{
			static const FName Palm(TEXT("middle_l"));
			const auto* Anim = Cast<UMmoAnimInstance>(Body->GetAnimInstance());
			if (Anim && Anim->ActionTime(Look->Skill.Get()) >= 0.f && Body->DoesSocketExist(Palm))
			{
				return Palm;
			}
		}
		// 활은 살촉에 바람을 모은다.
		return Look && Look->Arrow ? UMmoEntityVisuals::ArrowPoint : UMmoEntityVisuals::FocusSocket;
	}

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
	bool IsBoss(const portfolio::mmo::EntityEnter& Info, const MmoData::FGameData& Data)
	{
		const auto* Row = Info.kind() == portfolio::mmo::ENTITY_KIND_MONSTER ? Data.Monster(Info.template_id()) : nullptr;
		return Row && Row->kind() == portfolio::mmo::data::MONSTER_KIND_BOSS;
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

	/** 메시에 구운 무기의 칸(MI_<직업>_Weapon)에만 빛을 덧씌운다. */
	void ShineWeapon(USkeletalMeshComponent& Body, UMaterialInterface* Aura)
	{
		const USkeletalMesh* Asset = Body.GetSkeletalMeshAsset();
		const int32 Slot = Asset ? Asset->GetMaterials().IndexOfByPredicate([](const FSkeletalMaterial& Each) { return GetNameSafe(Each.MaterialInterface).Contains(TEXT("Weapon")); }) : INDEX_NONE;
		if (Slot == INDEX_NONE || (Body.MaterialSlotsOverlayMaterial.IsValidIndex(Slot) ? Body.MaterialSlotsOverlayMaterial[Slot].Get() : nullptr) == Aura)
		{
			return;
		}
		if (auto* Light = Cast<UMaterialInstanceDynamic>(Aura))
		{
			// 활만 왼손에 든다.
			const FName Left(TEXT("Weapon_L"));
			const FName Hand = Asset->GetRefSkeleton().FindBoneIndex(Left) != INDEX_NONE ? Left : FName(TEXT("Weapon_R"));
			Light->SetVectorParameterValue(TEXT("Grip"), FLinearColor(Asset->GetComposedRefPoseMatrix(Hand).GetOrigin()));
			Light->SetVectorParameterValue(TEXT("Spine"), FLinearColor(Asset->GetComposedRefPoseMatrix(FName(TEXT("spine_03"))).GetOrigin()));
		}
		Body.MaterialSlotsOverlayMaterial.SetNum(Slot + 1);
		Body.MaterialSlotsOverlayMaterial[Slot] = Aura;
		Body.MarkRenderStateDirty();
	}
}

void UMmoEntitySubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	UMmoSession* Session = GetWorld()->GetGameInstance()->GetSubsystem<UMmoSession>();
	MmoWorld::FWorldState& World = Session->World();

	// 나간 것을 먼저 지워야, 같은 프레임에 나갔다가 다시 들어온 개체가 새 액터로 만들어진다.
	for (const uint32 Id : World.TakeLeft())
	{
		// 그 개체의 그리기 상태(모습, 무기, 돌린 각, 번쩍임, 그림자)는 액터와 함께 통째로 없어진다.
		EndCharge(Id, true);
		FMmoEntityView View;
		const float Visible = Views.RemoveAndCopyValue(Id, View) ? View.Shown.Get(0.0f) : 0.0f;
		View.Snare.Clear();
		View.Vines.Clear();
		View.Stars.Clear();
		View.Might.Clear();
		View.Guard.Clear();
		if (AMmoFxActor* Lens = View.StarLens.Get())
		{
			Lens->Destroy();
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
		// 같은 자리로 다시 들어오면 이미 있던 몬스터가 모두 되살아난 것처럼 보인다.
		SettledAt = FPlatformTime::Seconds() + 1.5;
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
	TOptional<MmoScreen::FLootLayout> Loot;
	for (const uint32 Id : Entered)
	{
		const auto Found = World.Entities().find(Id);
		if (Found == World.Entities().end() || Views.Contains(Id))
		{
			continue;
		}
		const MmoWorld::FEntity& Entity = Found->second;
		const bool bLoot = Entity.Info.kind() == portfolio::mmo::ENTITY_KIND_GROUND_ITEM;
		FVector Location = MmoCoordinates::ToWorld(Entity.X, Entity.Z);
		if (const auto* Field = Session->Field(); bLoot && Field)
		{
			if (!Loot)
			{
				Loot.Emplace();
				for (const auto& Entry : Views)
				{
					const auto Existing = World.Entities().find(Entry.Key);
					if (Entry.Value.Actor && Existing != World.Entities().end()
						&& Existing->second.Info.kind() == portfolio::mmo::ENTITY_KIND_GROUND_ITEM)
					{
						const FVector At = Entry.Value.Actor->GetActorLocation();
						Loot->Reserve({ MmoCoordinates::ToX(At), MmoCoordinates::ToZ(At) });
					}
				}
			}
			const auto Spot = Loot->Place({ Entity.X, Entity.Z }, [&](auto Point)
			{
				return Field->HasLine(Entity.X, Entity.Z, Point.X, Point.Z);
			});
			Location = MmoCoordinates::ToWorld(Spot.X, Spot.Z);
			if (Spot.X != Entity.X || Spot.Z != Entity.Z)
			{
				UE_LOG(LogMmoNet, Verbose, TEXT("Loot %u drawn at (%d,%d), server position (%d,%d)"), Id, Spot.X, Spot.Z, Entity.X, Entity.Z);
			}
		}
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
			if (bLoot)
			{
				Other->FitLootPick();
				const portfolio::mmo::data::ItemsRow* Item = Session->Data().Item(Entity.Info.item_id());
				const bool bGraded = Item && Item->grade() != portfolio::mmo::data::ITEM_GRADE_COMMON;
				// 칸 테두리의 색을 제곱해 빛에서도 원색으로 남긴다. 일반 등급은 옅은 금빛 반짝임만 둔다.
				FLinearColor Glow = bGraded ? UMmoItemSlotViewModel::GradeColor(Item->grade()) : FLinearColor(1.f, .74f, .30f);
				Glow = Glow * Glow * (bGraded ? 5.f : 2.2f);
				Other->Gleam(Glow, bGraded ? Item->grade() - portfolio::mmo::data::ITEM_GRADE_COMMON : 0);
			}
			Other->Loom(IsBoss(Entity.Info, Session->Data()) && !Entity.Info.dead());
#if WITH_EDITOR
			// 에디터의 아웃라이너에서 찾기 쉽게 한다. 머리 위의 이름은 이름표 층(backlog 16)이 그린다.
			if (!Entity.Info.name().empty())
			{
				Other->SetActorLabel(UTF8_TO_TCHAR(Entity.Info.name().c_str()));
			}
#endif
			Views.Add(Id).Actor = Other;
			ShowEntity(Id, *Other, Entity.Info);
			// 시야는 이보다 멀어서, 이만큼 가까이 들어오는 몬스터는 그 자리에서 되살아난 것이다.
			if (Entity.Info.kind() == portfolio::mmo::ENTITY_KIND_MONSTER && !Entity.Info.dead() && FPlatformTime::Seconds() > SettledAt
				&& FVector::Dist2D(Location, SettledSpot) < 1600.)
			{
				Cues().Play(EMmoCue::Emerge, 0, 0, ChestOf(*Other));
			}
		}
	}

	const double Now = FPlatformTime::Seconds();
	SpaceMonsters(World, Session->Data(), Session->Combat().Target(), Now);
	for (TPair<uint32, FMmoEntityView>& Pair : Views)
	{
		if (Pair.Key == World.SelfId())
		{
			// 내 캐릭터는 이동 컴포넌트가 옮기므로 그 속도로 달리고, 그 자리를 모델에 넣는다(발사체가 여기서 나가고 여기로 옴).
			AMmoCharacter* Self = CastChecked<AMmoCharacter>(Pair.Value.Actor);
			MmoCharacterLook::SetSpeed(*Self->GetMesh(), Self->GetVelocity().Size2D());
			if (FVector::Dist2D(Self->GetActorLocation(), SettledSpot) > 1000.)
			{
				SettledAt = Now + 1.5;
			}
			SettledSpot = Self->GetActorLocation();
			const FVector SelfLocation = Self->GetActorLocation();
			World.SetSelfPosition(MmoCoordinates::ToX(SelfLocation), MmoCoordinates::ToZ(SelfLocation), MmoCoordinates::ToYaw(Self->GetActorRotation()));
			continue;
		}
		const MmoWorld::FEntity& Entity = World.Entities().at(Pair.Key);
		// 전리품은 정지 개체다. 옆의 것을 주워도 입장 때 정한 표시 위치를 유지한다.
		if (Entity.Info.kind() == portfolio::mmo::ENTITY_KIND_GROUND_ITEM)
		{
			continue;
		}
		AMmoEntityActor* Other = CastChecked<AMmoEntityActor>(Pair.Value.Actor);
		const MmoWorld::FPose Pose = World.DrawnPose(Entity, Now);
		FVector Location = MmoCoordinates::ToWorld(Pose.X, Pose.Z);
		if (Entity.Info.kind() == portfolio::mmo::ENTITY_KIND_SUMMON)
		{
			// 메시·이름표·선택 영역이 함께 움직인다. 월드 모델과 패킷의 좌표는 그대로 둔다.
			const AActor* Owner = FindActor(Entity.Info.summon_owner_id());
			const auto* Field = Session->Field();
			if (Owner && Field && !Entity.Info.dead())
			{
				const APlayerController* PC = GetWorld()->GetFirstPlayerController();
				const float Yaw = PC && PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraRotation().Yaw : 0.f;
				const FVector Right = FRotator(0., Yaw, 0.).RotateVector(FVector::RightVector);
				const auto Clear = [&](float Slide)
				{
					const FVector End = Location + Right * Slide;
					return Field->CanWalkLine(MmoCoordinates::ToX(Location), MmoCoordinates::ToZ(Location),
						MmoCoordinates::ToX(End), MmoCoordinates::ToZ(End));
				};
				Pair.Value.SummonSlide = MmoCompanionPlacement::Slide(Location - Owner->GetActorLocation(), Right,
					Pair.Value.SummonSlide, DeltaTime, Clear);
				Location += Right * Pair.Value.SummonSlide.GetValue();
				Location.Z = AMmoTerrain::GroundZ(Location.X, Location.Y);
			}
			else
			{
				Pair.Value.SummonSlide.Reset();
			}
			ArriveSummon(Pair.Value, Entity.Info.summon_owner_id(), Location, Now, Session->Data());
		}
		// 쓰러진 동안에는 마지막 자리에 남긴다. 이름표와 선택 영역도 같은 액터를 따라간다.
		if (Entity.Info.kind() == portfolio::mmo::ENTITY_KIND_MONSTER &&
			(!Pair.Value.CrowdGoal.IsZero() || !Pair.Value.CrowdShift.IsZero()))
		{
			if (!Entity.Info.dead())
			{
				const auto* Field = Session->Field();
				const auto Clear = [&](const FVector& Shift)
				{
					const FVector End = Location + Shift;
					return Field && Field->CanWalkLine(MmoCoordinates::ToX(Location), MmoCoordinates::ToZ(Location),
						MmoCoordinates::ToX(End), MmoCoordinates::ToZ(End));
				};
				Pair.Value.CrowdShift = MmoCrowdSpacing::Ease(Pair.Value.CrowdShift, Pair.Value.CrowdGoal, DeltaTime, Clear);
			}
			Location += Pair.Value.CrowdShift;
			Location.Z = AMmoTerrain::GroundZ(Location.X, Location.Y);
		}
		// 다른 캐릭터는 이번 프레임에 보간이 옮긴 거리로 달리는 속도를 정한다.
		const double Speed = DeltaTime > 0 ? FVector::Dist2D(Location, Other->GetActorLocation()) / DeltaTime : 0;
		MmoCharacterLook::SetSpeed(Other->Mesh(), Speed);
		Other->SetActorLocationAndRotation(Location, MmoCoordinates::ToRotator(Pose.Yaw));
		const portfolio::mmo::EntityEnter& Info = Entity.Info;
		if (Info.kind() == portfolio::mmo::ENTITY_KIND_SUMMON && Pair.Value.Look)
		{
			// 정령의 청록색 눈과 옷자락에만 수정의 발광을 쓴다. 손이 목표에 닿는 0.3초에 맞춘다.
			const auto* Anim = Cast<UMmoAnimInstance>(Other->Mesh().GetAnimInstance());
			const float T = Anim ? Anim->ActionTime(Pair.Value.Look->Attack.Get()) : -1.f;
			const float Flash = FMath::SmoothStep(.075f, .3f, T) * (1.f - FMath::SmoothStep(.3f, .62f, T));
			const float Fresh = Pair.Value.BornAt ? 1.f - FMath::Clamp((Now - *Pair.Value.BornAt - MmoCompanionPlacement::RevealSeconds) / MmoCompanionPlacement::CoolSeconds, 0., 1.) : 0.f;
			Other->Mesh().SetCustomPrimitiveDataFloat(1, Info.dead() ? 0.f : .27f + .88f * Flash + 2.2f * Fresh * Fresh);
		}
		if (Info.kind() == portfolio::mmo::ENTITY_KIND_MONSTER || Info.kind() == portfolio::mmo::ENTITY_KIND_SUMMON)
		{
			// 원거리 포즈 보간 중에도 잔상은 매 프레임 진행해 무기보다 앞선다.
			// 몽타주 동안만 본을 매번 갱신하고 이동과 대기에서는 다시 최적화한다.
			const UAnimInstance* Animation = Other->Mesh().GetAnimInstance();
			Other->Mesh().bEnableUpdateRateOptimizations = Info.dead() || !Animation || !Animation->IsAnyMontagePlaying();
		}
	}

	// 실제로 걸린 상태와 장비만 그린다. 빗나간 직선 발사체의 종료만으로는 감속이 생기지 않는다.
	const double ServerTick = World.Clock().Now(Now);
	for (TPair<uint32, FMmoEntityView>& Pair : Views)
	{
		const uint32 Id = Pair.Key;
		const auto Found = World.Entities().find(Id);
		AActor* Actor = Pair.Value.Actor;
		if (Found == World.Entities().end() || !Actor)
		{
			continue;
		}
		if (Found->second.Info.effects_size() || Pair.Value.Snare.EndTick || Pair.Value.Vines.EndTick || Pair.Value.Stars.EndTick || Pair.Value.Might.EndTick || Pair.Value.Guard.EndTick || Pair.Value.Frost > 0.f || Pair.Value.Mire > 0.f)
		{
			DrawConditions(Id, Pair.Value, Found->second.Info, Session->Data(), ServerTick);
		}
		if (!Pair.Value.Look || Found->second.Info.kind() != portfolio::mmo::ENTITY_KIND_PLAYER)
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
	MmoWorld::FCombatState& Combat = Session->Combat();
	World.Expire(Now);
	// 지금 보낸 요청이 서버에 닿을 때의 자리로 본다: 어림한 서버 틱은 오는 길만큼 늦고, 요청은 가는 길만큼 더 걸린다.
	const double RoundTrip = GetWorld()->GetGameInstance()->GetSubsystem<UMmoConnection>()->Latency().Milliseconds().value_or(0.0) / 1000.0;
	World.Advance(Now + RoundTrip);
	Combat.SetRoundTrip(RoundTrip);
	for (const MmoWorld::FCombatEvent& Event : Combat.TakeEvents())
	{
		// 나를 대상으로 한 공격의 공격자는 그릴 캐릭터를 고를 때 앞에 둔다(59).
		if ((Event.Kind == MmoWorld::ECombatEventKind::Swing || Event.Kind == MmoWorld::ECombatEventKind::Damage) && Event.Target == World.SelfId())
		{
			Drawing.NoteAttack(Event.Attacker, Now);
		}
		if (Event.Kind == MmoWorld::ECombatEventKind::Swing)
		{
			const auto Attacker = World.Entities().find(Event.Attacker);
			const auto Attack = Attacker != World.Entities().end() ? MmoWorld::FCombatState::AttackOf(Attacker->second.Info, Session->Data()) : std::nullopt;
			PlayStrike(Event.Attacker, 0, Attack ? Attack->HitDelayMs / 1000. : 0.);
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
			if (Event.Skill != 0)
			{
				DropHits(Event.Target, Event.Skill);
			}
		}
		else if (Event.Kind == MmoWorld::ECombatEventKind::Stun)
		{
			DropHits(Event.Target);
			if (FMmoEntityView* View = Views.Find(Event.Target))
			{
				View->NextStrike.Reset();
				// 이미 맞은 동작은 마무리하고, 맞지 않게 된 것만 끊는다.
				if (Now < View->StrikeAt)
				{
					StopAction(Event.Target);
				}
			}
		}
		else if (Event.Kind == MmoWorld::ECombatEventKind::Damage)
		{
			PlayAction(Event.Target, &FMmoEntityVisual::Hit);
			// 피해에는 스킬 번호가 없다(직선 발사체만 있음). 때리는 쪽이 스킬을 치는 중이면 그 스킬의 피해로 본다.
			const FMmoEntityView* Striker = Views.Find(Event.Attacker);
			uint32 Struck = Event.Skill ? Event.Skill : Striker && Now < Striker->StrikingUntil ? Striker->StrikingSkill : 0;
			const auto Victim = World.Entities().find(Event.Target);
			if (Struck && !Event.Skill && Victim != World.Entities().end() && Victim->second.Info.dead() && MmoStrikes::Misses(Striker->StrikingUntil - StrikingSlack - Now, true))
			{
				// 스킬이 맞기 전에 평타로 쓰러졌다. 스킬은 빗나가므로 평타의 자국을 그린다.
				Struck = 0;
			}
			FlashHit(Event.Target, Struck, Now, Event.Target == World.SelfId() ? SelfFlashOpacity : Event.bCritical ? CriticalFlashOpacity : HitFlashOpacity);
			if (AMmoCharacter* Self = Event.Target == World.SelfId() && Event.Damage > 0 ? Cast<AMmoCharacter>(FindActor(Event.Target)) : nullptr)
			{
				Self->Shake();
			}
			if (AActor* Target = FindActor(Event.Target))
			{
				const FVector Impact = ImpactOf(Event.Attacker, Event.Target, *Target);
				const TPair<int32, int32> Key = CueKey(Event.Attacker);
				const EMmoCue Cue = Event.bCritical ? EMmoCue::Critical : EMmoCue::Hit;
				const portfolio::mmo::data::SkillsRow* Used = Struck ? Session->Data().Skill(Struck) : nullptr;
				if (Used && !Event.bCritical && MmoWorld::FCombatState::TargetsOther(*Used) && Used->kind() != portfolio::mmo::data::SKILL_KIND_AREA_DAMAGE)
				{
					// 한 대상을 치는 스킬은 그 몸에 제 타격을 그린다. 평타의 자국까지 겹치면 스킬이 모두 같아 보인다.
					Cues().PlaySound(Cue, Key.Key, Key.Value, Impact);
				}
				else if (AMmoFxActor* Shape = Cues().Play(Cue, Key.Key, Key.Value, Impact, FacingOf(Event.Attacker, Event.Target), 0.f,
					Struck ? Cues().GlowOf(static_cast<int32>(Struck)) : FLinearColor::Transparent))
				{
					// 평타의 자국도 스킬(Fit)과 같은 비율로 몸에 맞춘다.
					const double Size = HitSize(BodyHeight(Event.Target));
					Shape->Grow(Size);
					const bool bArea = Used && Used->kind() == portfolio::mmo::data::SKILL_KIND_AREA_DAMAGE;
					if (bArea && MmoWorld::FCombatState::TargetsOther(*Used))
					{
						// 먼 곳에 떨어뜨리는 광역(화살비, 운석)은 하늘에서 내리꽂힌다. 때린 이 쪽으로 눕히면 빗발을 가로지르는 막대로 보인다.
						Shape->SetActorRotation(FRotator(-74., Shape->GetActorRotation().Yaw, 0.));
					}
					if (!bArea)
					{
						// 회오리는 피해가 들어올 때 칼이 이미 다른 쪽을 돌고 있다. 칼을 따르면 맞은 몸을 벗어나 빛 덩어리만 떠 있으므로, 맞은 자리에 눕힌다.
						Shape->Follow(SwordOf(Event.Attacker));
					}
					Shape->LiftGround((AMmoTerrain::GroundZ(Impact.X, Impact.Y) + Chest.Z - Impact.Z) / Size);
				}
				// 치는 중에 들어온 피해라도 맞을 때보다 한참 이르면 앞서 휘두른 평타의 것이다.
				if (Event.Damage > 0 && (Event.Skill != 0 || (Struck != 0 && Striker->StrikingUntil - Now < .35)))
				{
					PlaySkillHit(Struck, Event.Attacker, Event.Target, EMmoCue::SkillWound);
				}
				if (Event.Skill != 0)
				{
					PlaySkillHit(Event.Skill, Event.Attacker, Event.Target, EMmoCue::SkillHit);
				}
			}
		}
		else if (Event.Kind == MmoWorld::ECombatEventKind::Death || Event.Kind == MmoWorld::ECombatEventKind::Revive)
		{
			const bool bDead = Event.Kind == MmoWorld::ECombatEventKind::Death;
			if (bDead)
			{
				DropHits(Event.Target);
				for (FPendingHit& Hit : PendingHits)
				{
					const portfolio::mmo::data::SkillsRow* Skill = Session->Data().Skill(Hit.Skill);
					// 늦게 떨어지는 범위는 대상이 쓰러져도 그 자리에 떨어진다.
					if (Hit.Anchor == Event.Target && Skill && Skill->kind() != portfolio::mmo::data::SKILL_KIND_AREA_DAMAGE)
					{
						Hit.bMissed |= MmoStrikes::Misses(Hit.At - Now, Event.Attacker == Hit.Caster);
					}
				}
			}
			if (AActor* Actor = FindActor(Event.Target))
			{
				const FMmoEntityVisual* Row = LookOf(Event.Target);
				const auto [Mesh, Placeholder] = ComponentsOf(*Actor);
				MmoCharacterLook::SetDead(*Mesh, *Placeholder, Row ? Row->Death.Get() : nullptr, bDead, false);
				if (AMmoEntityActor* Other = Cast<AMmoEntityActor>(Actor))
				{
					Other->SetPickable(!bDead);
					const auto Found = World.Entities().find(Event.Target);
					Other->Loom(!bDead && Found != World.Entities().end() && IsBoss(Found->second.Info, Session->Data()));
				}
				if (bDead)
				{
					const TPair<int32, int32> Fallen = CueKey(Event.Target);
					if (AMmoFxActor* Shape = Cues().Play(EMmoCue::Death, Fallen.Key, Fallen.Value, ChestOf(*Actor)))
					{
						Shape->Fit(FMath::Clamp(BodyHeight(Event.Target) / 180., .8, 1.5));
					}
				}
				else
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
	DrawFacingAndFlashes(Now, DeltaTime, Session->Data(), FindActor(World.SelfId()), Combat.Target());

	for (TPair<uint32, FMmoEntityView>& Pair : Views)
	{
		FMmoEntityView& View = Pair.Value;
		if (View.CastEnd.IsSet() && ServerTick >= View.CastEnd.GetValue())
		{
			StopAction(Pair.Key);
		}
		else if (const AActor* Actor = View.CastEnd.IsSet() && View.Work.IsSet() && Now >= View.NextWork ? FindActor(Pair.Key) : nullptr)
		{
			Cues().Play(EMmoCue::Work, 0, View.Work.GetValue(), View.WorkPoint, Actor->GetActorRotation());
			View.NextWork = Now + WorkSeconds;
		}
	}
	DrawCombat(World, Combat);
	DrawWarnings(Session->Bosses(), World, Session->Data(), ServerTick);
	DrawFadesAndShadows(World, *Session, DeltaTime, Now);
	DrawPets(World, Session->Data(), ServerTick, DeltaTime);
	// 펫까지 모은 뒤 한 번만 보낸다.
	if (IsValid(GroundContacts) && GroundContacts->IsRegistered())
	{
		GroundContacts->Flush();
	}
#if !UE_BUILD_SHIPPING
	PreviewEffects(World, Session->Data());
#endif
}

void UMmoEntitySubsystem::SpaceMonsters(const MmoWorld::FWorldState& World, const MmoData::FGameData& Data, uint32 Target, double Now)
{
	const AActor* Viewer = FindActor(World.SelfId());
	if (!Viewer)
	{
		return;
	}
	const FVector Focus = Viewer->GetActorLocation();
	using namespace MmoCrowdSpacing;
	TArray<FBody, TInlineAllocator<MaxBodies>> Near;
	for (TPair<uint32, FMmoEntityView>& Pair : Views)
	{
		FMmoEntityView& View = Pair.Value;
		View.CrowdGoal = FVector::ZeroVector;
		if (!View.Look || View.Look->Kind != UMmoEntityVisuals::MonsterKind() || !View.Actor || View.Actor->IsHidden() ||
			FVector::DistSquared2D(View.Actor->GetActorLocation(), Focus) > FMath::Square(Range + BroadArc))
		{
			continue;
		}
		const auto* Row = Data.Monster(View.Look->Key);
		const auto& Entity = World.Entities().at(Pair.Key);
		if (!Row || Row->kind() == portfolio::mmo::data::MONSTER_KIND_BOSS || Entity.Info.dead())
		{
			continue;
		}
		const auto Pose = World.DrawnPose(Entity, Now);
		const FVector Point = MmoCoordinates::ToWorld(Pose.X, Pose.Z);
		const double Distance = FVector::DistSquared2D(Point, Focus);
		if (Distance >= Range * Range)
		{
			continue;
		}
		const double Height = BodyHeight(Pair.Key);
		FBody Body{ Pair.Key, Point, View.CrowdShift, FMath::Clamp(35. + Height * .24, 49., 80.) };
		// 양팔을 벌린 트롤은 어깨와 팔꿈치가 일반 근접 몬스터보다 넓다. 보스는 위에서 제외한다.
		const USkeletalMesh* Mesh = View.Look->Mesh.Get();
		if (Height >= 230. && Mesh && Mesh->GetRefSkeleton().FindBoneIndex(TEXT("Clavicle_L")) != INDEX_NONE &&
			Mesh->GetRefSkeleton().FindBoneIndex(TEXT("Forearm_L")) != INDEX_NONE &&
			Mesh->GetRefSkeleton().FindBoneIndex(TEXT("Skull")) != INDEX_NONE)
		{
			Body.Arc = BroadArc;
			Body.Radius = FMath::Clamp(Mesh->GetImportedBounds().BoxExtent.X * View.Look->Scale * .9, Body.Radius, 100.);
		}
		// 전투 중인 짐승만 확인한다. 몸을 앞으로 뻗는 공격의 거리는 대기 자세의 앞쪽 경계에서 구한다.
		if (View.FaceTarget == World.SelfId())
		{
			View.HoldSpacingUntil = View.FaceUntil + .001 * Row->attack_interval_ms();
		}
		else if (View.FaceTarget)
		{
			View.HoldSpacingUntil = 0.;
		}
		if (Distance < FMath::Square(MaxReach) && (Pair.Key == Target || Now < View.HoldSpacingUntil))
		{
			if (Mesh && Mesh->GetRefSkeleton().FindBoneIndex(TEXT("FootHind_L")) != INDEX_NONE)
			{
				const auto Bounds = Mesh->GetImportedBounds();
				Body.Reach = AnimalSpacing((Bounds.Origin.Y + Bounds.BoxExtent.Y) * View.Look->Scale);
			}
		}
		if (Near.Num() < MaxBodies)
		{
			Near.Add(Body);
		}
		else
		{
			// 밀집 전투에서도 가장 가까운 16마리, 최대 120쌍만 비교한다.
			int32 Far = 0;
			for (int32 I = 1; I < Near.Num(); ++I)
			{
				if (FVector::DistSquared2D(Near[I].Point, Focus) > FVector::DistSquared2D(Near[Far].Point, Focus))
				{
					Far = I;
				}
			}
			if (Distance < FVector::DistSquared2D(Near[Far].Point, Focus))
			{
				Near[Far] = Body;
			}
		}
	}
	if (Near.Num() > 1 || (Near.Num() == 1 && Near[0].Reach > 0.))
	{
		const APlayerController* PC = GetWorld()->GetFirstPlayerController();
		const float Yaw = PC && PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraRotation().Yaw : 0.f;
		Separate(Near, Focus, FRotator(0., Yaw, 0.).Vector());
		for (const FBody& Body : Near)
		{
			Views.FindChecked(Body.Id).CrowdGoal = Body.Goal;
		}
	}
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

	AActor* SelfActor = FindActor(World.SelfId());
	const APlayerController* Controller = GetWorld()->GetFirstPlayerController();
	const bool bDepth = SelfActor && Controller && Controller->PlayerCameraManager;
	const FVector Eye = bDepth ? Controller->PlayerCameraManager->GetCameraLocation() : FVector::ZeroVector;
	bool bMayCover = false;
	TArray<FVector, TInlineAllocator<8>> NearbyBodies;
	if (Level.Shadows > 0 && SelfActor && (!IsValid(GroundContacts) || GroundContacts->GetOwner() != SelfActor))
	{
		GroundContacts = NewObject<UMmoGroundContacts>(SelfActor);
		GroundContacts->SetUp(Session.Data());
	}
	const bool bUseContacts = IsValid(GroundContacts) && GroundContacts->IsRegistered();
	if (bUseContacts)
	{
		GroundContacts->BeginFrame(DeltaTime, Level.Shadows > 0 && SelfActor != nullptr);
	}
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
			// 불러낸 소환수는 틈이 벌어질 때까지 감췄다가 그 빛 속에서 한 번에 드러낸다.
			const bool bVeiled = View.BornAt && Now < *View.BornAt + MmoCompanionPlacement::RevealSeconds;
			const float Goal = Drawing.Draws(World, Pair.Key) && !bVeiled ? 1.0f : 0.0f;
			if (Visible != Goal)
			{
				Visible = View.BornAt ? Goal : Goal > Visible ? FMath::Min(Goal, Visible + Step) : FMath::Max(Goal, Visible - Step);
				Actor->SetActorHiddenInGame(Visible <= 0.0f);
				SetFade(*Actor, Visible);
			}
		}

		if (bSelf)
		{
			CastChecked<AMmoCharacter>(Actor)->UpdateSideLight(Level.Shadows == 2, View.Weapon);
		}

		const auto [Mesh, Prop] = ComponentsOf(*Actor);
		const bool bMonster = View.Look && View.Look->Kind == UMmoEntityVisuals::MonsterKind();
		const double DistanceSquared = SelfActor ? FVector::DistSquared2D(Actor->GetActorLocation(), SelfActor->GetActorLocation()) : TNumericLimits<double>::Max();

		// 근접한 적은 선택 여부와 무관하게 가지 사이로 드러낸다. 죽었거나 그리기 예산에서 빠진 적은 제외한다.
		if (bMonster && DistanceSquared <= 320. * 320. && !Actor->IsHidden() && Mesh->IsVisible() && Drawing.Draws(World, Pair.Key))
		{
			const auto Found = World.Entities().find(Pair.Key);
			if (Found != World.Entities().end() && !Found->second.Info.dead())
			{
				NearbyBodies.Add(Actor->GetActorLocation() + FVector(0., 0., BodyHeight(Pair.Key) * .55));
			}
		}

		// 고르지 않은 적도 카메라 앞을 가로지른다. 이미 순회 중인 개체의 범위만 쓴다.
		if (bDepth && !bMayCover && !Actor->IsHidden() && bMonster)
		{
			bMayCover = Mesh->IsVisible() && MmoPlayerCover::MayCover(SelfActor->GetActorLocation(), Eye, Mesh->Bounds.GetBox());
		}

		if (bSelf)
		{
			MmoCharacterLook::SetTextureScale(*Mesh, View.Weapon, Level.PlayerTextureScale);
		}
		// 가까운 몬스터와 NPC는 한 단계 일찍 요청한다. 떠날 때의 경계를 넓혀 해상도가 번갈아 바뀌지 않게 한다.
		else if (bMonster || (View.Look && View.Look->Kind == UMmoEntityVisuals::NpcKind()))
		{
			const double Radius = Mesh->StreamingDistanceMultiplier > 1.f ? 540. : 400.;
			const bool bNear = Level.Shadows == 2 && !Actor->IsHidden() && Mesh->IsVisible() && DistanceSquared <= Radius * Radius;
			MmoCharacterLook::SetTextureScale(*Mesh, nullptr, bNear ? 2.f : 1.f);
		}

		// 그림자는 낮음에서 끄고, 중간에서 내 캐릭터만, 높음에서 주변 개체까지 그린다.
		const bool bCast = Level.Shadows == 1 ? bSelf
			: Level.Shadows == 2 && (bSelf || DistanceSquared <= ShadowDistance * ShadowDistance);
		if (!View.bCastsShadow.IsSet() || View.bCastsShadow.GetValue() != bCast)
		{
			SetShadow(*Mesh, *Prop, bCast);
			View.bCastsShadow = bCast;
		}
		if (bUseContacts && bCast && SelfActor && !Actor->IsHidden())
		{
			const double Distance = FMath::Sqrt(DistanceSquared);
			const float Strength = View.Shown.Get(1.f) * (1.f - FMath::SmoothStep(1150., ShadowDistance, Distance));
			if (Mesh->IsVisible() && Mesh->GetSkeletalMeshAsset())
			{
				const bool bFloating = View.Look && View.Look->Kind == UMmoEntityVisuals::SummonKind();
				GroundContacts->Collect(*Mesh, bFloating ? Strength * .48f : Strength,
					bFloating ? 0.f : 1. - FMath::SmoothStep(740., 940., Distance));
			}
			else if (View.Look && View.Look->Kind == UMmoEntityVisuals::GroundItemKind() &&
				Prop->IsVisible() && Prop->GetStaticMesh() == View.Look->Prop.Get())
			{
				GroundContacts->CollectLoot(*Prop, Strength);
			}
		}
	}
	if (auto* Viewer = Cast<AMmoCharacter>(SelfActor))
	{
		Viewer->SetNearbyBodies(NearbyBodies);
	}
	// 오버레이 슬롯이 하나이므로 겹칠 때만 내 깊이를 그리고 윤곽과 피격 섬광을 합성한다.
	if (const auto* View = Views.Find(World.SelfId()); View && View->Actor)
	{
		USkeletalMeshComponent* Body = ComponentsOf(*View->Actor).Key;
		if (bMayCover && !OccludedPlayer)
		{
			if (auto* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Effects/M_OccludedPlayer.M_OccludedPlayer")))
			{
				OccludedPlayer = UMaterialInstanceDynamic::Create(Base, this);
			}
		}
		const bool bCombined = bMayCover && OccludedPlayer && Body->IsVisible();
		// 휴대폰 렌더러의 재질은 이 깊이를 쓰지 않는다.
		Body->SetRenderCustomDepth(bCombined && GetWorld()->GetFeatureLevel() >= ERHIFeatureLevel::SM5);
		UMaterialInstanceDynamic* Overlay = nullptr;
		if (bCombined)
		{
			Overlay = OccludedPlayer;
			Overlay->SetScalarParameterValue(TEXT("Flash"), View->FlashUntil.IsSet() ? FlashOpacity(View->FlashUntil.GetValue() - View->GlowSeconds - Now, View->FlashPeak) : 0.f);
			Overlay->SetVectorParameterValue(TEXT("Glow"), View->FlashUntil.IsSet() ? GlowAt(*View, View->FlashUntil.GetValue() - Now) : FLinearColor::Transparent);
		}
		else if ((View->FlashUntil.IsSet() || View->Frost > 0.f || View->Mire > 0.f) && Body->IsVisible())
		{
			// 피격이 끝나기 전에 가림에서 벗어나면 남은 시간만 일반 섬광으로 그린다. 서리와 늪물도 이 재질에 있다.
			Overlay = View->FlashMaterial;
		}
		if (Body->GetOverlayMaterial() != Overlay)
		{
			Body->SetOverlayMaterial(Overlay);
		}
		// 가려졌을 때는 무기도 실루엣에 넣는다.
		ShineWeapon(*Body, bCombined ? nullptr : AuraOf(Session.Inventory()));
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
	const int32 Quality = UMmoGameUserSettings::Get().QualityLevel();
	const bool bOthers = Quality > 0;
	const AActor* Viewer = FindActor(World.SelfId());
	const bool bShadows = UMmoGameUserSettings::Levels[Quality].Shadows == 2 && Viewer;
	const bool bContacts = bShadows && IsValid(GroundContacts) && GroundContacts->IsRegistered();
	TArray<FVector, TInlineAllocator<12>> People;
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

		// 보이는 펫이 있을 때만 한 번 수집한다. 펫마다 전체 개체를 순회하지 않는다.
		if (Seen.IsEmpty())
		{
			for (const TPair<uint32, FMmoEntityView>& Pair : Views)
			{
				const FMmoEntityView& View = Pair.Value;
				if (View.Look && View.Look->Kind == UMmoEntityVisuals::NpcKind() && View.Actor && !View.Actor->IsHidden())
				{
					People.Add(View.Actor->GetActorLocation());
				}
			}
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
		FVector Location = MmoCoordinates::ToWorld(Next.X, Next.Z);
		FMmoPetView& PetView = Pets.FindOrAdd(Id);
		PetView.Point = Next;
		if (!People.IsEmpty() || !PetView.Detour.IsZero())
		{
			const FVector Start = PetView.Actor ? PetView.Actor->GetActorLocation() : Location;
			const bool bReset = FVector::DistSquared2D(Start, Location) > FMath::Square(300.);
			const auto Clear = [&](const FVector& Offset)
			{
				const FVector End = Location + Offset;
				const int32 X = MmoCoordinates::ToX(End);
				const int32 Z = MmoCoordinates::ToZ(End);
				return Field->CanWalkLine(Next.X, Next.Z, X, Z) &&
					(bReset || Field->CanWalkLine(MmoCoordinates::ToX(Start), MmoCoordinates::ToZ(Start), X, Z));
			};
			const TConstArrayView<FVector> Obstacles = Step.Lure ? TConstArrayView<FVector>() : TConstArrayView<FVector>(People);
			PetView.Detour = MmoCompanionPlacement::Detour(Location, Owner->GetActorRightVector(), Obstacles,
				PetId == 2 ? 122.f : 97.f, bReset ? FVector::ZeroVector : PetView.Detour, DeltaTime, Clear);
			Location += PetView.Detour;
			Location.Z = AMmoTerrain::GroundZ(Location.X, Location.Y);
		}
		// 주인이 새 펫을 얻으면 중간에 숨김 상태를 거치지 않는다. 위치와 방향을 이어받되 예전 골격은 남기지 않는다.
		if (!PetView.Actor || PetView.PetId != PetId)
		{
			AActor* Replacement = SpawnPet(PetId, Location);
			if (!Replacement)
			{
				continue;
			}
			Replacement->SetActorRotation(PetView.Actor ? PetView.Actor->GetActorRotation() : Owner->GetActorRotation());
			if (PetView.Actor)
			{
				PetView.Actor->Destroy();
			}
			PetView.Actor = Replacement;
			PetView.PetId = PetId;
			PetView.Flight = 0.f;
			PetView.bCastsShadow = false;
		}
		AActor* Actor = PetView.Actor;
		// 움직인 만큼 걷기와 대기를 섞고 가는 쪽을 본다(펫의 걸음은 주인을 따르는 클라이언트의 계산이라 서버의 속도가 없다).
		const FVector Moved = Location - Actor->GetActorLocation();
		const double Speed = DeltaTime > 0.0f ? Moved.Size2D() / DeltaTime : 0.0;
		Actor->SetActorHiddenInGame(false);
		Actor->SetActorLocation(Location);
		// 주인의 뒤에 도착한 뒤에도 돌아보던 각도에서 멈추지 않고 같은 방향을 향한다.
		if (Speed > 1.0 || !Step.Lure.has_value())
		{
			const float Facing = Speed > 1.0 ? Moved.Rotation().Yaw : Owner->GetActorRotation().Yaw;
			const float Current = Actor->GetActorRotation().Yaw;
			const float Yaw = MmoCombatFacing::Turn(Current, Facing, DeltaTime, false);
			if (!FMath::IsNearlyEqual(Current, Yaw, .01f))
			{
				Actor->SetActorRotation(FRotator(0.0, Yaw, 0.0));
			}
		}
		USkeletalMeshComponent* Body = ComponentsOf(*Actor).Key;
		// 부엉이는 이동을 멈춰도 날개부터 접고 내려앉는다. 공중에서는 발밑의 짙은 접지 그림자를 줄인다.
		float Lift = 0.f;
		if (PetId == 2)
		{
			const bool bFollow = Speed > 18.;
			PetView.Flight = FMath::FInterpConstantTo(PetView.Flight, bFollow ? 1.f : 0.f, DeltaTime, bFollow ? 5.f : 4.f);
			Lift = FMath::SmoothStep(0.f, 1.f, PetView.Flight);
		}
		MmoCharacterLook::SetSpeed(*Body, PetId == 2 ? Lift * 600.f : Speed);
		// 작은 펫은 가까울 때만 그림자를 드리우고 큰 짐승의 발자국은 남기지 않는다.
		const double Distance = bShadows ? FVector::Dist2D(Location, Viewer->GetActorLocation()) : 0.;
		const bool bCast = bShadows && Body->IsVisible() && Distance <= 940.;
		if (PetView.bCastsShadow != bCast)
		{
			Body->SetCastShadow(bCast);
			PetView.bCastsShadow = bCast;
		}
		if (bCast && bContacts)
		{
			GroundContacts->Collect(*Body, OwnerShown * (1. - FMath::SmoothStep(740., 940., Distance)) * (1.f - .82f * Lift), 0.f);
		}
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
	// 피해를 받은 개체의 수와 관계없이 예고한 위치에서 한 번만 터진다. 피하면 빈 땅에 떨어진다.
	for (const MmoWorld::FAreaWarning& Impact : Watch.Expire(ServerTick, World))
	{
		const FVector Center = MmoCoordinates::ToWorld(Impact.X, Impact.Z);
		Cues().Play(EMmoCue::SkillHit, 0, static_cast<int32>(Impact.SkillId), Center + Chest);
	}
	int32 Used = 0;
	for (const MmoWorld::FAreaWarning& Area : Watch.Warnings())
	{
		const portfolio::mmo::data::SkillsRow* Skill = Data.Skill(Area.SkillId);
		if (!Skill)
		{
			continue;
		}
		// 평타가 없는 주기에도 예고된 시각에 맞춰 내려찍는다. 범위 표시는 메시 로드와 독립적이다.
		const FMmoEntityVisual* Look = LookOf(Area.CasterId);
		UAnimSequence* Motion = Look ? Look->SkillMotions.FindRef(Area.SkillId).Get() : nullptr;
		AActor* Caster = FindActor(Area.CasterId);
		if (Caster && Motion)
		{
			USkeletalMeshComponent* Body = ComponentsOf(*Caster).Key;
			if (auto* Anim = Body ? Cast<UMmoAnimInstance>(Body->GetAnimInstance()) : nullptr)
			{
				Anim->PrepareAreaStrike(Motion, (Area.HitTick - ServerTick) / MmoWorld::Units::TicksPerSecond);
			}
		}
		if (Used == WarningRings.Num())
		{
			WarningRings.Add(SpawnMarker(TEXT("/Game/Effects/M_WarningBoundary.M_WarningBoundary"), 0));
			WarningFills.Add(SpawnMarker(TEXT("/Game/Effects/M_WarningProgress.M_WarningProgress"), 1));
		}
		// 기본 평면 한 변이 1 m라 지름(m)을 그대로 배율로 쓴다. 갈라진 금은 받은 때부터 피해를 주는 틱까지 가운데에서 경계로 번진다.
		const double Diameter = Skill->radius() * 2.0;
		const double Span = FMath::Max(1.0, Area.HitTick - Area.ShownTick);
		const double Ratio = FMath::Clamp((ServerTick - Area.ShownTick) / Span, 0.0, 1.0);
		const FVector Center = MmoCoordinates::ToWorld(Area.X, Area.Z);
		double Lift = 0.0;
		const FQuat Tilt = AMmoTerrain::GroundTilt(Center.X, Center.Y, Diameter * 50.0, Lift);
		WarningRings[Used]->SetActorLocationAndRotation(Center + FVector(0.0, 0.0, Lift + 2.5), Tilt);
		WarningRings[Used]->SetActorScale3D(FVector(Diameter, Diameter, 0.02));
		WarningRings[Used]->GetStaticMeshComponent()->SetCustomPrimitiveDataFloat(0, static_cast<float>(Ratio));
		WarningRings[Used]->SetActorHiddenInGame(false);
		WarningFills[Used]->SetActorLocationAndRotation(Center + FVector(0.0, 0.0, Lift + 3.5), Tilt);
		WarningFills[Used]->SetActorScale3D(FVector(Diameter, Diameter, 0.02));
		WarningFills[Used]->GetStaticMeshComponent()->SetCustomPrimitiveDataFloat(0, static_cast<float>(Ratio));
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
		PlayAction(Id, &FMmoEntityVisual::Skill, SkillId);
		UE_LOG(LogTemp, Verbose, TEXT("Skill motion %d %s %.3fs"), SkillId, *Motion->GetName(), Motion->GetPlayLength());
	}
	return true;
}

void UMmoEntitySubsystem::ChargeSpell(uint32 Id, const AActor& Actor, int32 Spell, float Seconds)
{
	EndCharge(Id);
	AMmoFxActor* Seal = Cues().Play(EMmoCue::SkillCharge, 0, Spell, ChestOf(Actor), Actor.GetActorRotation(), Seconds);
	if (FMmoEntityView* View = Views.Find(Id); View && Seal)
	{
		View->ChargeSeal = Seal;
	}
	GatherLight(Id, Seconds, Spell);
}

void UMmoEntitySubsystem::GatherLight(uint32 Id, float DelaySeconds, int32 Spell, int32 Shot)
{
	AActor* Actor = FindActor(Id);
	if (!Actor || DelaySeconds <= 0.f)
	{
		return;
	}
	USkeletalMeshComponent* Body = ComponentsOf(*Actor).Key;
	const FName Focus = Spell ? UMmoEntityVisuals::FocusSocket : AttackFocus(LookOf(Id), Body);
	if (!Body || !Body->IsVisible() || !Body->DoesSocketExist(Focus))
	{
		return;
	}
	if (!Spell)
	{
		EndCharge(Id);
	}
	// 발사체는 발사시각까지, 시전은 주문 완료까지 빛을 모은다. 진행률 78%에 가장 밝다.
	const auto Shine = [&](const TPair<int32, int32>& Key)
	{
		return Cues().Play(EMmoCue::SpellFocus, Key.Key, Key.Value, Body->GetSocketLocation(Focus), FRotator::ZeroRotator, DelaySeconds * (Spell ? 1.28f : 1.34f));
	};
	AMmoFxActor* Light = Spell || Shot ? Shine({ 0, Spell ? Spell : Shot }) : nullptr;
	if (!Light && !Spell)
	{
		Light = Shine(CueKey(Id));
	}
	if (Light)
	{
		// 무기 본의 배율이 캐릭터마다 다르므로 위치만 따른다.
		Light->GetRootComponent()->SetAbsolute(false, true, true);
		if (Light->AttachToComponent(Body, FAttachmentTransformRules::SnapToTargetNotIncludingScale, Focus))
		{
			if (FMmoEntityView* View = Views.Find(Id))
			{
				View->ChargeFocus = Light;
			}
			UE_LOG(LogTemp, Verbose, TEXT("Gathered focus for %u spell %d lasting %.3fs at %s"), Id, Spell, DelaySeconds, *Focus.ToString());
		}
		else
		{
			Light->Destroy();
		}
	}
}

void UMmoEntitySubsystem::DrawConditions(uint32 Id, FMmoEntityView& View, const portfolio::mmo::EntityEnter& Info,
	const MmoData::FGameData& Data, double ServerTick)
{
	uint32 Slow = 0, Root = 0, Stun = 0, Might = 0, Guard = 0;
	uint32 SlowEffect = 0;
	if (!Info.dead() && !View.Actor->IsHidden())
	{
		for (const portfolio::mmo::EffectState& Effect : Info.effects())
		{
			const auto* Row = Data.Effect(Effect.effect_id());
			if (Row && Effect.end_tick() > ServerTick)
			{
				if (Row->kind() == portfolio::mmo::data::EFFECT_KIND_SLOW && Row->value() >= 100)
				{
					Root = FMath::Max(Root, Effect.end_tick());
				}
				else if (Row->kind() == portfolio::mmo::data::EFFECT_KIND_SLOW)
				{
					// 감속이 겹치면 번호가 큰 것만 보인다: 냉기의 서리가 다른 감속(2)의 표시를 이긴다.
					if (Effect.effect_id() > SlowEffect)
					{
						Slow = Effect.end_tick();
						SlowEffect = Effect.effect_id();
					}
				}
				else if (Row->kind() == portfolio::mmo::data::EFFECT_KIND_STUN)
				{
					Stun = FMath::Max(Stun, Effect.end_tick());
				}
				else if (Id == GetWorld()->GetGameInstance()->GetSubsystem<UMmoSession>()->World().SelfId())
				{
					// 남의 강화까지 그리면 사냥터에서 연출의 자리(MaxActiveEffects)를 다 쓴다.
					uint32& End = Row->kind() == portfolio::mmo::data::EFFECT_KIND_ATTACK_UP ? Might : Guard;
					End = FMath::Max(End, Effect.end_tick());
				}
			}
		}
	}
	const auto Mark = [&](FMmoConditionMark& State, uint32 End, EMmoCue Cue, int32 Key = 0)
	{
		if (End == State.EndTick)
		{
			return;
		}
		if (End && Cue == EMmoCue::Snared && State.Effect.IsValid())
		{
			// 느려진 채 다시 맞으면 늪을 새로 그리지 않고 잇는다. 새로 그리면 한순간 비었다가 다시 나타난다.
			State.Effect->Extend((End - ServerTick) / MmoWorld::Units::TicksPerSecond);
			State.EndTick = End;
			return;
		}
		if (!End && Cue == EMmoCue::Rooted && State.Effect.IsValid())
		{
			// 묶인 채 죽으면 덩굴이 뚝 끊기지 않고 풀린다.
			State.Effect->Finish();
			State.Effect.Reset();
		}
		State.Clear();
		if (!End)
		{
			return;
		}
		const bool bRoot = Cue == EMmoCue::Rooted;
		const bool bHead = Cue == EMmoCue::Dazed;
		const double Height = BodyHeight(Id);
		FVector Point = ChestOf(*View.Actor) + FVector(0., 0., bHead ? Height - 79. : bRoot || Cue == EMmoCue::Buffed ? 0. : -96.);
		USceneComponent* Holder = View.Actor->GetRootComponent();
		FName Bone;
		if (bHead)
		{
			// 트롤처럼 몸을 숙인 몬스터는 머리가 등보다 앞에 있다. 몸 가운데 위에 두면 별이 등에 꽂힌다.
			USkeletalMeshComponent* Body = ComponentsOf(*View.Actor).Key;
			for (const TCHAR* Name : { TEXT("Head_end"), TEXT("Head3_end"), TEXT("Head") })
			{
				if (Body && Body->GetBoneIndex(Name) != INDEX_NONE)
				{
					Holder = Body;
					Bone = Name;
					Point = Body->GetSocketLocation(Bone) + FVector(0., 0., Height * (Bone == TEXT("Head") ? .20 : .07));
					break;
				}
			}
		}
		const float Remaining = (End - ServerTick) / MmoWorld::Units::TicksPerSecond;
		if (AMmoFxActor* Shape = Cues().Play(Cue, 0, Key, Point, FRotator::ZeroRotator, Remaining))
		{
			// 수직 위치와 크기는 개체를 기준으로 한 번만 정하고, 이동할 때는 위치만 따라간다.
			Shape->GetRootComponent()->SetAbsolute(false, true, true);
			if (Shape->AttachToComponent(Holder, FAttachmentTransformRules::KeepWorldTransform, Bone))
			{
				if (bRoot)
				{
					// 덩굴은 함께 터지는 타격(PlaySkillHit)과 같은 크기로 감는다.
					Shape->Fit(HitSize(Height));
				}
				else
				{
					const double Size = FMath::Clamp(Height / 168., .71, bHead ? 1.5 : 2.15);
					if (Cue == EMmoCue::Snared)
					{
						// 큰 몸에서는 넓게 벌어질 뿐 가닥이 굵어지지 않는다.
						Shape->Grow(Size);
					}
					Shape->SetActorScale3D(FVector(Size, Size, FMath::Sqrt(Size)));
				}
				State.Effect = Shape;
				State.EndTick = End;
				UE_LOG(LogTemp, Verbose, TEXT("Condition mark %s on %u for %.3fs"), bHead ? TEXT("Stun") : bRoot ? TEXT("Root") : TEXT("Slow"), Id, Remaining);
			}
			else
			{
				Shape->Destroy();
			}
		}
	};
	const bool bFrost = SlowEffect == FrostSlow;
	Mark(View.Vines, Root, EMmoCue::Rooted);
	const uint32 Mired = bFrost || Root ? 0 : Slow;
	Mark(View.Snare, Mired, EMmoCue::Snared);
	Mark(View.Stars, Stun, EMmoCue::Dazed);
	Mark(View.Might, Might, EMmoCue::Buffed, portfolio::mmo::data::EFFECT_KIND_ATTACK_UP);
	Mark(View.Guard, Guard, EMmoCue::Buffed, portfolio::mmo::data::EFFECT_KIND_DEFENSE_UP);
	DrawCoat(View, View.Frost, TEXT("Frost"), bFrost ? (Slow - ServerTick) / MmoWorld::Units::TicksPerSecond : 0.);
	DrawCoat(View, View.Mire, TEXT("Mire"), Mired ? (Mired - ServerTick) / MmoWorld::Units::TicksPerSecond : 0.);
}

void UMmoEntitySubsystem::DrawCoat(FMmoEntityView& View, float& Level, const TCHAR* Name, double SecondsLeft)
{
	const float Before = Level, Step = GetWorld()->GetDeltaSeconds();
	Level = SecondsLeft > CoatMeltSeconds ? FMath::Min(Before + Step / CoatRiseSeconds, 1.f) : FMath::Max(Before - Step / CoatMeltSeconds, 0.f);
	if (Level == Before || !BodyOverlay(View))
	{
		return;
	}
	View.FlashMaterial->SetScalarParameterValue(Name, Level);
	// 오버레이 슬롯이 하나라 피격 섬광과 같은 재질에 싣는다. 내 캐릭터의 슬롯은 이 뒤에 Tick이 가림 윤곽과 함께 정한다.
	if (!View.FlashUntil.IsSet())
	{
		ComponentsOf(*View.Actor).Key->SetOverlayMaterial(View.Frost > 0.f || View.Mire > 0.f ? View.FlashMaterial : nullptr);
	}
}

UMaterialInstanceDynamic* UMmoEntitySubsystem::BodyOverlay(FMmoEntityView& View)
{
	if (UMaterialInterface* Base = View.FlashMaterial ? nullptr : Cues().HitFlashMaterial())
	{
		View.FlashMaterial = UMaterialInstanceDynamic::Create(Base, this);
	}
	return View.FlashMaterial;
}

UMaterialInterface* UMmoEntitySubsystem::AuraOf(const MmoWorld::FInventory& Inventory)
{
	const auto Worn = Inventory.Worn().find(portfolio::mmo::data::EQUIP_SLOT_WEAPON - 1);
	const uint32 Enchant = Worn != Inventory.Worn().end() ? Worn->second.enchant() : 0;
	if (Enchant < 4)
	{
		return nullptr;
	}
	if (!WeaponAura)
	{
		if (auto* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Effects/M_WeaponAura.M_WeaponAura")))
		{
			WeaponAura = UMaterialInstanceDynamic::Create(Base, this);
		}
	}
	if (WeaponAura && AuraEnchant != Enchant)
	{
		// 두 단계마다 파랑, 보라, 금빛이고 단계마다 더 밝다.
		const FLinearColor Lights[] = { FLinearColor(.10f, .38f, 1.f), FLinearColor(.44f, .12f, 1.f), FLinearColor(1.f, .36f, .05f) };
		const int32 Step = FMath::Min<int32>(Enchant, 9) - 4;
		WeaponAura->SetVectorParameterValue(TEXT("Light"), Lights[Step / 2]);
		WeaponAura->SetScalarParameterValue(TEXT("Power"), .35f + .13f * Step);
		AuraEnchant = Enchant;
	}
	return WeaponAura;
}

void FMmoConditionMark::Clear()
{
	if (Effect.IsValid())
	{
		Effect->Destroy();
		Effect.Reset();
	}
	EndTick = 0;
}

void UMmoEntitySubsystem::PlayCast(uint32 Id, int32 Skill, const FRotator& Direction)
{
	AActor* Actor = FindActor(Id);
	if (!Actor)
	{
		return;
	}
	AMmoFxActor* Shape = Cues().Play(EMmoCue::SkillCast, 0, Skill, ChestOf(*Actor), Direction);
	if (Shape && Skill != 306)
	{
		Shape->Follow(SwordOf(Id), false);
		// 달리며 써도 몸을 따라간다. 방향은 쓴 순간의 것을 지킨다.
		Shape->GetRootComponent()->SetAbsolute(false, true, true);
		Shape->AttachToActor(Actor, FAttachmentTransformRules::KeepWorldTransform);
	}
	if (Skill == 306 && Shape)
	{
		if (FMmoEntityView* View = Views.Find(Id))
		{
			View->StarLens = Shape;
		}
	}
}

void UMmoEntitySubsystem::ShowSkill(const MmoWorld::FCombatEvent& Event, const MmoData::FGameData& Data)
{
	if (FMmoEntityView* View = Views.Find(Event.Attacker))
	{
		View->CastEnd.Reset();
	}
	FaceTarget(Event.Attacker, Event.Target, FPlatformTime::Seconds());
	const portfolio::mmo::data::SkillsRow* Skill = Data.Skill(Event.Skill);
	if (Skill && (Skill->kind() == portfolio::mmo::data::SKILL_KIND_BUFF || Skill->kind() == portfolio::mmo::data::SKILL_KIND_HEAL))
	{
		// 강화와 회복의 빛이 터지는 때에 받는 몸도 그 색으로 달아올랐다가 식는다. 몬스터를 고른 채 쓰면 대상이 그 몬스터로 오므로 시전자를 비춘다.
		FlashHit(CueKey(Event.Target).Key == portfolio::mmo::ENTITY_KIND_PLAYER ? Event.Target : Event.Attacker, Event.Skill, FPlatformTime::Seconds() + BuffGlowDelay, 0.f);
	}
	if (Skill && Skill->cast_ms() == 0)
	{
		PlayStrike(Event.Attacker, Event.Skill, Skill->hit_delay_ms() > 0 ? Skill->hit_delay_ms() / 1000. - MmoStrikes::Flight(Event.Skill) + MmoStrikes::Throw(Event.Skill) : MmoStrikes::Gesture);
	}
	else if (!TrySkillMotion(Event.Attacker, Event.Skill, Skill != nullptr))
	{
		PlayBlow(Event.Attacker, Event.Skill, 0.f);
	}

	FMmoEntityView* Thrower = MmoStrikes::Throw(Event.Skill) > 0.f ? Views.Find(Event.Attacker) : nullptr;
	if (AMmoFxActor* Light = Thrower ? Thrower->ChargeFocus.Get() : nullptr)
	{
		// 손에 모은 불이 그대로 던져진다. 식는 불이 지팡이를 따라 땅으로 내려가지 않게 바로 거둔다.
		Thrower->ThrownFrom = Light->GetActorLocation();
		Light->Destroy();
	}
	EndCharge(Event.Attacker);
	PlayCast(Event.Attacker, static_cast<int32>(Event.Skill), FacingOf(Event.Attacker, Event.Target));

	if (!Skill)
	{
		return;
	}
	if (MmoWorld::FCombatState::Launches(*Skill))
	{
		// 직선 스킬은 빗나갈 수 있어 맞는 연출을 미리 두지 않는다. 맞으면 피해 사건이 스킬 번호를 싣고 온다.
		GatherLight(Event.Attacker, Skill->hit_delay_ms() * .001f, 0, static_cast<int32>(Event.Skill));
		// 화살은 시위를 떠나는 제 규칙이 있어 두고, 지팡이의 탄만 먼저 띄운다.
		const FMmoEntityVisual* Look = LookOf(Event.Attacker);
		if (FMmoEntityView* View = Look && !Look->Arrow ? Views.Find(Event.Attacker) : nullptr)
		{
			View->EarlyShot = FMmoEarlyShot{ FPlatformTime::Seconds() + Skill->hit_delay_ms() * .001, Event.Skill, Event.Target, Skill->projectile_speed() * 100. };
		}
		return;
	}
	// 자기 중심의 범위와 그 자리에서 쓰는 스킬은 시전자에, 파티원에게 쓴 회복과 강화, 나머지는 대상에 둔다. 시전자를 받지 않았으면(0) 대상 쪽만.
	const UMmoSession& Session = *GetWorld()->GetGameInstance()->GetSubsystem<UMmoSession>();
	const uint32 Anchor = MmoWorld::FCombatState::EffectAnchor(*Skill, Event.Attacker, Event.Target, Session.World(), Session.Party());
	const double At = FPlatformTime::Seconds() + Skill->hit_delay_ms() / 1000.0;
	// 소환의 이펙트는 소환수가 들어올 때 그 자리에서 튼다(ArriveSummon).
	if (Skill->kind() != portfolio::mmo::data::SKILL_KIND_SUMMON)
	{
		PendingHits.Add({ At, Event.Skill, Anchor, Event.Attacker });
	}
	if (FMmoEntityView* View = Views.Find(Event.Attacker))
	{
		View->StrikingSkill = Event.Skill;
		View->StrikingUntil = At + StrikingSlack;
	}
}

void UMmoEntitySubsystem::ArriveSummon(FMmoEntityView& View, uint32 Owner, const FVector& Location, double Now, const MmoData::FGameData& Data)
{
	const FMmoEntityView* Caller = Views.Find(Owner);
	// 주인이 방금 소환을 썼고 아직 다 보이지 않은 소환수가 새로 불러낸 것이다. 주인을 따라 시야에 들어온 것은 그냥 나타난다.
	if (!View.BornAt && View.Shown.Get(0.f) < 1.f && Caller && Caller->Actor && Now < Caller->StrikingUntil)
	{
		const portfolio::mmo::data::SkillsRow* Skill = Data.Skill(Caller->StrikingSkill);
		if (Skill && Skill->kind() == portfolio::mmo::data::SKILL_KIND_SUMMON)
		{
			View.BornAt = Now;
			const FVector Away = Location - Caller->Actor->GetActorLocation();
			// +X가 주인에게서 소환수 쪽이다. 지팡이의 빛이 그쪽으로 건너온다. 나온 소환수가 걸어가도 틈은 그 자리에 남는다.
			Cues().Play(EMmoCue::SkillHit, 0, static_cast<int32>(Skill->id()), Location + Chest, FRotator(0., Away.Rotation().Yaw, 0.));
		}
	}
	if (View.BornAt)
	{
		const double Age = Now - *View.BornAt;
		View.Actor->SetActorScale3D(FVector(MmoCompanionPlacement::Swell(Age)));
		if (Age > MmoCompanionPlacement::RevealSeconds + MmoCompanionPlacement::CoolSeconds)
		{
			View.BornAt.Reset();
		}
	}
}

const UMmoSwordWake* UMmoEntitySubsystem::SwordOf(uint32 Id) const
{
	const FMmoEntityView* View = Views.Find(Id);
	return View ? View->SwordWake.Get() : nullptr;
}

FVector UMmoEntitySubsystem::ImpactOf(uint32 Attacker, uint32 Target, AActor& Actor) const
{
	// 큰 몸의 중심에 파묻히지 않도록 공격자가 있는 쪽 표면으로 타격점을 당긴다. 네발짐승은 키보다 몸이 길어 머리까지 나온다.
	// 한가운데보다 25 cm 위에 둔다. 내려다보는 화면이라 낮은 몸은 한가운데가 발밑처럼 보인다. 큰 몸은 검과 화살(땅에서 1 m)이 닿는 높이를, 낮은 공격자는 제 키를 넘지 않는다.
	const double Height = BodyHeight(Target);
	const FVector Facing = FacingOf(Attacker, Target).Vector();
	double Reach = Height * .22;
	const FMmoEntityVisual* Row = LookOf(Target);
	if (const USkeletalMesh* Mesh = Row ? Row->Mesh.Get() : nullptr)
	{
		// 메시는 +Y가 얼굴이다. 앞으로 든 무기까지 상자에 들어 있어 앞뒤 가운데 짧은 쪽을 몸의 길이로 본다. 앞만 보면 기사의 타격점이 칼끝으로 밀려나 허공에서 터진다.
		const FBoxSphereBounds Bounds = Mesh->GetImportedBounds();
		const FVector Side = -ComponentsOf(Actor).Key->GetComponentQuat().UnrotateVector(Facing);
		if (Side.Y > .5)
		{
			Reach = FMath::Max(Reach, (Bounds.BoxExtent.Y - FMath::Abs(Bounds.Origin.Y)) * Row->Scale * .8 * Side.Y);
		}
	}
	const double Top = FMath::Min(Height * .53 + 25., FMath::Min(150., BodyHeight(Attacker) * .85));
	return ChestOf(Actor) + FVector(0., 0., Top - Chest.Z) - Facing * FMath::Min(Reach, 110.);
}

void UMmoEntitySubsystem::PlaySkillHit(uint32 Skill, uint32 Caster, uint32 Anchor, EMmoCue Cue)
{
	AActor* At = FindActor(Anchor);
	if (!At)
	{
		return;
	}
	AMmoFxActor* Shape = Cues().Play(Cue, 0, static_cast<int32>(Skill), ChestOf(*At), FacingOf(Caster, Anchor));
	if (Shape)
	{
		Shape->Follow(SwordOf(Caster));
	}
	const portfolio::mmo::data::SkillsRow* Row = GetWorld()->GetGameInstance()->GetSubsystem<UMmoSession>()->Data().Skill(Skill);
	if (Shape && Row && MmoWorld::FCombatState::TargetsOther(*Row) && Row->kind() != portfolio::mmo::data::SKILL_KIND_AREA_DAMAGE)
	{
		Shape->Fit(HitSize(BodyHeight(Anchor)));
		Shape->MoveImpact(ImpactOf(Caster, Anchor, *At));
	}
}

void UMmoEntitySubsystem::FaceTarget(uint32 Attacker, uint32 Target, double Now)
{
	// 받지 않은 행위자(번호 0)나 대상(직선 발사체의 SkillUsed가 받지 않은 대상을 실을 수 있음), 자기에게 쓴 스킬은 돌리지 않는다.
	FMmoEntityView* View = Attacker ? Views.Find(Attacker) : nullptr;
	if (!View)
	{
		return;
	}
	View->AttackOrigin.Reset();
	if (Target && Target != Attacker && Views.Contains(Target))
	{
		View->FaceTarget = Target;
		View->FaceUntil = Now + FaceSeconds;
		if (View->Actor && View->Actor->IsA<AMmoCharacter>())
		{
			View->AttackOrigin = FVector2D(View->Actor->GetActorLocation());
		}
	}
}

void UMmoEntitySubsystem::DrawFacingAndFlashes(double Now, float DeltaTime, const MmoData::FGameData& Data, const AActor* Viewer, uint32 Selected)
{
	for (TPair<uint32, FMmoEntityView>& Pair : Views)
	{
		FMmoEntityView& View = Pair.Value;
		AActor* Actor = View.Actor;
		if (!Actor)
		{
			continue;
		}
		// 조준 시간이 끝나도 제자리에 서 있으면 발을 고정한다. 이미 쏜 화살을 따라 몸을 돌리지는 않는다.
		const AActor* Aim = View.FaceTarget ? FindActor(View.FaceTarget) : nullptr;
		const bool bPlanted = Actor == Viewer && View.AttackOrigin.IsSet() &&
			MmoCombatFacing::StayPlanted(View.AttackOrigin, Aim ? View.FaceTarget : 0, Selected,
				FVector2D(Actor->GetActorLocation()), Actor->GetVelocity().Size2D());
		const AActor* Faced = Now < View.FaceUntil ? Aim : nullptr;
		if (!Faced && !bPlanted)
		{
			View.FaceTarget = 0;
			// 옆으로 크게 비킨 공격자가 다음 타격 전에 원래 방향으로 돌아갔다 다시 꺾이지 않게 한다.
			if (Viewer && Now < View.HoldSpacingUntil && View.CrowdGoal.SizeSquared2D() > FMath::Square(MmoCrowdSpacing::MaxShift) &&
				FVector::DistSquared2D(Actor->GetActorLocation(), Viewer->GetActorLocation()) < FMath::Square(300.))
			{
				Faced = Viewer;
			}
		}
		const auto* Npc = !Faced && Viewer && View.Look && View.Look->Kind == UMmoEntityVisuals::NpcKind()
			? Data.Npc(View.Look->Key) : nullptr;
		const float BodyYaw = static_cast<float>(Actor->GetActorRotation().Yaw);
		if (Npc && Npc->role() != portfolio::mmo::data::NPC_ROLE_GUARD)
		{
			const float Goal = FMath::UnwindDegrees(BodyYaw + static_cast<float>(MmoNpcFacing::Goal(Actor->GetActorLocation(), Viewer->GetActorLocation(), BodyYaw)));
			View.MeshWorldYaw = MmoNpcFacing::Turn(View.MeshWorldYaw.Get(Goal), Goal, DeltaTime);
		}
		else if (Faced || View.MeshWorldYaw.IsSet())
		{
			const FVector ToTarget = Faced ? Faced->GetActorLocation() - Actor->GetActorLocation() : FVector::ZeroVector;
			const float Current = View.MeshWorldYaw.Get(BodyYaw);
			// 발밑에서 겹치면 미세한 위치 변화에 반응하지 않고 마지막 조준 방향을 유지한다.
			float Goal = bPlanted ? Current : BodyYaw;
			if (Faced)
			{
				Goal = ToTarget.SizeSquared2D() <= 1.0 ? Current : static_cast<float>(ToTarget.Rotation().Yaw);
			}
			View.MeshWorldYaw = MmoCombatFacing::Turn(Current, Goal, DeltaTime, Faced != nullptr);
			if (!Faced && !bPlanted && FMath::Abs(FMath::FindDeltaAngleDegrees(BodyYaw, View.MeshWorldYaw.GetValue())) < .5f)
			{
				ComponentsOf(*Actor).Key->SetRelativeRotation(FRotator(0., -90., 0.));
				View.MeshWorldYaw.Reset();
			}
		}
		// 들여온 메시의 기본 방향(−90°)에 현재 캡슐과의 차이만 반영한다.
		if (View.MeshWorldYaw.IsSet())
		{
			const float Offset = FMath::FindDeltaAngleDegrees(BodyYaw, View.MeshWorldYaw.GetValue());
			ComponentsOf(*Actor).Key->SetRelativeRotation(FRotator(0., -90. + Offset, 0.));
		}
		if (AMmoFxActor* Lens = View.StarLens.Get())
		{
			// 당기는 동안은 궁수가 바라보는 쪽에 둔다. Star의 화살촉은 발사 자세에서 전방 45.6 cm, 오른쪽 18.3 cm, 지상 123.5 cm다.
			const FRotator Facing(0., View.MeshWorldYaw.Get(BodyYaw), 0.);
			Lens->SetActorTransform(MmoArrowFlight::Lens(ChestOf(*Actor), Facing.RotateVector(FVector(45.6, 18.3, 23.5)), Facing.Vector()));
		}
		if (AMmoFxActor* Light = View.ChargeFocus.Get(); Light && Light->GetAttachParentActor() && View.Look)
		{
			const auto* Anim = Cast<UMmoAnimInstance>(ComponentsOf(*Actor).Key->GetAnimInstance());
			if (Anim && Anim->ActionTime(View.Look->SkillMotions.FindRef(205).Get()) >= MmoStrikes::Release)
			{
				Light->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
			}
		}
		if (View.FlashUntil.IsSet())
		{
			const double Left = View.FlashUntil.GetValue() - Now;
			if (View.FlashMaterial)
			{
				View.FlashMaterial->SetScalarParameterValue(TEXT("Flash"), FlashOpacity(Left - View.GlowSeconds, View.FlashPeak));
				View.FlashMaterial->SetVectorParameterValue(TEXT("Glow"), GlowAt(View, Left));
			}
			if (Left <= 0.0)
			{
				const auto [Mesh, Placeholder] = ComponentsOf(*Actor);
				if (Mesh->GetOverlayMaterial() == View.FlashMaterial && View.Frost <= 0.f && View.Mire <= 0.f)
				{
					Mesh->SetOverlayMaterial(nullptr);
				}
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
	if (IsValid(View->SwordWake))
	{
		View->SwordWake->StopSwing();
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

void UMmoEntitySubsystem::FlashHit(uint32 Id, uint32 Skill, double Now, float Peak)
{
	FMmoEntityView* View = Views.Find(Id);
	AActor* Actor = View ? View->Actor.Get() : nullptr;
	UMaterialInstanceDynamic* Material = Actor ? BodyOverlay(*View) : nullptr;
	if (!Material)
	{
		return;
	}
	Material->SetScalarParameterValue(TEXT("Flash"), Peak);
	View->FlashPeak = Peak;
	// 모습을 입힌 메시와 자리 표시 가운데 보이는 쪽에 덮는다.
	const auto [Mesh, Placeholder] = ComponentsOf(*Actor);
	if (!Mesh->IsVisible())
	{
		Placeholder->SetOverlayMaterial(Material);
	}
	else if (!OccludedPlayer || Mesh->GetOverlayMaterial() != OccludedPlayer)
	{
		Mesh->SetOverlayMaterial(Material);
	}
	View->Glow = Skill ? Cues().GlowOf(static_cast<int32>(Skill)) : FLinearColor::Transparent;
	View->GlowSeconds = View->Glow.GetMax() > 0.f ? SkillGlowSeconds : 0.;
	View->FlashUntil = Now + HitFlashSeconds + View->GlowSeconds;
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
	if (View)
	{
		View->Work.Reset();
	}
	if (AActor* Actor = View ? FindActor(Event.Target) : nullptr;
		Actor && Found != World.Entities().end() && Found->second.Info.progress().kind() == portfolio::mmo::PROGRESS_KIND_RECALL)
	{
		EndCharge(Event.Target);
		View->CastEnd = Found->second.Info.progress().end_tick();
		const double Left = (View->CastEnd.GetValue() - World.Clock().Now(FPlatformTime::Seconds())) / MmoWorld::Units::TicksPerSecond;
		View->ChargeSeal = Cues().Play(EMmoCue::Recall, 0, 0, ChestOf(*Actor), FRotator::ZeroRotator, FMath::Max(Left, .1));
		return;
	}
	if (Found != World.Entities().end() && (Found->second.Info.progress().kind() == portfolio::mmo::PROGRESS_KIND_GATHER
		|| Found->second.Info.progress().kind() == portfolio::mmo::PROGRESS_KIND_CRAFT))
	{
		// 채집(47)과 제작(48. 팩에 제작 동작이 없어 같은 줍는 동작): 끝나는 틱까지 그 동작을 되풀이한다(남의 것도 보임).
		if (View)
		{
			View->CastEnd = Found->second.Info.progress().end_tick();
			const portfolio::mmo::data::GatherNodesRow* Node = Found->second.Info.progress().kind() == portfolio::mmo::PROGRESS_KIND_GATHER ? Data.GatherNode(Event.Skill) : nullptr;
			View->Work = Node ? static_cast<int32>(Node->kind()) : 0;
			View->NextWork = FPlatformTime::Seconds() + WorkSeconds * .4;
			// 진행 패킷에는 채집물의 개체 번호가 없다. 같은 종류 가운데 가장 가까운 것을 보고 선다.
			if (const AActor* Self = FindActor(Event.Target))
			{
				const FVector Hand = ChestOf(*Self) - FVector(0., 0., 30.);
				View->WorkPoint = Hand + Self->GetActorForwardVector() * 75.;
				double Nearest = 500.;
				for (const auto& [Id, Entity] : World.Entities())
				{
					const AActor* Thing = Node && Entity.Info.kind() == portfolio::mmo::ENTITY_KIND_GATHER_NODE && Entity.Info.template_id() == Event.Skill ? FindActor(Id) : nullptr;
					if (const double Away = Thing ? FVector::Dist2D(Thing->GetActorLocation(), Self->GetActorLocation()) : Nearest; Away < Nearest)
					{
						Nearest = Away;
						// 채집물의 앞면: 내 쪽으로 반 걸음.
						View->WorkPoint = Hand + (Thing->GetActorLocation() - Self->GetActorLocation()).GetSafeNormal2D() * FMath::Max(Away - 50., 60.);
						FaceTarget(Event.Target, Id, FPlatformTime::Seconds());
						View->FaceUntil = FPlatformTime::Seconds() + (View->CastEnd.GetValue() - World.Clock().Now(FPlatformTime::Seconds())) / MmoWorld::Units::TicksPerSecond;
					}
				}
			}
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
		ChargeSpell(Event.Target, *Actor, static_cast<int32>(Event.Skill), Skill->cast_ms() * .001f);
		if (Event.CastTarget != 0 && Event.Target == World.SelfId())
		{
			AActor* Aim = FindActor(Event.CastTarget);
			AMmoFxActor* Fall = Aim ? Cues().Play(EMmoCue::SkillApproach, 0, static_cast<int32>(Event.Skill),
				ChestOf(*Aim), FacingOf(Event.Target, Event.CastTarget), Skill->cast_ms() * .001f) : nullptr;
			if (Fall)
			{
				// 대상이 회전하거나 배율이 달라도 낙하축과 크기는 고정한다.
				Fall->GetRootComponent()->SetAbsolute(false, true, true);
				if (Fall->AttachToActor(Aim, FAttachmentTransformRules::KeepWorldTransform))
				{
					ApproachEffect = Fall;
					ApproachCaster = Event.Target;
					ApproachTarget = Event.CastTarget;
				}
				else
				{
					Fall->Destroy();
				}
			}
		}
	}
}

void UMmoEntitySubsystem::PreviewEffects(const MmoWorld::FWorldState& World, const MmoData::FGameData& Data)
{
	// 느린 화면(slomo)으로 살필 때 동작과 이펙트가 함께 느려지도록 게임의 시계를 쓴다.
	const double Now = GetWorld()->GetTimeSeconds();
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
		PlayCast(World.SelfId(), PreviewSkill, Self->GetActorRotation());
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
	if (PreviewSkill == 9 || PreviewSkill == 10)
	{
		// 9는 내 직업의 치명타, 10은 평타. 2 m 앞에서 터진다.
		UE_LOG(LogTemp, Display, TEXT("FxPreview: skill %d"), PreviewSkill);
		const TPair<int32, int32> Mine = CueKey(World.SelfId());
		Cues().Play(PreviewSkill == 9 ? EMmoCue::Critical : EMmoCue::Hit, Mine.Key, Mine.Value, ChestOf(*Self) + Self->GetActorForwardVector() * 200., Self->GetActorRotation());
		PreviewNext = Now + 1.5;
		return;
	}
	if (PreviewSkill < 0 || PreviewSkill >= 1000 || (PreviewSkill >= 11 && PreviewSkill <= 16))
	{
		// 11은 몬스터의 등장, 12~14는 나무·광맥·풀의 손놀림, 15는 제작, 16은 내 캐릭터의 쓰러짐. 음수는 그 번호 몬스터의 쓰러짐, 1000을 더한 수는 그 몬스터에게 맞음이다.
		UE_LOG(LogTemp, Display, TEXT("FxPreview: skill %d"), PreviewSkill);
		const bool bDeath = PreviewSkill < 0 || PreviewSkill == 16, bStruck = PreviewSkill >= 1000;
		const FVector At = ChestOf(*Self) + Self->GetActorForwardVector() * (bStruck ? 40. : 220.);
		Cues().Play(bDeath ? EMmoCue::Death : bStruck ? EMmoCue::Hit : PreviewSkill == 11 ? EMmoCue::Emerge : EMmoCue::Work,
			PreviewSkill == 16 ? UMmoEntityVisuals::PlayerKind() : bDeath || bStruck ? UMmoEntityVisuals::MonsterKind() : 0, bDeath ? FMath::Max(-PreviewSkill, 0) : bStruck ? PreviewSkill - 1000 : PreviewSkill == 11 ? 0 : (PreviewSkill - 11) % 4,
			At, Self->GetActorRotation() + FRotator(0., bStruck ? 180. : 0., 0.));
		PreviewNext = Now + 3.;
		return;
	}
	if (PreviewSkill >= 17 && PreviewSkill <= 20)
	{
		// 17은 줍기, 18은 걸어갈 곳, 19와 20은 공격력과 방어력 강화가 켜져 있는 동안(2.5초).
		UE_LOG(LogTemp, Display, TEXT("FxPreview: skill %d"), PreviewSkill);
		Cues().Play(PreviewSkill == 17 ? EMmoCue::PickUp : PreviewSkill == 18 ? EMmoCue::MoveMark : EMmoCue::Buffed, 0,
			PreviewSkill < 19 ? 0 : PreviewSkill == 19 ? portfolio::mmo::data::EFFECT_KIND_ATTACK_UP : portfolio::mmo::data::EFFECT_KIND_DEFENSE_UP,
			ChestOf(*Self) + (PreviewSkill == 18 ? Self->GetActorForwardVector() * 220. : FVector::ZeroVector), FRotator::ZeroRotator, PreviewSkill < 19 ? 0.f : 2.5f);
		PreviewNext = Now + 3.;
		return;
	}
	if (PreviewSkill >= 1 && PreviewSkill <= 8)
	{
		// 스킬이 아닌 연출: 1은 레벨 업, 2는 부활, 3은 감속, 4는 기절, 5는 도착, 6은 귀환, 7과 8은 체력과 마나 물약. 상태와 귀환은 2.5초 동안 보인다.
		constexpr EMmoCue Shown[] = { EMmoCue::LevelUp, EMmoCue::Revive, EMmoCue::Snared, EMmoCue::Dazed, EMmoCue::Arrive, EMmoCue::Recall, EMmoCue::Drink, EMmoCue::Drink };
		UE_LOG(LogTemp, Display, TEXT("FxPreview: skill %d"), PreviewSkill);
		const FVector Lift(0., 0., PreviewSkill == 3 ? -96. : PreviewSkill == 4 ? BodyHeight(World.SelfId()) - 79. : 0.);
		Cues().Play(Shown[PreviewSkill - 1], 0, FMath::Max(PreviewSkill - 6, 0), ChestOf(*Self) + Lift, FRotator::ZeroRotator, PreviewSkill > 2 && PreviewSkill != 5 ? 2.5 : 0.);
		PreviewNext = Now + 3.0;
		return;
	}
	Skill = Data.Skill(PreviewSkill);
	const double Cast = Skill ? Skill->cast_ms() / 1000.0 : 0.0;
	if (Cast > 0.)
	{
		ChargeSpell(World.SelfId(), *Self, PreviewSkill, Cast);
	}
	if (Cast > 0. && MmoWorld::FCombatState::TargetsOther(*Skill))
	{
		Cues().Play(EMmoCue::SkillApproach, 0, PreviewSkill, ChestOf(*Self) + Forward, Self->GetActorRotation(), Cast);
	}
	if (!TrySkillMotion(World.SelfId(), PreviewSkill))
	{
		PlayAction(World.SelfId(), &FMmoEntityVisual::Skill, PreviewSkill);
	}
	UE_LOG(LogTemp, Display, TEXT("FxPreview: skill %d"), PreviewSkill);
	PreviewCastAt = Now + Cast;
	PreviewHitAt = PreviewCastAt + (Skill ? Skill->hit_delay_ms() / 1000.0 - MmoStrikes::Lead(PreviewSkill) : 0.0);
	PreviewNext = PreviewHitAt + 3.0;
}

bool UMmoEntitySubsystem::IncomingSpell(uint32 Id, FVector& Center, double& Radius) const
{
	return Id == ApproachTarget && ApproachEffect.IsValid() && ApproachEffect->LeadingSphere(Center, Radius);
}

void UMmoEntitySubsystem::EndCharge(uint32 Id, bool bLeaving)
{
	if (Id == ApproachCaster || (bLeaving && Id == ApproachTarget))
	{
		if (ApproachEffect.IsValid())
		{
			ApproachEffect->Destroy();
		}
		ApproachEffect.Reset();
		ApproachCaster = ApproachTarget = 0;
	}
	// 시전의 연출은 개체의 그리기 상태에 있어, 개체가 나가면 함께 없어진다(114).
	if (FMmoEntityView* View = Views.Find(Id))
	{
		if (View->ChargeSeal.IsValid())
		{
			View->ChargeSeal->Finish();
		}
		if (View->ChargeFocus.IsValid())
		{
			View->ChargeFocus->Finish();
			UE_LOG(LogTemp, Verbose, TEXT("Ended focus for %u"), Id);
		}
		View->ChargeSeal.Reset();
		View->ChargeFocus.Reset();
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
	if (FMmoEntityView* View = Views.Find(Id))
	{
		View->BusyUntil = 0.;
		View->NextStrike.Reset();
	}
	if (AActor* Actor = FindActor(Id); Actor && LookOf(Id))
	{
		MmoCharacterLook::StopAction(*ComponentsOf(*Actor).Key);
	}
}

void UMmoEntitySubsystem::DropHits(uint32 Caster, uint32 Skill)
{
	PendingHits.RemoveAllSwap([Caster, Skill](const FPendingHit& Hit)
	{
		if (Hit.Caster != Caster || (Skill != 0 && Hit.Skill != Skill))
		{
			return false;
		}
		if (AMmoFxActor* Shot = Hit.Shot.Get())
		{
			Shot->Land();
		}
		return true;
	});
	if (FMmoEntityView* View = Views.Find(Caster))
	{
		View->StrikingUntil = 0.;
	}
}

void UMmoEntitySubsystem::PlayBlow(uint32 Id, uint32 SkillId, float From)
{
	const FMmoEntityVisual* Row = LookOf(Id);
	const bool bSkill = SkillId != 0 && Row && (!Row->Skill.IsNull() || Row->SkillMotions.Contains(SkillId));
	PlayAction(Id, bSkill ? &FMmoEntityVisual::Skill : &FMmoEntityVisual::Attack, SkillId, From);
}

void UMmoEntitySubsystem::PlayStrike(uint32 Id, uint32 SkillId, double HitSeconds)
{
	FMmoEntityView* View = Views.Find(Id);
	if (!View)
	{
		return;
	}
	const double Now = FPlatformTime::Seconds();
	const MmoStrikes::EJoin Join = MmoStrikes::Order(Now, View->StrikeAt, View->BusyUntil, Now + HitSeconds, SkillId != 0);
	if (Join == MmoStrikes::EJoin::Wait)
	{
		View->NextStrike = SkillId;
		View->NextStart = Now;
		View->NextStrikeAt = Now + HitSeconds;
	}
	else if (Join == MmoStrikes::EJoin::Now)
	{
		View->NextStrike.Reset();
		View->StrikeAt = Now + HitSeconds;
		View->BusyUntil = BusyAfter(SkillId, Now, View->StrikeAt);
		PlayBlow(Id, SkillId, 0.f);
	}
}

void UMmoEntitySubsystem::PlayAction(uint32 Id, TSoftObjectPtr<UAnimSequence> FMmoEntityVisual::* Action, uint32 SkillId, float From)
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
		if (Action == &FMmoEntityVisual::Attack)
		{
			const auto* Current = Cast<UMmoAnimInstance>(Mesh.GetAnimInstance());
			if (Current && Current->IsStrikingArea())
			{
				return;
			}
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
		// 전용 동작과 공통 동작 모두 같은 경로에서 재생해야 회전 베기에도 칼끝 표본이 쌓인다.
		UAnimSequence* Sequence = Action == &FMmoEntityVisual::Skill ? Row->SkillMotions.FindRef(SkillId).Get() : nullptr;
		if (!Sequence)
		{
			Sequence = (Row->*Action).Get();
		}
		// 마법사의 공용 기술 클립은 왼손 시전이다. 평타가 이어질 때만 두 동작을 번갈아 쓴다.
		if (Action == &FMmoEntityVisual::Attack && Sequence && IsPlayerMage(Row))
		{
			if (FMmoEntityView* View = Views.Find(Id))
			{
				const double Now = FPlatformTime::Seconds();
				if (Now < View->PalmAttackUntil && Row->Skill.IsValid())
				{
					Sequence = Row->Skill.Get();
					View->PalmAttackUntil = 0.;
				}
				else
				{
					View->PalmAttackUntil = Now + 1.5 * Sequence->GetPlayLength();
				}
			}
		}
		// 회오리는 골반부터 돈다. 움직이는 중에 상체만 틀면 돌지 않으므로 한 바퀴를 도는 동안은 온몸으로 튼다.
		MmoStrikes::FPace Pace;
		if (Sequence && Action != &FMmoEntityVisual::Hit && Row->Kind == UMmoEntityVisuals::PlayerKind())
		{
			// 동작의 모양은 그대로 두고 데이터의 맞는 때와 끝나는 때에 맞춰 빠르게 튼다.
			const MmoData::FGameData& Data = GetWorld()->GetGameInstance()->GetSubsystem<UMmoSession>()->Data();
			const auto* Skill = SkillId ? Data.Skill(SkillId) : nullptr;
			const auto* Class = Data.Class(Row->Key);
			const uint32 Hit = Skill ? Skill->cast_ms() + Skill->hit_delay_ms() : !SkillId && Class ? Class->hit_delay_ms() : 0;
			const uint32 End = Skill ? Skill->cast_ms() + Skill->action_ms() : 0;
			Pace = MmoStrikes::Pace(MmoStrikes::Authored(Row->Key, SkillId), Sequence->GetPlayLength(), Hit * .001f - MmoStrikes::Flight(SkillId) + MmoStrikes::Throw(SkillId), End * .001f);
			From = Pace.At(From);
		}
		MmoCharacterLook::PlayAction(Mesh, Sequence, false, SkillId == 104 ? WhirlSeconds : 0.f, From, Pace);
		// 내려치기와 공격용 베기만 표본을 모은다. 칼의 길에 놓는 이펙트가 이 표본을 읽는다.
		const bool bSlash = SkillId == 101 || SkillId == 102 || SkillId == 104 || SkillId == 105;
		if (Sequence && (Action == &FMmoEntityVisual::Attack || bSlash) &&
			Mesh.DoesSocketExist(UMmoEntityVisuals::SwordPoint))
		{
			FMmoEntityView* View = Views.Find(Id);
			if (!View || View->ShownWeapon.Get(0) == 0)
			{
				return;
			}
			if (!IsValid(View->SwordWake))
			{
				View->SwordWake = NewObject<UMmoSwordWake>(Actor);
				View->SwordWake->SetupAttachment(&Mesh);
				View->SwordWake->RegisterComponent();
			}
			View->SwordWake->BeginSwing(Sequence, bSlash ? SkillId : 0);
		}
	}
}

void UMmoEntitySubsystem::DrawFlight(FPendingHit& Hit, double Remaining)
{
	const double Length = MmoStrikes::Flight(Hit.Skill);
	const double Elapsed = Length - Remaining;
	if (Elapsed < 0. || Length <= 0.)
	{
		return;
	}
	const bool bRain = Hit.Skill == 304;
	const bool bArrow = Hit.Skill != 205;
	AMmoFxActor* Shot = Hit.Shot.Get();
	AActor* Target = FindActor(Hit.Anchor);
	if (Elapsed >= (bRain ? MmoArrowFlight::RiseSeconds : Length) || (!bRain && !Target))
	{
		if (Shot)
		{
			Shot->Land();
		}
		return;
	}
	if (!Shot)
	{
		FMmoEntityView* View = Views.Find(Hit.Caster);
		AActor* Caster = FindActor(Hit.Caster);
		const FMmoEntityVisual* Look = LookOf(Hit.Caster);
		if (!View || !Caster || !Look || (bArrow && (View->ShownWeapon.Get(0) == 0 || !Look->Arrow || !Look->ArrowTrail)))
		{
			return;
		}
		USkeletalMeshComponent* Mesh = ComponentsOf(*Caster).Key;
		const UMmoAnimInstance* Anim = Cast<UMmoAnimInstance>(Mesh->GetAnimInstance());
		const FName Tip = bArrow ? UMmoEntityVisuals::ArrowPoint : UMmoEntityVisuals::FocusSocket;
		if (!Anim || (bArrow && Anim->ActionTime(Look->SkillMotions.FindRef(Hit.Skill).Get()) < 0.f) || !Mesh->DoesSocketExist(Tip))
		{
			return;
		}
		Hit.Origin = bArrow ? Mesh->GetSocketLocation(Tip) : View->ThrownFrom.Get(Mesh->GetSocketLocation(Tip));
		View->ThrownFrom.Reset();
		// 시위가 풀리면 두 지점이 급격히 가까워진다. 이때만 발사 순간의 메시 좌표계 방향을 쓴다.
		static const FName String(TEXT("string"));
		Hit.Aim = Hit.Origin - Mesh->GetSocketLocation(String);
		if (Hit.Aim.SizeSquared() < FMath::Square(52.) || Hit.Aim.Z < 30.)
		{
			Hit.Aim = Mesh->GetComponentTransform().TransformVectorNoScale(MmoArrowFlight::RainDraw);
		}
		Shot = bArrow ? Cues().StartProjectile(Look->Kind, Look->Key, Look, Hit.Origin, Hit.Skill) : Cues().StartProjectile(0, Hit.Skill, nullptr, Hit.Origin);
		if (!Shot)
		{
			return;
		}
		Hit.Shot = Shot;
		Shot->SetLifeSpan(static_cast<float>(Length) + .1f);
		if (!bRain)
		{
			const FVector Body = ChestOf(*Caster);
			Shot->SetLaunchOffset(Hit.Origin - Body);
			Hit.Origin = Body;
		}
	}
	if (bRain)
	{
		const auto Path = MmoArrowFlight::Rise(Hit.Aim, Elapsed);
		Shot->MoveLine(Hit.Origin + Path.Offset, Path.Tangent.GetSafeNormal(), Path.Offset.Size());
		return;
	}
	const FVector Goal = ImpactOf(Hit.Caster, Hit.Anchor, *Target);
	const FVector Place = FMath::Lerp(Hit.Origin, Goal, Elapsed / Length);
	Shot->MoveHoming(Place, Goal, FVector::Dist2D(Hit.Origin, Place));
}

void UMmoEntitySubsystem::DrawCombat(const MmoWorld::FWorldState& World, MmoWorld::FCombatState& Combat)
{
	const double Now = FPlatformTime::Seconds();
	Combat.UpdateProjectiles(World, Now);

	// 화살과 발광탄은 같은 수명 규칙을 따른다. 로드 중이거나 연출 상한에 걸렸다면 다음 프레임에 다시 본다.
	const auto Flight = [this](auto& Effects, uint32 Id, uint32 Caster, const FVector& Location, uint32 Skill, bool bBasicAttack) -> AMmoFxActor*
	{
		TObjectPtr<AMmoFxActor>& Shape = Effects.FindOrAdd(Id);
		if (!IsValid(Shape))
		{
			const auto Key = CueKey(Caster);
			const FMmoEntityVisual* Look = Visuals ? Visuals->Find(Key.Key, Key.Value) : nullptr;
			Shape = Cues().StartProjectile(Key.Key, Key.Value, Look, Location, static_cast<int32>(Skill));
			const FMmoEntityView* Source = Views.Find(Caster);
			if (Shape && Source && IsValid(Source->Actor) && Look)
			{
				USkeletalMeshComponent* Body = ComponentsOf(*Source->Actor).Key;
				const FName Focus = Look->Arrow ? UMmoEntityVisuals::ArrowPoint :
					(bBasicAttack ? AttackFocus(Look, Body) : UMmoEntityVisuals::FocusSocket);
				if (Body && Body->DoesSocketExist(Focus))
				{
					FVector Origin = ChestOf(*Source->Actor);
					if (Look->Arrow)
					{
						// 수평 이동은 서버의 발사 위치를 따르고 높이는 활을 기준으로 삼는다.
						Origin.Z = Location.Z;
					}
					Shape->SetLaunchOffset(Body->GetSocketLocation(Focus) - Origin);
					// 손이나 지팡이를 거둬도 마지막 섬광은 발사 자리에 남긴다.
					const FMmoEntityView* CasterView = Views.Find(Caster);
					if (AMmoFxActor* Light = CasterView ? CasterView->ChargeFocus.Get() : nullptr; Light && Light->GetAttachParentSocketName() == Focus)
					{
						Light->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
						EndCharge(Caster);
					}
				}
			}
		}
		return Shape;
	};
	const auto Retire = [](auto& Effects, const TSet<uint32>& Flying)
	{
		for (auto It = Effects.CreateIterator(); It; ++It)
		{
			if (!Flying.Contains(It.Key()))
			{
				if (IsValid(It.Value()))
				{
					It.Value()->Land();
				}
				It.RemoveCurrent();
			}
		}
	};
	TSet<uint32> Flying;
	for (const MmoWorld::FProjectile& Shot : Combat.Projectiles())
	{
		Flying.Add(Shot.Id);
		if (!Shot.bLaunched)
		{
			// 첫 동작은 클라이언트가 앞서 재생한다. 빛을 모으는 시간은 서버가 확정한 탄에 맞춘다.
			if (!ProjectileEffects.Contains(Shot.Id))
			{
				ProjectileEffects.Add(Shot.Id, nullptr);
				GatherLight(Shot.Attacker, static_cast<float>(Shot.LaunchSeconds - Now));
			}
			continue;
		}
		const FVector Location = MmoCoordinates::ToWorld(Shot.X, Shot.Z) + Chest;
		const FVector Target = MmoCoordinates::ToWorld(Shot.TargetX, Shot.TargetZ) + Chest;
		const double Travel = MmoWorld::Units::ToMeters(Shot.Speed * (Now - Shot.LaunchSeconds)) * 100.;
		// 유도탄은 출발점에서 도착점까지 표시 보정량만 보간한다. 직선탄은 원래 궤도를 지킨다.
		const auto* Source = Views.Find(Shot.Attacker);
		const auto* Dest = Views.Find(Shot.Target);
		const FVector EndShift = Dest ? Dest->CrowdShift : FVector::ZeroVector;
		const FVector Drawn = Location + MmoCrowdSpacing::ShotShift(Source ? Source->CrowdShift : FVector::ZeroVector,
			EndShift, Travel, FVector::Dist2D(Location, Target));
		if (AMmoFxActor* Shape = Flight(ProjectileEffects, Shot.Id, Shot.Attacker, Drawn, 0, true))
		{
			Shape->MoveHoming(Drawn, Target + EndShift, Travel);
		}
	}
	Retire(ProjectileEffects, Flying);

	// 직선 스킬은 서버의 발사 위치, 방향, 틱만 쓴다. 시전자의 현재 위치나 타깃 쪽으로 굽히지 않는다.
	const double ServerTick = World.Clock().Now(Now);
	const MmoData::FGameData& Data = GetWorld()->GetGameInstance()->GetSubsystem<UMmoSession>()->Data();
	// 맞았다는 소식이 올 때까지 앞을 막은 몸의 겉면에 세워 둔다. 겨눈 개체가 살아 있으면 서버처럼 그것만 보고 다른 몸은 지나간다.
	const auto Block = [&](uint32 Aimed, const FVector& Start, const FVector& Direction, double Travel, uint32* Hit = nullptr)
	{
		const auto Target = World.Entities().find(Aimed);
		const bool bAimed = Target != World.Entities().end() && !Target->second.Info.dead();
		for (const auto& [Id, Entity] : World.Entities())
		{
			if (bAimed && Id != Aimed)
			{
				continue;
			}
			const auto* Row = Entity.Info.kind() == portfolio::mmo::ENTITY_KIND_MONSTER && !Entity.Info.dead() ? Data.Monster(Entity.Info.template_id()) : nullptr;
			if (const AActor* Body = Row ? FindActor(Id) : nullptr)
			{
				const double Surface = MmoArrowFlight::Stop(Start, Direction, Body->GetActorLocation(), Row->radius() * 100., Travel);
				if (Hit && Surface < Travel)
				{
					*Hit = Id;
				}
				Travel = Surface;
			}
		}
		return Travel;
	};
	// 직선 탄이 닿을 곳. 막는 몸이 있으면 타격이 터지는 높이, 없으면 날아갈 끝의 가슴 높이다.
	const auto GoalOf = [&](uint32 Caster, uint32 Aimed, const FVector& Start, const FVector& Direction)
	{
		uint32 Hit = 0;
		const double Span = Block(Aimed, Start, Direction, 800., &Hit);
		AActor* Body = Hit ? FindActor(Hit) : nullptr;
		const FVector End = Start + Direction * Span;
		return FVector2D(Span, (Body ? ImpactOf(Caster, Hit, *Body).Z : AMmoTerrain::GroundZ(End.X, End.Y) + Chest.Z) - Start.Z);
	};
	Flying.Reset();
	for (auto& [Id, View] : Views)
	{
		FMmoEarlyShot* Shot = View.EarlyShot.GetPtrOrNull();
		const double Elapsed = Shot ? Now - Shot->At : -1.;
		if (Elapsed < 0.)
		{
			continue;
		}
		// 놓기 전에 기절하거나 쓰러졌으면 서버도 쏘지 않는다. 0.4초가 지나도 소식이 없으면 접는다.
		const UMmoAnimInstance* Anim = IsValid(View.Actor) && View.Look ? Cast<UMmoAnimInstance>(ComponentsOf(*View.Actor).Key->GetAnimInstance()) : nullptr;
		if (Elapsed > .4 || !Anim || Anim->ActionTime(View.Look->SkillMotions.FindRef(Shot->Skill).Get()) < 0.f)
		{
			View.EarlyShot.Reset();
			continue;
		}
		if (!EarlyEffects.Contains(Id))
		{
			Shot->Start = ChestOf(*View.Actor);
			Shot->Direction = FacingOf(Id, Shot->Target).Vector();
		}
		if (AMmoFxActor* Shape = Flight(EarlyEffects, Id, Id, Shot->Start, Shot->Skill, false))
		{
			const double Span = Block(Shot->Target, Shot->Start, Shot->Direction, 800.);
			if (Shape->LeadFrom(Shot->Direction))
			{
				Shape->Goal = GoalOf(Id, Shot->Target, Shot->Start, Shot->Direction);
				Shape->Flown = FMath::Min(Shape->Reach(), Span);
				Shape->FlownAt = Shot->At;
			}
			// 소식이 끝내 없어도 앞을 막은 몸까지의 6할을 넘지 않는다.
			const double Next = MmoArrowFlight::Close(Shape->Flown, Span, Span / FMath::Max(Shot->Speed, 1.) + MmoArrowFlight::NewsDelay - (Shape->FlownAt - Shot->At), Now - Shape->FlownAt);
			Shape->Flown = FMath::Max(Shape->Flown, FMath::Min(Next, Span * .6));
			Shape->FlownAt = Now;
			Shape->MoveLine(Shot->Start + Shot->Direction * Shape->Flown, Shot->Direction, FMath::Max(Shape->Flown - Shape->Reach(), 0.));
			Flying.Add(Id);
		}
	}
	Retire(EarlyEffects, Flying);

	Flying.Reset();
	for (const MmoWorld::FLineProjectile& Line : Combat.LineProjectiles())
	{
		const MmoWorld::FPose Pose = Line.At(ServerTick);
		const FVector Location = MmoCoordinates::ToWorld(Pose.X, Pose.Z) + Chest;
		Flying.Add(Line.Id);
		const FVector Start = MmoCoordinates::ToWorld(Line.X, Line.Z) + Chest;
		const FVector Direction = MmoCoordinates::ToRotator(Line.Yaw).Vector();
		const bool bNew = !LineEffects.Contains(Line.Id);
		if (FMmoEntityView* Caster = bNew ? Views.Find(Line.Caster) : nullptr)
		{
			// 먼저 띄운 탄이 있으면 그것을 이어 쓴다.
			TObjectPtr<AMmoFxActor> Early;
			if (EarlyEffects.RemoveAndCopyValue(Line.Caster, Early) && IsValid(Early) && Caster->EarlyShot)
			{
				LineEffects.Add(Line.Id, Early);
			}
			Caster->EarlyShot.Reset();
		}
		if (AMmoFxActor* Shape = Flight(LineEffects, Line.Id, Line.Caster, Location, Line.Skill, false))
		{
			const bool bLed = Shape->LeadFrom(Direction);
			if (!Shape->Goal)
			{
				Shape->Goal = GoalOf(Line.Caster, Line.Target, Start, Direction);
			}
			// 서버 방향을 처음 받은 순간, 화살과 같은 위치 보정으로 조준 연출을 고정한다.
			FMmoEntityView* View = bNew ? Views.Find(Line.Caster) : nullptr;
			if (AMmoFxActor* Lens = View ? View->StarLens.Get() : nullptr)
			{
				Lens->SetActorTransform(MmoArrowFlight::Lens(Start, Shape->GetLaunchOffset().Get(FVector::ZeroVector), Direction, Shape->Goal->X, Shape->Goal->Y));
				View->StarLens.Reset();
			}
			const double Sent = FVector::Dist2D(Start, Location);
			double Travel = Block(Line.Target, Start, Direction, Sent);
			if (!Shape->IsArrow())
			{
				const double Span = Block(Line.Target, Start, Direction, 800.);
				if (bLed)
				{
					Shape->Flown = FMath::Min(Shape->Reach(), Span);
					Shape->FlownAt = Now;
				}
				const double Left = (Span - Sent) / FMath::Max(MmoWorld::Units::ToMeters(Line.Speed) * 100., 1.) + MmoArrowFlight::HitDelay;
				Travel = Shape->Flown = MmoArrowFlight::Close(Shape->Flown, Span, Left, Now - Shape->FlownAt);
				Shape->FlownAt = Now;
			}
			Shape->MoveLine(Start + Direction * Travel, Direction, FMath::Max(Travel - Shape->Reach(), 0.));
		}
	}
	Retire(LineEffects, Flying);

	// 앞의 동작이 맞을 때까지 기다린 공격과 스킬을 지난 만큼 건너뛰어 튼다. 맞는 때는 그대로다.
	for (auto& [Id, View] : Views)
	{
		if (View.NextStrike.IsSet() && Now >= View.BusyUntil)
		{
			const uint32 Skill = View.NextStrike.GetValue();
			View.NextStrike.Reset();
			View.StrikeAt = View.NextStrikeAt;
			View.BusyUntil = BusyAfter(Skill, View.NextStart, View.StrikeAt);
			PlayBlow(Id, Skill, static_cast<float>(Now - View.NextStart));
		}
	}

	// 때가 된 스킬의 맞는 연출을 튼다(그 자리의 개체가 나갔으면 버림).
	for (int32 Index = PendingHits.Num() - 1; Index >= 0; --Index)
	{
		DrawFlight(PendingHits[Index], PendingHits[Index].At - Now);
		if (Now < PendingHits[Index].At - MmoStrikes::Lead(PendingHits[Index].Skill))
		{
			continue;
		}
		if (!PendingHits[Index].bMissed)
		{
			PlaySkillHit(PendingHits[Index].Skill, PendingHits[Index].Caster, PendingHits[Index].Anchor, EMmoCue::SkillHit);
		}
		PendingHits.RemoveAtSwap(Index);
	}

	// 금색 선택 표식은 공격 판정과 구분하고 발밑과 그림자를 가리지 않는다.
	const AActor* Target = Combat.Target() != 0 ? FindActor(Combat.Target()) : nullptr;
	const double TargetHeight = Target ? BodyHeight(Combat.Target()) : 0.;
	if (AMmoCharacter* Viewer = Cast<AMmoCharacter>(FindActor(World.SelfId())))
	{
		TOptional<FVector> Center;
		if (Target && Target != Viewer && !Target->IsHidden())
		{
			Center = Target->GetActorLocation() + FVector(0., 0., TargetHeight * .49);
		}
		Viewer->SetCombatCenter(Center, FMath::Clamp(static_cast<float>(TargetHeight / 180.), 1.f, 4.f));
	}
	if (!TargetMarker && Target)
	{
		TargetMarker = SpawnMarker(TEXT("/Game/Effects/M_TargetSigil.M_TargetSigil"), 2);
	}
	if (TargetMarker)
	{
		TargetMarker->SetActorHiddenInGame(!Target);
		if (Target)
		{
			const double Diameter = FMath::Clamp(TargetHeight * .009 + FMath::Max(0., TargetHeight - 260.) * .007, 1.45, 5.5);
			TargetMarker->SetActorScale3D(FVector(Diameter, Diameter, 1.));
			const FVector Place = Target->GetActorLocation();
			double Lift = 0.0;
			const FQuat Tilt = AMmoTerrain::GroundTilt(Place.X, Place.Y, Diameter * 50.0, Lift);
			TargetMarker->SetActorLocationAndRotation(Place + FVector(0.0, 0.0, Lift + 4.0), Tilt);
		}
		OutlineTarget(Target && !Target->IsHidden() ? ComponentsOf(*const_cast<AActor*>(Target)).Key : nullptr);
	}
}

void UMmoEntitySubsystem::OutlineTarget(USkeletalMeshComponent* Body)
{
	if (Body && (!Body->IsVisible() || !Body->GetSkeletalMeshAsset()))
	{
		Body = nullptr;
	}
	if (!TargetOutline && Body)
	{
		TargetOutline = NewObject<USkeletalMeshComponent>(TargetMarker);
		TargetOutline->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		TargetOutline->SetCastShadow(false);
		TargetOutline->bUseAttachParentBound = true;
		// 껍데기는 그림자가 없어 다른 것에 1초 넘게 가리면 갱신이 멈춘다. 다시 보이는 순간 옛 자세가 몸 밖으로 드러나지 않게 늘 따라가게 한다.
		TargetOutline->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		TargetOutline->RegisterComponent();
	}
	if (!TargetOutline)
	{
		return;
	}
	TargetOutline->SetVisibility(Body != nullptr);
	// 몸이 엔진에 다시 등록되면 따라가던 자세의 연결만 끊긴다. 붙은 자리가 아니라 그 연결을 봐야 껍데기가 기본 자세로 굳지 않는다.
	if (!Body || (TargetOutline->LeaderPoseComponent == Body && TargetOutline->GetSkeletalMeshAsset() == Body->GetSkeletalMeshAsset()))
	{
		return;
	}
	TargetOutline->SetSkeletalMeshAsset(Body->GetSkeletalMeshAsset());
	TargetOutline->AttachToComponent(Body, FAttachmentTransformRules::SnapToTargetIncludingScale);
	TargetOutline->SetLeaderPoseComponent(Body);
	UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Effects/M_TargetOutline.M_TargetOutline"));
	for (int32 Index = 0; Index < TargetOutline->GetNumMaterials(); ++Index)
	{
		TargetOutline->SetMaterial(Index, Material);
	}
}

AStaticMeshActor* UMmoEntitySubsystem::SpawnMarker(const TCHAR* MaterialPath, int32 SortPriority)
{
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AStaticMeshActor* Marker = GetWorld()->SpawnActor<AStaticMeshActor>(FVector::ZeroVector, FRotator::ZeroRotator, Spawn);
	Marker->SetMobility(EComponentMobility::Movable);
	UStaticMeshComponent* Mesh = Marker->GetStaticMeshComponent();
	Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane")));
	Mesh->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, MaterialPath));
	Mesh->SetTranslucentSortPriority(SortPriority);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(false);
	return Marker;
}

AActor* UMmoEntitySubsystem::SpawnPet(uint32 PetId, const FVector& Location)
{
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AMmoEntityActor* Pet = GetWorld()->SpawnActor<AMmoEntityActor>(Location, FRotator::ZeroRotator, Spawn);
	if (!Pet)
	{
		return nullptr;
	}
	// 플레이어와 달리 펫은 대상이 아니다. 주인과 전리품의 클릭을 가로채지 않는다.
	Pet->SetActorEnableCollision(false);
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
	// 어두운 구역에서도 몬스터와 사람의 윤곽이 땅에서 떨어져 보이게 한다. 내 캐릭터의 값은 UpdateSideLight가 덮는다.
	Mesh->SetCustomPrimitiveDataFloat(MmoCharacterLook::HeroLightIndex, .34f);
	if (Info.kind() == portfolio::mmo::ENTITY_KIND_MONSTER)
	{
		// 연속된 개체 번호를 색 범위에 분산한다. 화면에 다시 들어와도 같은 번호는 같은 색을 쓴다.
		const float Shade = static_cast<float>((Id * 2654435761u) >> 16u) / 65535.f;
		Mesh->SetCustomPrimitiveDataFloat(MmoCharacterLook::HideVariationIndex, Shade);
	}
	const FMmoEntityVisual* Row = Visuals->Find(Info.kind(), KeyOf(Info));
	// 불러오는 동안은 아무것도 그리지 않는다. 색 상자와 캡슐이 잠깐 비치면 고장으로 보인다. 도형은 그림이 없는 템플릿에만 쓴다.
	const auto Stand = [this, Kind = Info.kind()](AActor& Body, bool bLoading)
	{
		const auto [Skin, Shape] = ComponentsOf(Body);
		const FMmoPlaceholder* Look = Visuals->PlaceholderOf(Kind);
		MmoCharacterLook::ShowPlaceholder(*Skin, *Shape, Look && !bLoading ? Look->Mesh.Get() : nullptr, Visuals->PlaceholderMaterial, Look ? Look->Color : FLinearColor::White,
			Look ? Look->Scale : FVector(0.6, 0.6, 1.8));
	};
	// 움직이지 않는 개체(채집물, 바닥 아이템)는 스태틱 메시 하나다.
	if (Row && !Row->Prop.IsNull())
	{
		if (UStaticMesh* Prop = Row->Prop.Get())
		{
			MmoCharacterLook::ApplyProp(*Mesh, *Placeholder, Prop, Row->Scale);
			return;
		}
		Stand(Actor, true);
		const TWeakObjectPtr<AActor> Requested(&Actor);
		LoadLook(*Row, FStreamableDelegate::CreateWeakLambda(this, [this, Id, Requested, Row, Stand]()
		{
			AActor* Current = FindActor(Id);
			if (!Requested.IsValid() || Current != Requested.Get())
			{
				return;
			}
			if (!Row->Prop.Get())
			{
				Stand(*Current, false);
				return;
			}
			const auto [LoadedMesh, LoadedPlaceholder] = ComponentsOf(*Current);
			MmoCharacterLook::ApplyProp(*LoadedMesh, *LoadedPlaceholder, Row->Prop.Get(), Row->Scale);
		}));
		return;
	}
	// 피격 동작이 없는 모델도 있다(슬라임, 해골. 91).
	if (Row && Row->Mesh.Get() && Row->Animation.Get() && Row->Attack.Get() && (Row->Hit.IsNull() || Row->Hit.Get()) && Row->Death.Get())
	{
		if (!LookLoads.Contains(Row))
		{
			// 지금은 남이 불러 둔 에셋이라 잡아 두지 않으면 동작이 도중에 지워질 수 있다.
			LoadLook(*Row, {});
		}
		MmoCharacterLook::Apply(*Mesh, *Placeholder, Row->Mesh.Get(), Row->Animation.Get(), Row->Scale);
		Cues().WarmBody(Row->Mesh.Get());
		Views.FindChecked(Id).Look = Row;
		ShowDeadIfDead(Id, *Mesh, *Placeholder, Row);
		return;
	}

	Stand(Actor, Row != nullptr);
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
		FStreamableDelegate::CreateWeakLambda(this, [this, Id, Requested, Row, Started, Stand]()
		{
			// 그동안 개체가 나갔거나 다시 들어와 다른 액터가 되었으면 버린다(새 액터는 자기 요청을 따로 했다).
			AActor* Current = FindActor(Id);
			if (!Requested.IsValid() || Current != Requested.Get())
			{
				return;
			}
			if (!Row->Mesh.Get() || !Row->Animation.Get())
			{
				Stand(*Current, false);
				return;
			}

			const auto [LoadedMesh, LoadedPlaceholder] = ComponentsOf(*Current);
			MmoCharacterLook::Apply(*LoadedMesh, *LoadedPlaceholder, Row->Mesh.Get(), Row->Animation.Get(), Row->Scale);
			Cues().WarmBody(Row->Mesh.Get());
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
		if (AMmoEntityActor* Other = Cast<AMmoEntityActor>(Mesh.GetOwner()))
		{
			Other->SetPickable(false);
		}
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
