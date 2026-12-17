#include "UI/MmoInventoryWidget.h"
#include "Screen/MmoScreens.h"

#include "Components/TextBlock.h"
#include "Components/TileView.h"
#include "Engine/LocalPlayer.h"
#include "UI/MmoButtonWidget.h"
#include "UI/MmoUiFlow.h"
#include "UiScreenManager.h"
#include "UI/ViewModels/MmoInventoryViewModel.h"
#include "UI/ViewModels/MmoItemSlotViewModel.h"

void UMmoInventoryWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	CloseButton->OnClicked().AddUObject(this, &UMmoInventoryWidget::HandleCloseClicked);
	Grid->OnItemClicked().AddUObject(this, &UMmoInventoryWidget::HandleItemClicked);
	EquipGrid->OnItemClicked().AddUObject(this, &UMmoInventoryWidget::HandleItemClicked);
	UMmoInventoryViewModel* Inventory = GetOwningLocalPlayer()->GetSubsystem<UUiScreenManager>()->ViewModel<UMmoInventoryViewModel>();
	Bind(*Inventory);
	// 칸의 수는 바뀌지 않으므로 항목을 한 번만 넣는다. 칸의 내용은 칸 뷰모델이 알린다.
	Grid->SetListItems(Inventory->GetSlots());
	EquipGrid->SetListItems(Inventory->GetWorn());
}

void UMmoInventoryWidget::HandleItemClicked(UObject* Item)
{
	const UMmoItemSlotViewModel* Slot = Cast<UMmoItemSlotViewModel>(Item);
	if (Slot && Slot->ShownItem() != 0)
	{
		GetOwningLocalPlayer()->GetSubsystem<UMmoUiFlow>()->ShowItemDetail(static_cast<uint32>(Slot->SlotIndex), Slot->bEquipment);
	}
}

void UMmoInventoryWidget::HandleCloseClicked()
{
	GetOwningLocalPlayer()->GetSubsystem<UUiScreenManager>()->Close(MmoScreen::EScreen::Inventory);
}

void UMmoInventoryWidget::Bind(UMmoInventoryViewModel& Model)
{
	Model.RemoveAllFieldValueChangedDelegates(this);
	UI_BIND(Model, GoldText, UiBind::Find<UTextBlock>(*this, TEXT("GoldText")), SetText);
}
