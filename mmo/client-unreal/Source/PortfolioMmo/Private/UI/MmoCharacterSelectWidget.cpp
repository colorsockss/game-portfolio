#include "UI/MmoCharacterSelectWidget.h"
#include "Screen/MmoScreens.h"

#include "Components/TextBlock.h"
#include "UI/MmoButtonWidget.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Net/MmoSession.h"
#include "UiScreenManager.h"
#include "UI/ViewModels/MmoFrontViewModels.h"
#include "Animation/AnimSequence.h"
#include "Animation/SkeletalMeshActor.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/Image.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Game/MmoAnimInstance.h"
#include "Game/MmoCharacterLook.h"
#include "Game/MmoCueSubsystem.h"
#include "Game/MmoEntityVisuals.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"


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
	if (!Controller || !PreviewCamera.IsValid() || !Preview.IsValid())
	{
		return false;
	}
	if (Controller->GetViewTarget() != PreviewCamera.Get())
	{
		Controller->SetViewTarget(PreviewCamera.Get());
		return false;
	}
	// 에디터에서 첫 셰이더를 컴파일하는 동안 기본 체크무늬가 드러나지 않게 한다.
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
	if (Preview.IsValid())
	{
		Preview->Destroy();
	}
	Preview.Reset();
	PreviewWeapon = nullptr;
	EmptyGallery->SetVisibility(ESlateVisibility::HitTestInvisible);
	const UMmoEntityVisuals* Visuals = CharacterClass != 0 ? LoadObject<UMmoEntityVisuals>(nullptr, UMmoEntityVisuals::Path) : nullptr;
	const FMmoEntityVisual* Row = Visuals ? Visuals->Find(UMmoEntityVisuals::PlayerKind(), static_cast<int32>(CharacterClass)) : nullptr;
	APlayerController* Controller = GetOwningPlayer();
	if (!Row || !Controller)
	{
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
		PreviewCamera = GetWorld()->SpawnActor<ACameraActor>(Stage + FVector(-320.0, 82.0, 103.0), FRotator(-4.0, 0.0, 0.0), Spawn);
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

		// 회랑의 노을 쪽은 따뜻하게, 반대편은 차가운 반사광으로 윤곽을 밝힌다.
		const auto Illuminate = [&](FVector Offset, FLinearColor Color, float Power, float Radius)
		{
			UPointLightComponent* Light = NewObject<UPointLightComponent>(PreviewCamera.Get());
			Light->SetMobility(EComponentMobility::Movable);
			Light->SetIntensityUnits(ELightUnits::Candelas);
			Light->SetIntensity(Power);
			Light->SetLightColor(Color);
			Light->SetSourceRadius(Radius);
			Light->SetAttenuationRadius(465.f);
			Light->SetCastShadows(false);
			Light->SetupAttachment(Camera);
			Light->RegisterComponent();
			Light->SetWorldLocation(Stage + Offset);
		};
		Illuminate(FVector(-168., 85., 196.), FLinearColor(1.f, .83f, .66f), 93.f, 65.f);
		Illuminate(FVector(74., -100., 176.), FLinearColor(1.f, .41f, .14f), 155.f, 48.f);
		Illuminate(FVector(66., 143., 127.), FLinearColor(.33f, .57f, 1.f), 97.f, 55.f);
	}
	EmptyGallery->SetVisibility(ESlateVisibility::Collapsed);
	Controller->SetViewTarget(PreviewCamera.Get());
	ASkeletalMeshActor* Actor = GetWorld()->SpawnActor<ASkeletalMeshActor>(Stage, FRotator(0.0, 65.0, 0.0), Spawn);
	USkeletalMeshComponent* Mesh = Actor->GetSkeletalMeshComponent();
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->SetSkeletalMesh(Row->Mesh.LoadSynchronous());
	Mesh->SetForcedLOD(1);
	// 새 직업을 고를 때만 색조와 회전이 바뀐다. 광원은 미리보기 액터와 함께 없어진다.
	const bool bMage = Row->Key == UMmoEntityVisuals::MageKey();
	const bool bArcher = Row->Key == UMmoEntityVisuals::ArcherKey();
	Actor->SetActorRotation(FRotator(0., bArcher ? 76. : bMage ? 72. : 65., 0.));
	UPointLightComponent* Accent = NewObject<UPointLightComponent>(Actor);
	Accent->SetupAttachment(Mesh);
	Accent->SetMobility(EComponentMobility::Movable);
	Accent->SetCastShadows(false);
	Accent->SetIntensityUnits(ELightUnits::Candelas);
	const FLinearColor Glow = bMage ? FLinearColor(.18f, .72f, 1.f) : bArcher ? FLinearColor(.23f, 1.f, .6f) : FLinearColor(1.f, .69f, .26f);
	Accent->SetLightColor(Glow);
	if (GalleryMaterial.IsValid())
	{
		GalleryMaterial->SetVectorParameterValue(TEXT("AuraColor"), Glow);
		GalleryMaterial->SetScalarParameterValue(TEXT("EnteredAt"), GetWorld()->GetTimeSeconds());
	}
	Accent->SetIntensity(36.f);
	Accent->SetSourceRadius(32.f);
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
	Accent->SetWorldLocation(Stage + FVector(38., bArcher ? -72. : 72., 149.));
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
#if WITH_EDITOR
	// 새로 가져온 장비가 첫 선택 때 회색 기본 재질로 보이지 않도록 단상의 재질만 준비한다.
	for (UMaterialInterface* Material : Mesh->GetMaterials())
	{
		if (Material && !Material->IsComplete())
		{
			Material->EnsureIsComplete();
		}
	}
#endif
}

void UMmoCharacterSelectWidget::Bind(UMmoCharacterSelectViewModel& Model)
{
	Model.RemoveAllFieldValueChangedDelegates(this);
	UI_BIND(Model, Status, StatusText, SetText);
	UI_BIND(Model, bEnterAllowed, StartButton, SetAllowed);
	UI_BIND(Model, bCreateAllowed, CreateButton, SetAllowed);
}

void UMmoCharacterSelectWidget::Bind(UMmoCharacterSlotViewModel& Model, int32 Index)
{
	Model.RemoveAllFieldValueChangedDelegates(this);
	UI_BIND(Model, Title, UiBind::Find<UMmoButtonWidget>(*this, *FString::Printf(TEXT("Slot%dButton"), Index)), SetRowTitle);
	UI_BIND(Model, Detail, UiBind::Find<UMmoButtonWidget>(*this, *FString::Printf(TEXT("Slot%dButton"), Index)), SetRowDetail);
	UI_BIND(Model, bAllowed, UiBind::Find<UMmoButtonWidget>(*this, *FString::Printf(TEXT("Slot%dButton"), Index)), SetAllowed);
	UI_BIND(Model, bSelected, UiBind::Find<UMmoButtonWidget>(*this, *FString::Printf(TEXT("Slot%dButton"), Index)), SetSelected);
}
