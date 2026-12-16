#include "UI/MmoStorageWidget.h"

#include "Components/TileView.h"
#include "Engine/LocalPlayer.h"
#include "UI/MmoButtonWidget.h"
#include "UI/MmoUiManager.h"
#include "UI/ViewModels/MmoInventoryViewModel.h"
#include "UI/ViewModels/MmoItemSlotViewModel.h"
#include "UI/ViewModels/MmoTradeViewModels.h"

void UMmoStorageWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	UMmoUiManager* Ui = GetOwningLocalPlayer()->GetSubsystem<UMmoUiManager>();
	StorageGrid->SetListItems(Ui->ViewModel<UMmoStorageViewModel>()->GetSlots());
	BagGrid->SetListItems(Ui->ViewModel<UMmoInventoryViewModel>()->GetSlots());
	StorageGrid->OnItemClicked().AddUObject(this, &UMmoStorageWidget::HandleClicked, true);
	BagGrid->OnItemClicked().AddUObject(this, &UMmoStorageWidget::HandleClicked, false);
	CloseButton->OnClicked().AddUObject(this, &UMmoStorageWidget::HandleCloseClicked);
}

void UMmoStorageWidget::NativeConstruct()
{
	Super::NativeConstruct();
	GetOwningLocalPlayer()->GetSubsystem<UMmoUiManager>()->ViewModel<UMmoStorageViewModel>()->Open();
}

void UMmoStorageWidget::HandleClicked(UObject* Item, bool bWithdraw)
{
	if (const UMmoItemSlotViewModel* Entry = Cast<UMmoItemSlotViewModel>(Item))
	{
		GetOwningLocalPlayer()->GetSubsystem<UMmoUiManager>()->ViewModel<UMmoStorageViewModel>()->Move(bWithdraw, static_cast<uint32>(Entry->SlotIndex));
	}
}

void UMmoStorageWidget::HandleCloseClicked()
{
	GetOwningLocalPlayer()->GetSubsystem<UMmoUiManager>()->Close(MmoScreen::EScreen::Storage);
}
