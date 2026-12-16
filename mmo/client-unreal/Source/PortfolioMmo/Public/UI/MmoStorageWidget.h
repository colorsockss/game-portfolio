#pragma once

#include "CoreMinimal.h"
#include "UI/MmoScreenWidget.h"

#include "MmoStorageWidget.generated.h"

class UMmoButtonWidget;
class UTileView;

/**
 * 창고 창(WBP_Storage의 기반, 75). 창고 NPC에게 말해 서버가 Storage를 보내면 열린다. 창고 칸(UMmoStorageViewModel)과 내 가방 칸
 * (UMmoInventoryViewModel. 가방 창과 같은 칸)을 나란히 32의 아이템 칸으로 보이고, 창고 칸을 누르면 찾고 가방 칸을 누르면 맡긴다.
 */
UCLASS(Abstract)
class UMmoStorageWidget : public UMmoScreenWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;

private:
	void HandleClicked(UObject* Item, bool bWithdraw);

	UFUNCTION()
	void HandleCloseClicked();

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTileView> StorageGrid;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTileView> BagGrid;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMmoButtonWidget> CloseButton;
};
