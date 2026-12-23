#include "UI/MmoCharacterWidget.h"
#include "Screen/MmoScreens.h"

#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Engine/LocalPlayer.h"
#include "UI/MmoButtonWidget.h"
#include "UiScreenManager.h"
#include "UI/ViewModels/MmoCharacterViewModels.h"

void UMmoCharacterWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	UMmoCharacterViewModel* ViewModel = GetOwningLocalPlayer()->GetSubsystem<UUiScreenManager>()->ViewModel<UMmoCharacterViewModel>();
	Bind(*ViewModel);
	CloseButton->OnClicked().AddUObject(this, &UMmoCharacterWidget::HandleCloseClicked);
	PetButton->OnClicked().AddUObject(ViewModel, &UMmoCharacterViewModel::TogglePet);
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
