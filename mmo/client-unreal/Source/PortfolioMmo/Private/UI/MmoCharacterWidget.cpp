#include "UI/MmoCharacterWidget.h"
#include "Screen/MmoScreens.h"

#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Components/TileView.h"
#include "Engine/LocalPlayer.h"
#include "UI/MmoButtonWidget.h"
#include "UI/MmoUiFlow.h"
#include "UiScreenManager.h"
#include "UI/ViewModels/MmoCharacterViewModels.h"
#include "UI/ViewModels/MmoInventoryViewModel.h"
#include "UI/ViewModels/MmoItemSlotViewModel.h"

void UMmoCharacterWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	UMmoCharacterViewModel* ViewModel = GetOwningLocalPlayer()->GetSubsystem<UUiScreenManager>()->ViewModel<UMmoCharacterViewModel>();
	Bind(*ViewModel);
	CloseButton->OnClicked().AddUObject(this, &UMmoCharacterWidget::HandleCloseClicked);
	PetButton->OnClicked().AddUObject(ViewModel, &UMmoCharacterViewModel::TogglePet);
	// 입은 장비는 가방 창과 같은 항목이다. 누르면 상세를 연다.
	UTileView* Worn = UiBind::Find<UTileView>(*this, TEXT("EquipGrid"));
	Worn->SetListItems(GetOwningLocalPlayer()->GetSubsystem<UUiScreenManager>()->ViewModel<UMmoInventoryViewModel>()->GetWorn());
	Worn->OnItemClicked().AddWeakLambda(this, [this](UObject* Item)
	{
		const UMmoItemSlotViewModel* Entry = CastChecked<UMmoItemSlotViewModel>(Item);
		if (Entry->ShownItem() != 0)
		{
			GetOwningLocalPlayer()->GetSubsystem<UMmoUiFlow>()->ShowItemDetail(static_cast<uint32>(Entry->SlotIndex), true);
		}
	});
}

void UMmoCharacterWidget::HandleCloseClicked()
{
	GetOwningLocalPlayer()->GetSubsystem<UUiScreenManager>()->Close(MmoScreen::EScreen::Character);
}

void UMmoCharacterWidget::Bind(UMmoCharacterViewModel& Model)
{
	Model.RemoveAllFieldValueChangedDelegates(this);
	UI_BIND(Model, Level, UiBind::Find<UTextBlock>(*this, TEXT("LevelText")), SetText);
	UI_BIND(Model, Exp, UiBind::Find<UTextBlock>(*this, TEXT("ExpText")), SetText);
	UI_BIND(Model, ExpRatio, UiBind::Find<UProgressBar>(*this, TEXT("ExpBar")), SetPercent);
	UI_BIND(Model, StatNames, UiBind::Find<UTextBlock>(*this, TEXT("StatNamesText")), SetText);
	UI_BIND(Model, StatValues, UiBind::Find<UTextBlock>(*this, TEXT("StatValuesText")), SetText);
	UI_BIND(Model, Pet, UiBind::Find<UTextBlock>(*this, TEXT("PetText")), SetText);
	UI_BIND(Model, PetVisibility, PetButton, SetVisibility);
	UI_BIND(Model, PetLabel, PetButton, SetLabel);
}
