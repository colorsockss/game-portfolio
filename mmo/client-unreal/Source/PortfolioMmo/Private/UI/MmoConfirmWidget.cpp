#include "UI/MmoConfirmWidget.h"

#include "Components/TextBlock.h"
#include "Engine/LocalPlayer.h"
#include "UI/MmoButtonWidget.h"
#include "UiScreenManager.h"
#include "UI/ViewModels/MmoMenuViewModels.h"

void UMmoConfirmWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	UMmoConfirmViewModel* ViewModel = GetOwningLocalPlayer()->GetSubsystem<UUiScreenManager>()->ViewModel<UMmoConfirmViewModel>();
	Bind(*ViewModel);
	YesButton->OnClicked().AddUObject(ViewModel, &UMmoConfirmViewModel::Answer, true);
	NoButton->OnClicked().AddUObject(ViewModel, &UMmoConfirmViewModel::Answer, false);
}

void UMmoConfirmWidget::Bind(UMmoConfirmViewModel& Model)
{
	Model.RemoveAllFieldValueChangedDelegates(this);
	UI_BIND(Model, Message, MessageText, SetText);
	UI_BIND(Model, YesLabel, YesButton, SetLabel);
	UI_BIND(Model, NoLabel, NoButton, SetLabel);
	UI_BIND(Model, NoVisibility, NoButton, SetVisibility);
}
