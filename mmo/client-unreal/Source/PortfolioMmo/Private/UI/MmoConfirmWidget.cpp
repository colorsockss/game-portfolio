#include "UI/MmoConfirmWidget.h"

#include "Engine/LocalPlayer.h"
#include "UI/MmoButtonWidget.h"
#include "UI/MmoUiManager.h"
#include "UI/ViewModels/MmoMenuViewModels.h"

void UMmoConfirmWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	UMmoConfirmViewModel* ViewModel = GetOwningLocalPlayer()->GetSubsystem<UMmoUiManager>()->ViewModel<UMmoConfirmViewModel>();
	UMmoViewModel::SetOn(*this, *ViewModel);
	YesButton->OnClickedNative.AddUObject(ViewModel, &UMmoConfirmViewModel::Answer, true);
	NoButton->OnClickedNative.AddUObject(ViewModel, &UMmoConfirmViewModel::Answer, false);
}
