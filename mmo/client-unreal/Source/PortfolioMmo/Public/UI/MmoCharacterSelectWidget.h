#pragma once

#include "CoreMinimal.h"
#include "UI/MmoScreenWidget.h"
#include "FieldNotificationId.h"

#include "MmoCharacterSelectWidget.generated.h"

class UMmoCharacterSlotViewModel;

class AMmoStageCamera;
class UImage;
class ASkeletalMeshActor;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UMmoButtonWidget;
class UMmoCharacterSelectViewModel;
class UStaticMeshComponent;
class UTextBlock;

/**
 * 캐릭터 선택 화면(WBP_CharacterSelect의 기반). 계정의 캐릭터 4칸을 보이고, 칸을 골라 시작하거나 캐릭터 만들기를 연다.
 * 칸과 버튼, 상태 줄은 UMmoCharacterSelectViewModel의 바인딩이 채우고, 이 위젯은 고른 캐릭터의 미리 보기(월드의 액터와 카메라)만 세운다.
 */
UCLASS(Abstract)
class UMmoCharacterSelectWidget : public UMmoScreenWidget
{
	GENERATED_BODY()

public:
	/** 뷰모델의 필드를 이 화면의 위젯에 묶는다(MMO_BIND: 지금 값을 넣고, 필드가 알릴 때마다 세터가 불림). 다시 부르면 다시 묶는다. */
	void Bind(UMmoCharacterSelectViewModel& Model);
	void Bind(UMmoCharacterSlotViewModel& Model, int32 Index);

	/** 월드에서 돌아올 때 폰 해제로 풀린 미리 보기 시점을 복구한다. 빈 목록에는 미리 보기가 없다. */
	bool EnsurePreviewCamera() const;

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override;

private:
	/** 고른 캐릭터를 월드의 높은 곳에 세워 전용 카메라로 비춘다(34). 목록의 입은 무기(38)를 든다. 직업이 0이면 미리 보기를 치운다. */
	void ShowPreview(uint32 CharacterClass, uint32 WeaponItemId);

	/** 새로 세운 미리 보기가 그려질 준비가 됐으면 보이던 것과 바꾼다. 아니면 다음 프레임에 다시 본다. */
	void RevealPreview();

	/** 선택할 캐릭터가 없거나 미리 보기를 만들 수 없으면 빈 회랑을 보인다. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> EmptyGallery;

	TWeakObjectPtr<ASkeletalMeshActor> Preview;

	/** 새 미리 보기가 준비될 때까지 세워 두는 이전 캐릭터. */
	TWeakObjectPtr<ASkeletalMeshActor> Retired;
	bool bPreviewPending = false;
	double PreviewDeadline = 0.;

	/** 미리 보기를 비추는 카메라(필드 위 높은 곳. 월드에 들어가 폰을 받으면 시점이 폰으로 돌아감). */
	TWeakObjectPtr<AMmoStageCamera> PreviewCamera;
	TWeakObjectPtr<UMaterialInstanceDynamic> GalleryMaterial;

#if WITH_EDITOR
	TArray<TWeakObjectPtr<UMaterialInterface>> PendingMaterials;
#endif

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> PreviewWeapon;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> HiddenWeapon;

	uint32 PreviewClass = 0;
	uint32 PreviewWeaponItemId = 0;

	void HandlePreviewChanged(UObject* Object, UE::FieldNotification::FFieldId Field);

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UMmoButtonWidget> Slot0Button;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UMmoButtonWidget> Slot1Button;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UMmoButtonWidget> Slot2Button;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UMmoButtonWidget> Slot3Button;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UMmoButtonWidget> StartButton;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UMmoButtonWidget> CreateButton;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UTextBlock> StatusText;

	UPROPERTY()
	TObjectPtr<UMmoCharacterSelectViewModel> ViewModel;
};
