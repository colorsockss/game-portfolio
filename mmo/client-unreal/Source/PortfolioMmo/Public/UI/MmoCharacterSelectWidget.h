#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"

#include "MmoCharacterSelectWidget.generated.h"

class ACameraActor;
class UImage;
class ASkeletalMeshActor;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UMmoButtonWidget;
class UStaticMeshComponent;
class UTextBlock;
class UMmoSession;

namespace portfolio::mmo
{
	class Packet;
}

/**
 * 캐릭터 선택 화면(WBP_CharacterSelect의 기반). 계정의 캐릭터 4칸을 보이고, 칸을 골라 시작하거나 캐릭터 만들기를 연다.
 * 목록은 세션이 가진 마지막 CharacterList이고, 바뀌면 다시 그린다.
 */
UCLASS(Abstract)
class UMmoCharacterSelectWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** 월드에서 돌아올 때 폰 해제로 풀린 미리 보기 시점을 복구한다. 빈 목록에는 미리 보기가 없다. */
	bool EnsurePreviewCamera() const;

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

private:
	/** 고른 캐릭터를 월드의 높은 곳에 세워 전용 카메라로 비춘다(34). 목록의 입은 무기(38)를 든다. 직업이 0이면 미리 보기를 치운다. */
	void ShowPreview(uint32 CharacterClass, uint32 WeaponItemId);

	/** 선택할 캐릭터가 없거나 미리 보기를 만들 수 없으면 빈 회랑을 보인다. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> EmptyGallery;

	TWeakObjectPtr<ASkeletalMeshActor> Preview;

	/** 미리 보기를 비추는 카메라(필드 위 높은 곳. 월드에 들어가 폰을 받으면 시점이 폰으로 돌아감). */
	TWeakObjectPtr<ACameraActor> PreviewCamera;
	TWeakObjectPtr<UMaterialInterface> GalleryMaterial;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> PreviewWeapon;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> HiddenWeapon;

	uint32 PreviewClass = 0;
	uint32 PreviewWeaponItemId = 0;

	UFUNCTION()
	void HandleSlot0Clicked();

	UFUNCTION()
	void HandleSlot1Clicked();

	UFUNCTION()
	void HandleSlot2Clicked();

	UFUNCTION()
	void HandleSlot3Clicked();

	UFUNCTION()
	void HandleStartClicked();

	UFUNCTION()
	void HandleCreateClicked();

	void HandlePacket(const portfolio::mmo::Packet& Packet);
	void Select(int32 Index);
	/** 칸과 버튼을 세션의 목록과 고른 칸에 맞춘다. */
	void Refresh();
	/** 명령줄에 -MmoEnter가 있으면 처음 한 번 첫 캐릭터로 들어간다(개발용. -MmoLogin과 함께 써서 클릭 없이 월드까지 간다). */
	void EnterFromCommandLine();
	UMmoSession& Session() const;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMmoButtonWidget> Slot0Button;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMmoButtonWidget> Slot1Button;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMmoButtonWidget> Slot2Button;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMmoButtonWidget> Slot3Button;





	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMmoButtonWidget> StartButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMmoButtonWidget> CreateButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> StatusText;

	/** 고른 칸. 없으면 INDEX_NONE. */
	int32 Selected = INDEX_NONE;
	/** 마지막으로 그린 캐릭터 수. 목록이 늘었는지 본다. */
	int32 ShownCount = 0;
	/** EnterWorld를 보내고 답을 기다린다. */
	bool bEntering = false;
};
