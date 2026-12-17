#include "UI/MmoStorageWidget.h"
#include "Screen/MmoScreens.h"

#include "Components/TileView.h"
#include "Engine/LocalPlayer.h"
#include "UI/MmoButtonWidget.h"
#include "UiScreenManager.h"
#include "UI/ViewModels/MmoInventoryViewModel.h"
#include "UI/ViewModels/MmoItemSlotViewModel.h"
#include "UI/ViewModels/MmoTradeViewModels.h"

void UMmoStorageWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	UUiScreenManager* Ui = GetOwningLocalPlayer()->GetSubsystem<UUiScreenManager>();
	StorageGrid->SetListItems(Ui->ViewModel<UMmoStorageViewModel>()->GetSlots());
	BagGrid->SetListItems(Ui->ViewModel<UMmoInventoryViewModel>()->GetSlots());
	StorageGrid->OnItemClicked().AddUObject(this, &UMmoStorageWidget::HandleClicked, true);
	BagGrid->OnItemClicked().AddUObject(this, &UMmoStorageWidget::HandleClicked, false);
	CloseButton->OnClicked().AddUObject(this, &UMmoStorageWidget::HandleCloseClicked);
}

void UMmoStorageWidget::NativeConstruct()
{
	Super::NativeConstruct();
	GetOwningLocalPlayer()->GetSubsystem<UUiScreenManager>()->ViewModel<UMmoStorageViewModel>()->Open();
}

void UMmoStorageWidget::HandleClicked(UObject* Item, bool bWithdraw)
{
	if (const UMmoItemSlotViewModel* Entry = Cast<UMmoItemSlotViewModel>(Item))
	{
		GetOwningLocalPlayer()->GetSubsystem<UUiScreenManager>()->ViewModel<UMmoStorageViewModel>()->Move(bWithdraw, static_cast<uint32>(Entry->SlotIndex));
	}
}

void UMmoStorageWidget::HandleCloseClicked()
{
	GetOwningLocalPlayer()->GetSubsystem<UUiScreenManager>()->Close(MmoScreen::EScreen::Storage);
}
