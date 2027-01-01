#include "Game/MmoCueSubsystem.h"

#include "Components/AudioComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Game/MmoCharacter.h"
#include "Game/MmoCoordinates.h"
#include "Game/MmoEntitySubsystem.h"
#include "Game/MmoFxActor.h"
#include "Game/MmoEntityVisuals.h"
#include "Game/MmoTerrain.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "HAL/PlatformTime.h"
#include "Net/MmoConnection.h"
#include "Kismet/GameplayStatics.h"
#include "Net/MmoSession.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundConcurrency.h"
#include "Sound/SoundMix.h"

namespace
{
	/** 이펙트 표가 흙먼지와 흙 파편에 쓰는 색(MmoPlayerVfxCues.inl의 Dust). 이 빛깔인 겹만 맵의 땅 색으로 바꾼다. */
	const FLinearColor EarthDust(.62f, .5f, .36f);

	bool IsEarth(const FLinearColor& Color)
	{
		const float Share = Color.R / EarthDust.R;
		return Share > 0.f && FMath::IsNearlyEqual(Color.G, EarthDust.G * Share, .001f) && FMath::IsNearlyEqual(Color.B, EarthDust.B * Share, .001f);
	}

	/** 연출 표에 없지만 처음 보일 때 셰이더가 필요한 것: 전리품과 보스의 빛(AMmoEntityActor), 범위 예고와 대상 표시(UMmoEntitySubsystem). */
	const TPair<const TCHAR*, const TCHAR*> Fixtures[] = {
		{ TEXT("/Game/Effects/SM_VfxDots.SM_VfxDots"), TEXT("/Game/Effects/M_VfxLoot.M_VfxLoot") },
		{ TEXT("/Game/Effects/SM_VfxStrands.SM_VfxStrands"), TEXT("/Game/Effects/M_VfxMenace.M_VfxMenace") },
		{ TEXT("/Game/Effects/SM_VfxDots.SM_VfxDots"), TEXT("/Game/Effects/M_VfxMenaceEmber.M_VfxMenaceEmber") },
		{ TEXT("/Engine/BasicShapes/Plane.Plane"), TEXT("/Game/Effects/M_WarningBoundary.M_WarningBoundary") },
		{ TEXT("/Engine/BasicShapes/Plane.Plane"), TEXT("/Game/Effects/M_WarningProgress.M_WarningProgress") },
		{ TEXT("/Engine/BasicShapes/Plane.Plane"), TEXT("/Game/Effects/M_TargetSigil.M_TargetSigil") },
	};

	/** 배경음을 바꿀 때 줄이고 키우는 시간(초). */
	constexpr float MusicFadeSeconds = 1.5f;
}

bool UMmoCueSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UMmoCueSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UMmoCueSubsystem, STATGROUP_Tickables);
}

UMaterialInterface* UMmoCueSubsystem::HitFlashMaterial()
{
	if (!Cues)
	{
		Cues = LoadObject<UMmoCues>(nullptr, UMmoCues::Path);
	}
	return Cues ? Cues->HitFlash.Get() : nullptr;
}

FLinearColor UMmoCueSubsystem::GlowOf(int32 Skill)
{
	// 맞는 효과에 빛이 없는 스킬(강화, 몸 둘레를 치는 스킬)은 쓰는 효과의 색을 쓴다.
	for (const EMmoCue Cue : { EMmoCue::SkillHit, EMmoCue::SkillCast })
	{
		const FMmoCueRow* Row = HitFlashMaterial() ? Cues->Find(Cue, 0, Skill) : nullptr;
		if (Row && Row->Key == Skill && Row->Light.Intensity > 0.f)
		{
			return Row->Hue();
		}
	}
	return FLinearColor::Transparent;
}

const FMmoCueRow* UMmoCueSubsystem::Row(EMmoCue Cue, int32 Kind, int32 Key)
{
	if (!Cues)
	{
		Cues = LoadObject<UMmoCues>(nullptr, UMmoCues::Path);
		if (!Cues)
		{
			return nullptr;
		}
	}
	// 선택 화면에서 HitFlashMaterial이 표만 먼저 읽었어도 첫 연출에 필요한 메시를 준비한다.
	if (Requested.IsEmpty())
	{
		// 104: 배경음 말고 모든 줄의 에셋을 미리 불러온다(처음 쓰는 스킬의 연출이 불러오는 동안 빠지지 않게. 이펙트 그림과 효과음뿐이라 작음).
		TArray<FSoftObjectPath> All;
		for (const FMmoCueRow& Each : Cues->Rows)
		{
			if (Each.Cue == EMmoCue::Music)
			{
				continue;
			}
			All.Add(Each.Effect.ToSoftObjectPath());
			All.Add(Each.Sound.ToSoftObjectPath());
			for (const FMmoFxLayer& Layer : Each.Layers)
			{
				All.Add(Layer.Mesh.ToSoftObjectPath());
				All.Add(Layer.Material.ToSoftObjectPath());
			}
		}
		for (const auto& [Mesh, Material] : Fixtures)
		{
			All.Add(FSoftObjectPath(Mesh));
			All.Add(FSoftObjectPath(Material));
		}
		All.RemoveAll([this](const FSoftObjectPath& Path) { return Path.IsNull() || Requested.Contains(Path); });
		Requested.Append(All);
		Loads.Add(Streamable.RequestAsyncLoad(All, FStreamableDelegate::CreateUObject(this, &UMmoCueSubsystem::Warm)));
	}
	const FMmoCueRow* Found = Cues->Find(Cue, Kind, Key);
	if (!Found)
	{
		return nullptr;
	}
	TArray<FSoftObjectPath> Missing;
	TArray<FSoftObjectPath> Paths = { Found->Effect.ToSoftObjectPath(), Found->Sound.ToSoftObjectPath() };
	for (const FMmoFxLayer& Layer : Found->Layers)
	{
		Paths.Add(Layer.Mesh.ToSoftObjectPath());
		Paths.Add(Layer.Material.ToSoftObjectPath());
	}
	for (const FSoftObjectPath& Path : Paths)
	{
		if (!Path.IsNull() && !Path.ResolveObject() && !Requested.Contains(Path))
		{
			Requested.Add(Path);
			Missing.Add(Path);
		}
	}
	if (!Missing.IsEmpty())
	{
		Loads.Add(Streamable.RequestAsyncLoad(Missing));
	}
	return Found;
}

void UMmoCueSubsystem::Warm()
{
	TSet<TPair<UStaticMesh*, UMaterialInterface*>> Pairs;
	for (const FMmoCueRow& Entry : Cues->Rows)
	{
		for (const FMmoFxLayer& Layer : Entry.Layers)
		{
			Pairs.Add({ Layer.Mesh.Get(), Layer.Material.Get() });
		}
	}
	for (const auto& [Mesh, Material] : Fixtures)
	{
		Pairs.Add({ FindObject<UStaticMesh>(nullptr, Mesh), FindObject<UMaterialInterface>(nullptr, Material) });
	}
	// 화살은 연출 겹을 거치지 않고 메시의 재질을 직접 사용한다.
	if (const auto* Looks = FindObject<UMmoEntityVisuals>(nullptr, UMmoEntityVisuals::Path))
	{
		for (const FMmoEntityVisual& Look : Looks->Rows)
		{
			Pairs.Add({ Look.ArrowTrail.Get(), Look.ArrowTrail ? Look.ArrowTrail->GetMaterial(0) : nullptr });
		}
	}
	for (const auto& [Mesh, Material] : Pairs)
	{
		if (!Mesh || !Material)
		{
			continue;
		}
#if WITH_EDITOR
		// -game에서는 첫 표시 때에야 개별 셰이더를 컴파일하므로 그것을 앞당긴다. 에디터 월드는 그대로 둔다.
		if (!GIsEditor)
		{
			Material->CacheShaders();
		}
#else
		// 그릴 때(AMmoFxActor::Start)와 설정이 같아야 같은 셰이더가 준비된다.
		UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCastShadow(false);
		Part->SetReceivesDecals(false);
		Part->SetMaterial(0, Material);
		Part->SetStaticMesh(Mesh);
		Warming.Add(Part);
#endif
	}
	UE_LOG(LogMmoNet, Log, TEXT("Warming %d effect surfaces"), Pairs.Num());
}

void UMmoCueSubsystem::WarmBody(USkeletalMesh* Body)
{
#if !WITH_EDITOR
	if (!Body || WarmBodies.Contains(Body))
	{
		return;
	}
	WarmBodies.Add(Body);
	const auto Load = [](const TCHAR* Path) { return LoadObject<UMaterialInterface>(nullptr, Path); };
	for (UMaterialInterface* Overlay : { HitFlashMaterial(), Load(TEXT("/Game/Effects/M_OccludedPlayer.M_OccludedPlayer")), Load(TEXT("/Game/Effects/M_WeaponAura.M_WeaponAura")), Load(TEXT("/Game/Effects/M_TargetOutline.M_TargetOutline")) })
	{
		if (Overlay)
		{
			USkeletalMeshComponent* Part = NewObject<USkeletalMeshComponent>(this);
			Part->SetSkeletalMeshAsset(Body);
			Part->SetOverlayMaterial(Overlay);
			Warming.Add(Part);
		}
	}
#endif
}

bool UMmoCueSubsystem::Ready()
{
	Warming.RemoveAll([](const UPrimitiveComponent* Part) { return !Part || !Part->IsPSOPrecaching(); });
	return Warming.IsEmpty() && !Loads.ContainsByPredicate([](const TSharedPtr<FStreamableHandle>& Load) { return Load && Load->IsLoadingInProgress(); });
}

USoundConcurrency* UMmoCueSubsystem::ConcurrencyFor(USoundBase* Sound)
{
	TObjectPtr<USoundConcurrency>& Concurrency = Concurrencies.FindOrAdd(Sound);
	if (!Concurrency)
	{
		Concurrency = NewObject<USoundConcurrency>(this);
		Concurrency->Concurrency.MaxCount = MaxSameSound;
		Concurrency->Concurrency.ResolutionRule = EMaxConcurrentResolutionRule::StopOldest;
	}
	return Concurrency;
}

int32 UMmoCueSubsystem::ActiveEffects()
{
	Active.RemoveAll([](const UNiagaraComponent* Effect) { return !IsValid(Effect) || !Effect->IsActive(); });
	Shapes.RemoveAll([](const TWeakObjectPtr<AMmoFxActor>& Shape) { return !Shape.IsValid(); });
	return Active.Num() + Shapes.Num();
}

void UMmoCueSubsystem::PlaySound(EMmoCue Cue, int32 Kind, int32 Key, const FVector& Location)
{
	const FMmoCueRow* Found = Row(Cue, Kind, Key);
	if (USoundBase* Sound = Found ? Found->Sound.Get() : nullptr)
	{
		// 같은 소리가 기계처럼 되풀이되어 들리지 않게 높낮이를 조금씩 바꾼다.
		const float Pitch = Cue == EMmoCue::Hit || Cue == EMmoCue::Critical || Cue == EMmoCue::Death || Cue == EMmoCue::Work ? FMath::FRandRange(.94f, 1.06f) : 1.f;
		UGameplayStatics::PlaySoundAtLocation(GetWorld(), Sound, Location, FRotator::ZeroRotator, 1.0f, Pitch, 0.0f, nullptr, ConcurrencyFor(Sound));
	}
}

FLinearColor UMmoCueSubsystem::GroundDust(const FVector& Location) const
{
	const UMmoSession* Session = GetWorld()->GetGameInstance() ? GetWorld()->GetGameInstance()->GetSubsystem<UMmoSession>() : nullptr;
	const MmoWorld::FFieldMap* Field = Session ? Session->Field() : nullptr;
	const uint32 Zone = Field ? Field->ZoneAt(MmoCoordinates::ToX(Location), MmoCoordinates::ToZ(Location)) : 0;
	if (Zone == 0)
	{
		return FLinearColor::Transparent;
	}
	for (const portfolio::mmo::data::ZonesRow& Row : Session->Data().Zones.rows())
	{
		if (Row.id() == Zone)
		{
			// 물보라, 늪물, 눈, 모래, 화산재. 나머지 맵의 땅은 흙이라 표의 색 그대로다.
			return Row.name_key() == "zone.battle04" ? FLinearColor(1.7f, 2.2f, 2.4f)
				: Row.name_key() == "zone.battle06" ? FLinearColor(.50f, .38f, .74f)
				: Row.name_key() == "zone.battle07" ? FLinearColor(.86f, .95f, 1.08f)
				: Row.name_key() == "zone.battle08" ? FLinearColor(1.02f, .76f, .45f)
				: Row.name_key() == "zone.battle09" ? FLinearColor(.24f, .20f, .19f) : FLinearColor::Transparent;
		}
	}
	return FLinearColor::Transparent;
}

AMmoFxActor* UMmoCueSubsystem::Play(EMmoCue Cue, int32 Kind, int32 Key, const FVector& Location, const FRotator& Facing, float Hold, const FLinearColor& Hue)
{
	const FMmoCueRow* Found = Row(Cue, Kind, Key);
	if (!Found)
	{
		return nullptr;
	}
	if (UNiagaraSystem* System = Found->Effect.Get(); System && ActiveEffects() < MaxActiveEffects)
	{
		Active.Add(UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), System, Location, FRotator::ZeroRotator, FVector::OneVector, true, true, ENCPoolMethod::AutoRelease));
	}
	USoundBase* Sound = Found->Sound.Get();
	// 시전의 소리는 시전이 끊기면 함께 멎어야 하므로 아래에서 모양에 붙인다.
	// 도중에 끊기는 일의 소리는 겹에 붙여 함께 멈춘다.
	const bool bBreaks = Cue == EMmoCue::SkillCharge || Cue == EMmoCue::Recall;
	if (!bBreaks)
	{
		PlaySound(Cue, Kind, Key, Location);
	}
	if (AMmoCharacter* Self = Found->Shake > 0.0f ? Cast<AMmoCharacter>(UGameplayStatics::GetPlayerPawn(this, 0)) : nullptr;
		Self && FVector::DistSquared2D(Self->GetActorLocation(), Location) < FMath::Square(ShakeRange))
	{
		Self->Shake(Found->Shake);
		// 한 박자 뒤에 터지는 연출(분노의 포효)은 시작할 때 번쩍이면 원인보다 먼저 보인다.
		if (Found->Shake >= FlashShake && Found->Light.Delay <= 0.f)
		{
			Self->Flash(Found->Light.Color, 1.f - static_cast<float>(FVector::Dist2D(Self->GetActorLocation(), Location)) / 1000.f);
		}
		Self->Gust(Location, Found->Light.Radius * 45., Found->Light.Delay);
	}
	if (Found->Layers.IsEmpty() || ActiveEffects() >= MaxActiveEffects)
	{
		return nullptr;
	}
	AMmoFxActor* Shape = GetWorld()->SpawnActor<AMmoFxActor>(Location, FRotator(0.0, Facing.Yaw, 0.0));
	if (!Shape)
	{
		return nullptr;
	}
	const FLinearColor Ground = GroundDust(Location);
	if (Hue.A > 0.f || Ground.A > 0.f)
	{
		TArray<FMmoFxLayer> Layers = Found->Layers;
		FMmoFxLight Light = Found->Light;
		// 물에서는 흙먼지가 일지 않는다. 물보라 빛으로 칠하면 솜구름이 되므로 튀는 물방울만 남긴다.
		if (Ground.B > 2.f)
		{
			Layers.RemoveAll([](const FMmoFxLayer& Layer) { return IsEarth(Layer.Color) && Layer.Material.GetAssetName() == TEXT("M_VfxDust"); });
			// 물 위에는 갈라지거나 그을린 땅도, 고인 피도 남지 않는다. 여울은 물이 바닥 높이에 고이고 모래톱은 그보다 높다.
			if (AMmoTerrain::GroundZ(Location.X, Location.Y) < 10.)
			{
				static const TSet<FString> Marks = { TEXT("M_VfxRupture"), TEXT("M_VfxCrater"), TEXT("M_VfxScorch"), TEXT("M_VfxSplatter"), TEXT("M_VfxPool") };
				Layers.RemoveAll([](const FMmoFxLayer& Layer) { return Marks.Contains(Layer.Material.GetAssetName()); });
			}
		}
		for (FMmoFxLayer& Layer : Layers)
		{
			if (Hue.A > 0.f)
			{
				// 밝기는 겹마다 그대로 두고 빛깔만 스킬의 것으로 바꾼다.
				Layer.Color = Hue * Layer.Color.GetMax();
			}
			else if (IsEarth(Layer.Color))
			{
				Layer.Color = Ground * (Layer.Color.R / EarthDust.R);
			}
		}
		if (Hue.A > 0.f)
		{
			Light.Color = Hue * Light.Color.GetMax();
		}
		Shape->Start(Layers, Hold, Light, Cue == EMmoCue::SkillApproach);
	}
	else
	{
		Shape->Start(Found->Layers, Hold, Found->Light, Cue == EMmoCue::SkillApproach);
	}
	if (!IsValid(Shape))
	{
		// 겹의 에셋을 아직 불러오지 않아 그릴 것이 없었다.
		return nullptr;
	}
	Shapes.Add(Shape);
	if (Sound && bBreaks)
	{
		UGameplayStatics::SpawnSoundAttached(Sound, Shape->GetRootComponent(), NAME_None, FVector::ZeroVector, EAttachLocation::KeepRelativeOffset, true,
			1.f, 1.f, 0.f, nullptr, ConcurrencyFor(Sound));
	}
	return Shape;
}

AMmoFxActor* UMmoCueSubsystem::StartProjectile(int32 Kind, int32 Key, const FMmoEntityVisual* Look, const FVector& Location, int32 Skill)
{
	if (ActiveEffects() >= MaxActiveEffects)
	{
		return nullptr;
	}
	const bool bArrow = Look && Look->Arrow && Look->ArrowTrail;
	const FMmoFxLayer* Bolt = nullptr;
	if (!bArrow)
	{
		// 스킬에 제 탄이 있으면(마력탄) 그것을, 없으면 시전자의 탄을 쓴다.
		const FMmoCueRow* Own = Skill ? Row(EMmoCue::Projectile, 0, Skill) : nullptr;
		const FMmoCueRow* Shot = Own && Own->Key == Skill ? Own : Row(EMmoCue::Projectile, Kind, Key);
		if (!Shot || Shot->Layers.IsEmpty() || !Shot->Layers[0].Mesh.IsValid() || !Shot->Layers[0].Material.IsValid())
		{
			return nullptr;
		}
		Bolt = &Shot->Layers[0];
	}
	AMmoFxActor* Shape = GetWorld()->SpawnActor<AMmoFxActor>(Location, FRotator::ZeroRotator);
	if (Shape)
	{
		if (bArrow)
		{
			// 표의 기본 줄(몬스터의 탄)로 물러나지 않게 정확히 맞는 줄만 쓴다.
			const FMmoCueRow* Aura = Row(EMmoCue::Projectile, Kind, Key);
			const bool bOwn = Aura && Aura->Kind == Kind && Aura->Key == Key && !Aura->Layers.IsEmpty();
			FMmoFxLayer Glow = bOwn ? Aura->Layers[0] : FMmoFxLayer();
			const FLinearColor Hue = Skill ? GlowOf(Skill) : FLinearColor::Transparent;
			if (Hue.A > 0.f)
			{
				Glow.Color = Hue * Glow.Color.GetMax();
			}
			Shape->StartArrow(Look->Arrow, Look->ArrowTrail, bOwn ? &Glow : nullptr, Hue);
		}
		else
		{
			Shape->StartBolt(*Bolt);
		}
		Shapes.Add(Shape);
		const FMmoCueRow* Shot = Row(EMmoCue::Projectile, Kind, Key);
		if (USoundBase* Release = Shot ? Shot->Sound.Get() : nullptr)
		{
			UGameplayStatics::PlaySoundAtLocation(GetWorld(), Release, Location, FRotator::ZeroRotator, 1.f, FMath::FRandRange(.95f, 1.05f), 0.f, nullptr, ConcurrencyFor(Release));
		}
	}
	return Shape;
}

void UMmoCueSubsystem::PlayUi(EMmoCue Cue)
{
	const FMmoCueRow* Found = Row(Cue, 0, 0);
	if (USoundBase* Sound = Found ? Found->Sound.Get() : nullptr)
	{
		UGameplayStatics::PlaySound2D(GetWorld(), Sound, 1.0f, 1.0f, 0.0f, ConcurrencyFor(Sound));
	}
}

void UMmoCueSubsystem::SetVolume(EMmoSoundGroup Group, float Volume)
{
	if (!Cues && !Row(EMmoCue::UiClick, 0, 0))
	{
		return;
	}
	USoundClass* Class = Group == EMmoSoundGroup::Music ? Cues->MusicClass : Cues->EffectsClass;
	if (!Class)
	{
		return;
	}
	if (!Mix)
	{
		Mix = NewObject<USoundMix>(this);
		UGameplayStatics::PushSoundMixModifier(this, Mix);
	}
	UGameplayStatics::SetSoundMixClassOverride(this, Mix, Class, FMath::Clamp(Volume, 0.0f, 1.0f), 1.0f, 0.0f, true);
}

int32 UMmoCueSubsystem::MyZoneKind() const
{
	const UMmoSession* Session = GetWorld()->GetGameInstance()->GetSubsystem<UMmoSession>();
	const UMmoEntitySubsystem* Entities = GetWorld()->GetSubsystem<UMmoEntitySubsystem>();
	const AActor* Self = Entities && Session ? Entities->FindActor(Session->World().SelfId()) : nullptr;
	const MmoWorld::FFieldMap* Field = Session ? Session->Field() : nullptr;
	if (!Self || !Field || Session->World().SelfId() == 0)
	{
		return 0;
	}
	const FVector Location = Self->GetActorLocation();
	const uint32 Zone = Field->ZoneAt(MmoCoordinates::ToX(Location), MmoCoordinates::ToZ(Location));
	for (const portfolio::mmo::data::ZonesRow& Row : Session->Data().Zones.rows())
	{
		if (Row.id() == Zone)
		{
			return static_cast<int32>(Row.kind());
		}
	}
	return 0;
}

void UMmoCueSubsystem::Tick(float DeltaTime)
{
	if (const double Now = FPlatformTime::Seconds(); Now >= NextLog)
	{
		NextLog = Now + LogSeconds;
		UE_LOG(LogMmoNet, Display, TEXT("Cues: %d active effects (limit %d)"), ActiveEffects(), MaxActiveEffects);
	}

	const int32 Kind = MyZoneKind();
	if (Kind == MusicZoneKind)
	{
		return;
	}
	USoundBase* Sound = nullptr;
	if (Kind != 0)
	{
		const FMmoCueRow* Found = Row(EMmoCue::Music, 0, Kind);
		if (Found && !Found->Sound.IsNull() && !Found->Sound.Get())
		{
			// 불러오는 중이면 다음 틱에 다시 본다.
			return;
		}
		Sound = Found ? Found->Sound.Get() : nullptr;
	}
	if (Music)
	{
		Music->FadeOut(MusicFadeSeconds, 0.0f);
		Music = nullptr;
	}
	MusicZoneKind = Kind;
	UE_LOG(LogMmoNet, Display, TEXT("Music: zone kind %d, %s"), Kind, Sound ? *Sound->GetName() : TEXT("none"));
	if (Sound)
	{
		Music = UGameplayStatics::SpawnSound2D(GetWorld(), Sound, 1.0f, 1.0f, 0.0f, nullptr, false, true);
		if (Music)
		{
			Music->FadeIn(MusicFadeSeconds);
		}
	}
}
