#include "UI/MmoQuantityWidget.h"

#include "Engine/LocalPlayer.h"
#include "UI/MmoButtonWidget.h"
#include "UI/MmoUiManager.h"
#include "UI/ViewModels/MmoMenuViewModels.h"

void UMmoQuantityWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	UMmoQuantityViewModel* ViewModel = GetOwningLocalPlayer()->GetSubsystem<UMmoUiManager>()->ViewModel<UMmoQuantityViewModel>();
	UMmoViewModel::SetOn(*this, *ViewModel);
	MinusTenButton->OnClickedNative.AddUObject(ViewModel, &UMmoQuantityViewModel::Change, -10);
	MinusOneButton->OnClickedNative.AddUObject(ViewModel, &UMmoQuantityViewModel::Change, -1);
	PlusOneButton->OnClickedNative.AddUObject(ViewModel, &UMmoQuantityViewModel::Change, 1);
	PlusTenButton->OnClickedNative.AddUObject(ViewModel, &UMmoQuantityViewModel::Change, 10);
	// 최대: 최대만큼 더하면 최대에서 멈춘다.
	MaxButton->OnClickedNative.AddWeakLambda(ViewModel, [ViewModel] { ViewModel->Change(ViewModel->Maximum()); });
	OkButton->OnClickedNative.AddUObject(ViewModel, &UMmoQuantityViewModel::Ok);
	CancelButton->OnClickedNative.AddUObject(ViewModel, &UMmoQuantityViewModel::Cancel);
}
