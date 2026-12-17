#include "UI/MmoQuestWidget.h"
#include "Screen/MmoScreens.h"

#include "Components/TextBlock.h"
#include "Engine/LocalPlayer.h"
#include "UI/MmoButtonWidget.h"
#include "UiScreenManager.h"
#include "UI/ViewModels/MmoQuestViewModel.h"

void UMmoQuestWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	UMmoQuestViewModel* ViewModel = GetOwningLocalPlayer()->GetSubsystem<UUiScreenManager>()->ViewModel<UMmoQuestViewModel>();
	Bind(*ViewModel);
	GoalButton->OnClicked().AddUObject(ViewModel, &UMmoQuestViewModel::WalkToGoal);
	AcceptButton->OnClicked().AddUObject(ViewModel, &UMmoQuestViewModel::Accept);
	CompleteButton->OnClicked().AddUObject(ViewModel, &UMmoQuestViewModel::Complete);
	CloseButton->OnClicked().AddUObject(this, &UMmoQuestWidget::HandleCloseClicked);
}

void UMmoQuestWidget::NativeConstruct()
{
	Super::NativeConstruct();
	GetOwningLocalPlayer()->GetSubsystem<UUiScreenManager>()->ViewModel<UMmoQuestViewModel>()->Open();
}

void UMmoQuestWidget::HandleCloseClicked()
{
	GetOwningLocalPlayer()->GetSubsystem<UUiScreenManager>()->Close(MmoScreen::EScreen::Quest);
}

void UMmoQuestWidget::Bind(UMmoQuestViewModel& Model)
{
	Model.RemoveAllFieldValueChangedDelegates(this);
	UI_BIND(Model, Name, UiBind::Find<UTextBlock>(*this, TEXT("NameText")), SetText);
	UI_BIND(Model, Description, UiBind::Find<UTextBlock>(*this, TEXT("DescriptionText")), SetText);
	UI_BIND(Model, DetailVisibility, UiBind::Find<UTextBlock>(*this, TEXT("DescriptionText")), SetVisibility);
	UI_BIND(Model, Condition, UiBind::Find<UTextBlock>(*this, TEXT("ConditionText")), SetText);
	UI_BIND(Model, DetailVisibility, UiBind::Find<UTextBlock>(*this, TEXT("ConditionText")), SetVisibility);
	UI_BIND(Model, Reward, UiBind::Find<UTextBlock>(*this, TEXT("RewardText")), SetText);
	UI_BIND(Model, DetailVisibility, UiBind::Find<UTextBlock>(*this, TEXT("RewardText")), SetVisibility);
	UI_BIND(Model, bGoalAllowed, GoalButton, SetAllowed);
	UI_BIND(Model, bAcceptAllowed, AcceptButton, SetAllowed);
	UI_BIND(Model, bAcceptWaiting, AcceptButton, SetWaiting);
	UI_BIND(Model, bCompleteAllowed, CompleteButton, SetAllowed);
	UI_BIND(Model, bCompleteWaiting, CompleteButton, SetWaiting);
}
