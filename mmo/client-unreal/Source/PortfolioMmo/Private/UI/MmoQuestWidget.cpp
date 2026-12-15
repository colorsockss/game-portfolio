#include "UI/MmoQuestWidget.h"

#include "Engine/LocalPlayer.h"
#include "UI/MmoButtonWidget.h"
#include "UI/MmoUiManager.h"
#include "UI/ViewModels/MmoQuestViewModel.h"

void UMmoQuestWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	UMmoQuestViewModel* ViewModel = GetOwningLocalPlayer()->GetSubsystem<UMmoUiManager>()->ViewModel<UMmoQuestViewModel>();
	UMmoViewModel::SetOn(*this, *ViewModel);
	GoalButton->OnClickedNative.AddUObject(ViewModel, &UMmoQuestViewModel::WalkToGoal);
	AcceptButton->OnClickedNative.AddUObject(ViewModel, &UMmoQuestViewModel::Accept);
	CompleteButton->OnClickedNative.AddUObject(ViewModel, &UMmoQuestViewModel::Complete);
	CloseButton->OnClicked.AddDynamic(this, &UMmoQuestWidget::HandleCloseClicked);
}

void UMmoQuestWidget::NativeConstruct()
{
	Super::NativeConstruct();
	GetOwningLocalPlayer()->GetSubsystem<UMmoUiManager>()->ViewModel<UMmoQuestViewModel>()->Open();
}

void UMmoQuestWidget::HandleCloseClicked()
{
	GetOwningLocalPlayer()->GetSubsystem<UMmoUiManager>()->Close(MmoScreen::EScreen::Quest);
}
