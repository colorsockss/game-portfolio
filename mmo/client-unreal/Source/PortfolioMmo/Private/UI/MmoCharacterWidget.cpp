#include "UI/MmoCharacterWidget.h"

#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Engine/LocalPlayer.h"
#include "UI/MmoButtonWidget.h"
#include "UI/MmoUiManager.h"
#include "UI/ViewModels/MmoCharacterViewModels.h"

void UMmoCharacterWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	UMmoCharacterViewModel* ViewModel = GetOwningLocalPlayer()->GetSubsystem<UMmoUiManager>()->ViewModel<UMmoCharacterViewModel>();
	Bind(*ViewModel);
	CloseButton->OnClicked().AddUObject(this, &UMmoCharacterWidget::HandleCloseClicked);
	PetButton->OnClicked().AddUObject(ViewModel, &UMmoCharacterViewModel::TogglePet);
}

void UMmoCharacterWidget::HandleCloseClicked()
{
	GetOwningLocalPlayer()->GetSubsystem<UMmoUiManager>()->Close(MmoScreen::EScreen::Character);
}

void UMmoCharacterWidget::Bind(UMmoCharacterViewModel& Model)
{
	Model.RemoveAllFieldValueChangedDelegates(this);
	MMO_BIND(Model, Level, MmoBind::Find<UTextBlock>(*this, TEXT("LevelText")), SetText);
	MMO_BIND(Model, Exp, MmoBind::Find<UTextBlock>(*this, TEXT("ExpText")), SetText);
	MMO_BIND(Model, ExpRatio, MmoBind::Find<UProgressBar>(*this, TEXT("ExpBar")), SetPercent);
	MMO_BIND(Model, StatNames, MmoBind::Find<UTextBlock>(*this, TEXT("StatNamesText")), SetText);
	MMO_BIND(Model, StatValues, MmoBind::Find<UTextBlock>(*this, TEXT("StatValuesText")), SetText);
	MMO_BIND(Model, Pet, MmoBind::Find<UTextBlock>(*this, TEXT("PetText")), SetText);
	MMO_BIND(Model, PetVisibility, PetButton, SetVisibility);
	MMO_BIND(Model, PetLabel, PetButton, SetLabel);
}
