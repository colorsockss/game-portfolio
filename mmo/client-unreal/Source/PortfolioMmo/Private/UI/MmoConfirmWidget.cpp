#include "UI/MmoConfirmWidget.h"

#include "Components/TextBlock.h"
#include "Engine/LocalPlayer.h"
#include "UI/MmoButtonWidget.h"
#include "UI/MmoUiManager.h"
#include "UI/ViewModels/MmoMenuViewModels.h"

void UMmoConfirmWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	UMmoConfirmViewModel* ViewModel = GetOwningLocalPlayer()->GetSubsystem<UMmoUiManager>()->ViewModel<UMmoConfirmViewModel>();
	Bind(*ViewModel);
	YesButton->OnClicked().AddUObject(ViewModel, &UMmoConfirmViewModel::Answer, true);
	NoButton->OnClicked().AddUObject(ViewModel, &UMmoConfirmViewModel::Answer, false);
}

void UMmoConfirmWidget::Bind(UMmoConfirmViewModel& Model)
{
	Model.RemoveAllFieldValueChangedDelegates(this);
	MMO_BIND(Model, Message, MessageText, SetText);
	MMO_BIND(Model, YesLabel, YesButton, SetLabel);
	MMO_BIND(Model, NoLabel, NoButton, SetLabel);
	MMO_BIND(Model, NoVisibility, NoButton, SetVisibility);
}
