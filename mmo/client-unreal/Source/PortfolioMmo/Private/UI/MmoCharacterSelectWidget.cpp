#include "UI/MmoCharacterSelectWidget.h"
#include "Screen/MmoScreens.h"
#include "UI/MmoStage.h"
#include "UI/MmoFrontTrim.h"

#include "Components/TextBlock.h"
#include "UI/MmoButtonWidget.h"
#include "ContentStreaming.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Net/MmoSession.h"
#include "UI/MmoUiFlow.h"
#include "UiScreenManager.h"
#include "UI/ViewModels/MmoFrontViewModels.h"
#include "Animation/AnimSequence.h"
#include "Animation/SkeletalMeshActor.h"
#include "UI/MmoStageCamera.h"
#include "Camera/CameraComponent.h"
#include "Components/Image.h"
#include "Components/PointLightComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Game/MmoAnimInstance.h"
#include "Game/MmoCharacterLook.h"
#include "Game/MmoGameUserSettings.h"
#include "Game/MmoCueSubsystem.h"
#include "Game/MmoEntityVisuals.h"
#include "GameFramework/PlayerController.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "TextureCompiler.h"

namespace
{
	/** 직업의 후광 색. */
	FLinearColor GlowOf(int32 Key)
	{
		return Key == UMmoEntityVisuals::MageKey() ? FLinearColor(.18f, .72f, 1.f)
			: Key == UMmoEntityVisuals::ArcherKey() ? FLinearColor(.23f, 1.f, .6f) : FLinearColor(1.f, .69f, .26f);
	}
}

void UMmoCharacterSelectWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	UUiScreenManager* Ui = GetOwningLocalPlayer()->GetSubsystem<UUiScreenManager>();
	ViewModel = Ui->ViewModel<UMmoCharacterSelectViewModel>();
	Bind(*ViewModel);
	UMmoButtonWidget* const Buttons[] = { Slot0Button, Slot1Button, Slot2Button, Slot3Button };
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Buttons); ++Index)
	{
		Bind(*ViewModel->GetSlots()[Index], Index);
		Buttons[Index]->OnClicked().AddUObject(ViewModel.Get(), &UMmoCharacterSelectViewModel::Select, Index);
	}
	StartButton->OnClicked().AddUObject(ViewModel.Get(), &UMmoCharacterSelectViewModel::Enter);
	CreateButton->OnClicked().AddWeakLambda(Ui, [Ui] { Ui->Open(MmoScreen::EScreen::CharacterCreate); });
	// 고른 캐릭터(직업, 입은 무기)가 바뀌면 미리 보기를 다시 세운다.
	const auto Changed = INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateUObject(this, &UMmoCharacterSelectWidget::HandlePreviewChanged);
	ViewModel->AddFieldValueChangedDelegate(UMmoCharacterSelectViewModel::FFieldNotificationClassDescriptor::PreviewClass, Changed);
	ViewModel->AddFieldValueChangedDelegate(UMmoCharacterSelectViewModel::FFieldNotificationClassDescriptor::PreviewWeapon, Changed);
}

void UMmoCharacterSelectWidget::NativeConstruct()
{
	Super::NativeConstruct();
	ViewModel->Open();
	ShowPreview(ViewModel->GetPreviewClass(), ViewModel->GetPreviewWeapon());
}

void UMmoCharacterSelectWidget::HandlePreviewChanged(UObject* Object, UE::FieldNotification::FFieldId Field)
{
	// 화면은 닫혀도 남아 있으므로 보이는 동안만 세운다(닫힌 채 세우면 월드 안에서 미리 보기와 그 카메라가 다시 선다). 뜰 때는 NativeConstruct가 세운다.
	if (GetParent() != nullptr)
	{
		ShowPreview(ViewModel->GetPreviewClass(), ViewModel->GetPreviewWeapon());
	}
}

void UMmoCharacterSelectWidget::NativeDestruct()
{
	ShowPreview(0, 0);
	Super::NativeDestruct();
}

bool UMmoCharacterSelectWidget::EnsurePreviewCamera() const
{
	if (PreviewClass == 0 || !GalleryMaterial.IsValid())
	{
		return true;
	}
	APlayerController* Controller = GetOwningPlayer();
	if (!Controller || !PreviewCamera.IsValid() || !Preview.IsValid() || bPreviewPending)
	{
		return false;
	}
	if (Controller->GetViewTarget() != PreviewCamera.Get())
	{
		Controller->SetViewTarget(PreviewCamera.Get());
		return false;
	}
#if WITH_EDITOR
	for (const auto& Pending : PendingMaterials)
	{
		if (const UMaterialInterface* Surface = Pending.Get(); Surface && Surface->IsCompiling())
		{
			return false;
		}
	}
#endif
	return !GalleryMaterial->IsCompiling();
}

void UMmoCharacterSelectWidget::ShowPreview(uint32 CharacterClass, uint32 WeaponItemId)
{
	if (CharacterClass == PreviewClass && WeaponItemId == PreviewWeaponItemId && (CharacterClass == 0 || Preview.IsValid()))
	{
		return;
	}
	PreviewClass = CharacterClass;
	PreviewWeaponItemId = WeaponItemId;
	// 보이던 캐릭터는 새 캐릭터가 준비될 때까지 세워 둔다. 준비 중에 또 바꾸면 아직 보인 적 없는 것만 치운다.
	if (!bPreviewPending)
	{
		Retired = Preview;
	}
	else if (Preview.IsValid())
	{
		Preview->Destroy();
	}
	Preview.Reset();
	bPreviewPending = false;
	PreviewWeapon = nullptr;
#if WITH_EDITOR
	PendingMaterials.Reset();
#endif
	const UMmoEntityVisuals* Visuals = CharacterClass != 0 ? LoadObject<UMmoEntityVisuals>(nullptr, UMmoEntityVisuals::Path) : nullptr;
	const FMmoEntityVisual* Row = Visuals ? Visuals->Find(UMmoEntityVisuals::PlayerKind(), static_cast<int32>(CharacterClass)) : nullptr;
	APlayerController* Controller = GetOwningPlayer();
	if (!Row || !Controller)
	{
		EmptyGallery->SetVisibility(ESlateVisibility::HitTestInvisible);
		if (Retired.IsValid())
		{
			Retired->Destroy();
		}
		if (PreviewCamera.IsValid())
		{
			PreviewCamera->Destroy();
		}
		PreviewCamera.Reset();
		GalleryMaterial.Reset();
		return;
	}

	// 필드와 겹치지 않게 높이 200 m에 세우고, 세로 화각을 고정해 긴 화면에서도 단상 위에 선다.
	// +Y를 보는 메시를 왼쪽에 세우고 카메라 쪽으로 조금 돌린다.
	const FVector Stage(0.0, 0.0, 20000.0);
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (!PreviewCamera.IsValid())
	{
		PreviewCamera = GetWorld()->SpawnActor<AMmoStageCamera>(Stage + MmoStage::CameraOffset, FRotator(-4.0, 0.0, 0.0), Spawn);
		if (!PreviewCamera.IsValid())
		{
			return;
		}

		UCameraComponent* Camera = PreviewCamera->GetCameraComponent();
		Camera->SetConstraintAspectRatio(false);
		Camera->bOverrideAspectRatioAxisConstraint = true;
		Camera->SetAspectRatioAxisConstraint(AspectRatio_MaintainYFOV);
		Camera->SetFieldOfView(73.f);
		// 전투용 후처리가 밝은 갑옷의 무늬를 지우지 않도록 미리 보기에서만 밝기를 낮춘다.
		Camera->PostProcessSettings.bOverride_AutoExposureBias = true;
		Camera->PostProcessSettings.AutoExposureBias = -1.68f;
		Camera->PostProcessSettings.bOverride_BloomIntensity = true;
		Camera->PostProcessSettings.BloomIntensity = .41f;
		// 필드의 블룸은 이펙트만 번지게 문턱이 높다. 여기서는 갑옷과 불빛이 은은하게 번지게 둔다.
		Camera->PostProcessSettings.bOverride_BloomThreshold = true;
		Camera->PostProcessSettings.BloomThreshold = 1.06f;
		Camera->PostProcessSettings.bOverride_BloomSizeScale = true;
		Camera->PostProcessSettings.BloomSizeScale = 1.15f;
		Camera->PostProcessSettings.bOverride_MotionBlurAmount = true;
		Camera->PostProcessSettings.MotionBlurAmount = 0.f;
		UStaticMesh* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
		UMaterialInterface* Art = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/UI/Art/M_SelectionGallery.M_SelectionGallery"));
		if (!Plane || !Art)
		{
			PreviewCamera->Destroy();
			PreviewCamera.Reset();
			return;
		}
		UStaticMeshComponent* Gallery = NewObject<UStaticMeshComponent>(PreviewCamera.Get());
		Gallery->SetMobility(EComponentMobility::Movable);
		Gallery->SetStaticMesh(Plane);
		GalleryMaterial = UMaterialInstanceDynamic::Create(Art, Gallery);
		Gallery->SetMaterial(0, GalleryMaterial.Get());
		Gallery->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Gallery->SetCastShadow(false);
		Gallery->SetupAttachment(Camera);
		Gallery->SetRelativeLocationAndRotation(FVector(620., 0., 0.), FRotator(90., 0., 0.));
		Gallery->SetRelativeScale3D(FVector(24.));
		Gallery->RegisterComponent();

		// 왼쪽 회랑에서 들어오는 빛은 넓게, 성벽 쪽의 차가운 빛은 갑옷 옆선을 따라 세로로 길게 둔다.
		const bool bArea = GetWorld()->GetFeatureLevel() >= ERHIFeatureLevel::SM5;
		const auto Illuminate = [&](FVector Offset, FLinearColor Color, float Power, float Width, float Height)
		{
			ULocalLightComponent* Light;
			if (bArea)
			{
				URectLightComponent* Panel = NewObject<URectLightComponent>(PreviewCamera.Get());
				Panel->SetSourceWidth(Width);
				Panel->SetSourceHeight(Height);
				Light = Panel;
			}
			else
			{
				UPointLightComponent* Bulb = NewObject<UPointLightComponent>(PreviewCamera.Get());
				Bulb->SetSourceRadius(Width * .5f);
				Light = Bulb;
			}
			Light->SetMobility(EComponentMobility::Movable);
			Light->SetIntensityUnits(ELightUnits::Candelas);
			Light->SetIntensity(bArea ? Power : Power * 2.6f);
			Light->SetLightColor(Color);
			Light->SetAttenuationRadius(405.f);
			// 사각 조명도 프로젝트에서 끈 포인트 조명의 전방향 그림자를 사용한다. 발밑 그늘은 회랑에 구워 둔다.
			Light->SetCastShadows(false);
			Light->SetupAttachment(Camera);
			Light->RegisterComponent();
			Light->SetWorldLocationAndRotation(Stage + Offset, (FVector(0., 0., 126.) - Offset).Rotation());
		};
		Illuminate(FVector(-143., -64., 208.), FLinearColor(1.f, .884f, .775f), 23.f, 114.f, 94.f);
		Illuminate(FVector(98., -112., 182.), FLinearColor(1.f, .446f, .172f), 104.f, 42.f, 127.f);
		Illuminate(FVector(52., 136., 166.), FLinearColor(.48f, .658f, 1.f), 40.f, 47.f, 136.f);
	}
	Controller->SetViewTarget(PreviewCamera.Get());
	ASkeletalMeshActor* Actor = GetWorld()->SpawnActor<ASkeletalMeshActor>(Stage, MmoStage::Facing(Row->Key), Spawn);
	Actor->SetActorHiddenInGame(true);
	USkeletalMeshComponent* Mesh = Actor->GetSkeletalMeshComponent();
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->SetSkeletalMesh(Row->Mesh.LoadSynchronous());
	Mesh->SetForcedLOD(1);
	// 새 직업을 고를 때만 색조와 회전이 바뀐다. 광원은 미리보기 액터와 함께 없어진다.
	const bool bMage = Row->Key == UMmoEntityVisuals::MageKey();
	const bool bArcher = Row->Key == UMmoEntityVisuals::ArcherKey();
	if (bMage || bArcher)
	{
		Mesh->SetCustomPrimitiveDataFloat(MmoCharacterLook::BlinkStartIndex, GetWorld()->GetTimeSeconds() + (bMage ? 3.72f : 3.43f));
	}
	UPointLightComponent* Accent = NewObject<UPointLightComponent>(Actor);
	Accent->SetupAttachment(Mesh);
	Accent->SetMobility(EComponentMobility::Movable);
	Accent->SetCastShadows(false);
	Accent->SetIntensityUnits(ELightUnits::Candelas);
	Accent->SetLightColor(GlowOf(Row->Key));
	// 피부에 직업 색이 넓게 번지지 않도록 후광을 머리 뒤로 빼고 금속의 반사만 좁게 남긴다.
	Accent->SetIntensity(bMage ? 16.f : bArcher ? 21.f : 19.f);
	Accent->SetSourceRadius(23.f);
	Accent->SetAttenuationRadius(220.f);
	Accent->RegisterComponent();
	if (UAnimSequence* SelectionIdle = Row->SelectionIdle.LoadSynchronous())
	{
		Mesh->PlayAnimation(SelectionIdle, true);
	}
	else
	{
		Mesh->SetAnimationMode(EAnimationMode::AnimationBlueprint);
		Mesh->SetAnimInstanceClass(Row->Animation.LoadSynchronous());
	}
	Mesh->SetWorldScale3D(FVector(Row->Scale));
	Accent->SetWorldLocation(Stage + FVector(58., bArcher ? -72. : 72., 162.));
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Preview = Actor;

	UMmoCueSubsystem* Cues = GetWorld()->GetSubsystem<UMmoCueSubsystem>();
	if (!HiddenWeapon && Cues && Cues->HitFlashMaterial())
	{
		HiddenWeapon = UMaterialInstanceDynamic::Create(Cues->HitFlashMaterial(), this);
		HiddenWeapon->SetScalarParameterValue(TEXT("Flash"), 0.0f);
	}
	// 목록의 입은 무기(38)를 든다.
	MmoCharacterLook::ShowWeapon(*Mesh, PreviewWeapon, GetGameInstance()->GetSubsystem<UMmoSession>()->Data().Item(WeaponItemId), Visuals, HiddenWeapon);
	MmoCharacterLook::SetTextureScale(*Mesh, PreviewWeapon, UMmoGameUserSettings::Levels[UMmoGameUserSettings::Get().QualityLevel()].PlayerTextureScale);
#if WITH_EDITOR
	// 일반 인스턴스는 부모가 컴파일 중이어도 준비됐다고 답한다. 실제로 올린 본체와 장비의
	// 부모, 정적 변형만 확인한다. 전환 중이면 게임 스레드를 멈추지 않고 로딩 화면을 유지한다.
	const bool bLoading = GetOwningLocalPlayer()->GetSubsystem<UMmoUiFlow>()->IsLoading(MmoScreen::EScreen::CharacterSelect);
	const auto Prepare = [this, bLoading](UMaterialInterface* Surface)
	{
		if (Surface && !bLoading)
		{
			// 전환이 끝난 뒤 직접 슬롯이나 직업을 바꾸는 경우에는 가릴 화면이 없으므로 셰이더와 텍스처를 기다린다.
			TArray<UTexture*> Textures;
			Surface->GetUsedTextures(Textures);
			FTextureCompilingManager::Get().FinishCompilation(Textures);
			Surface->EnsureIsComplete();
			return;
		}
		if (!Surface || Surface->IsComplete() || PendingMaterials.Contains(Surface))
		{
			return;
		}
		if (!Surface->IsCompiling())
		{
			Surface->CacheShaders();
		}
		PendingMaterials.Add(Surface);
	};
	const auto PrepareMesh = [&Prepare](UMeshComponent& Component)
	{
		for (UMaterialInterface* Surface : Component.GetMaterials())
		{
			if (Surface)
			{
				Prepare(Surface->GetMaterial());
				Prepare(Surface);
			}
		}
	};
	if (GalleryMaterial.IsValid())
	{
		Prepare(GalleryMaterial->GetMaterial());
		Prepare(GalleryMaterial.Get());
	}
	PrepareMesh(*Mesh);
	if (PreviewWeapon && PreviewWeapon->IsVisible())
	{
		PrepareMesh(*PreviewWeapon);
	}
#endif
	// 가려 둔 동안에는 텍스처가 덜 올라오므로 잠깐 끝까지 올리게 한다.
	Mesh->PrestreamTextures(5.f, true);
	if (PreviewWeapon)
	{
		PreviewWeapon->PrestreamTextures(5.f, true);
	}
	PreviewDeadline = FPlatformTime::Seconds() + 3.;
	bPreviewPending = true;
	RevealPreview();
}

void UMmoCharacterSelectWidget::RevealPreview()
{
	// 패키지에서는 PSO가 준비되지 않은 메시가 그려지지 않고 텍스처는 흐린 것부터 올라온다. 다 될 때까지 이전 캐릭터나 빈 회랑을 그대로 보인다.
	bool bReady = Preview.IsValid() && PreviewCamera.IsValid();
	const auto Check = [&bReady](const UPrimitiveComponent* Part) { bReady &= !Part->IsPSOPrecaching(); };
	if (bReady)
	{
		Preview->ForEachComponent<UPrimitiveComponent>(false, Check);
		PreviewCamera->ForEachComponent<UPrimitiveComponent>(false, Check);
	}
	// 메모리가 모자라 텍스처가 다 올라오지 못하는 기기에서도 3초 뒤에는 보인다.
	if (!bReady || (FPlatformTime::Seconds() < PreviewDeadline && IStreamingManager::Get().StreamAllResources(.005f) > 0))
	{
		return;
	}
	bPreviewPending = false;
	if (Retired.IsValid())
	{
		Retired->Destroy();
	}
	const int32 Key = static_cast<int32>(PreviewClass);
	PreviewCamera->FrameHero(Key, GalleryMaterial.Get());
	if (GalleryMaterial.IsValid())
	{
		GalleryMaterial->SetVectorParameterValue(TEXT("AuraColor"), GlowOf(Key));
		GalleryMaterial->SetVectorParameterValue(TEXT("FootChannel"), MmoStage::Channel(Key));
		GalleryMaterial->SetScalarParameterValue(TEXT("EnteredAt"), GetWorld()->GetTimeSeconds());
	}
	// 자세는 한 번 그려진 뒤에야 갱신되므로, 첫 프레임에 기본 자세가 보이지 않게 지금 맞춘다.
	USkeletalMeshComponent* Mesh = Preview->GetSkeletalMeshComponent();
	Mesh->TickAnimation(0.f, false);
	Mesh->RefreshBoneTransforms();
	Preview->SetActorHiddenInGame(false);
}

void UMmoCharacterSelectWidget::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
	Super::NativeTick(Geometry, DeltaTime);
	if (bPreviewPending)
	{
		RevealPreview();
	}
	else if (Preview.IsValid())
	{
		// 이 프레임의 장면은 이미 그려졌으므로, 캐릭터를 드러낸 다음 프레임에 빈 회랑을 걷는다.
		EmptyGallery->SetVisibility(ESlateVisibility::Collapsed);
	}
}

void UMmoCharacterSelectWidget::Bind(UMmoCharacterSelectViewModel& Model)
{
	Model.RemoveAllFieldValueChangedDelegates(this);
	UI_BIND(Model, ListVisibility, UiBind::Find<UWidget>(*this, TEXT("Column")), SetVisibility);
	UI_BIND(Model, Status, StatusText, SetText);
	UI_BIND(Model, bEnterAllowed, StartButton, SetAllowed);
	UI_BIND(Model, bCreateAllowed, CreateButton, SetAllowed);
}

void UMmoCharacterSelectWidget::Bind(UMmoCharacterSlotViewModel& Model, int32 Index)
{
	Model.RemoveAllFieldValueChangedDelegates(this);
	UMmoFrontTrim* Badge = UiBind::Find<UMmoFrontTrim>(*this, *FString::Printf(TEXT("Badge%d"), Index));
	UI_BIND(Model, CharacterClass, Badge, SetCharacterClass);
	UI_BIND(Model, bSelected, Badge, SetPicked);
	UI_BIND(Model, Title, UiBind::Find<UMmoButtonWidget>(*this, *FString::Printf(TEXT("Slot%dButton"), Index)), SetRowTitle);
	UI_BIND(Model, Detail, UiBind::Find<UMmoButtonWidget>(*this, *FString::Printf(TEXT("Slot%dButton"), Index)), SetRowDetail);
	UI_BIND(Model, bAllowed, UiBind::Find<UMmoButtonWidget>(*this, *FString::Printf(TEXT("Slot%dButton"), Index)), SetAllowed);
	UI_BIND(Model, bSelected, UiBind::Find<UMmoButtonWidget>(*this, *FString::Printf(TEXT("Slot%dButton"), Index)), SetSelected);
}
