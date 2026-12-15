#include "UI/MmoCharacterWidget.h"

#include "Engine/LocalPlayer.h"
#include "UI/MmoButtonWidget.h"
#include "UI/MmoUiManager.h"
#include "UI/ViewModels/MmoCharacterViewModels.h"

void UMmoCharacterWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	UMmoCharacterViewModel* ViewModel = GetOwningLocalPlayer()->GetSubsystem<UMmoUiManager>()->ViewModel<UMmoCharacterViewModel>();
	UMmoViewModel::SetOn(*this, *ViewModel);
	CloseButton->OnClicked.AddDynamic(this, &UMmoCharacterWidget::HandleCloseClicked);
	PetButton->OnClickedNative.AddUObject(ViewModel, &UMmoCharacterViewModel::TogglePet);
}

void UMmoCharacterWidget::HandleCloseClicked()
{
	GetOwningLocalPlayer()->GetSubsystem<UMmoUiManager>()->Close(MmoScreen::EScreen::Character);
}
