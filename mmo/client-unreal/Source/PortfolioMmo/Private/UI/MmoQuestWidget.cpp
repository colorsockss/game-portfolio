#include "UI/MmoQuestWidget.h"

#include "Components/TextBlock.h"
#include "Engine/LocalPlayer.h"
#include "UI/MmoButtonWidget.h"
#include "UI/MmoUiManager.h"
#include "UI/ViewModels/MmoQuestViewModel.h"

void UMmoQuestWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	UMmoQuestViewModel* ViewModel = GetOwningLocalPlayer()->GetSubsystem<UMmoUiManager>()->ViewModel<UMmoQuestViewModel>();
	Bind(*ViewModel);
	GoalButton->OnClicked().AddUObject(ViewModel, &UMmoQuestViewModel::WalkToGoal);
	AcceptButton->OnClicked().AddUObject(ViewModel, &UMmoQuestViewModel::Accept);
	CompleteButton->OnClicked().AddUObject(ViewModel, &UMmoQuestViewModel::Complete);
	CloseButton->OnClicked().AddUObject(this, &UMmoQuestWidget::HandleCloseClicked);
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

void UMmoQuestWidget::Bind(UMmoQuestViewModel& Model)
{
	Model.RemoveAllFieldValueChangedDelegates(this);
	MMO_BIND(Model, Name, MmoBind::Find<UTextBlock>(*this, TEXT("NameText")), SetText);
	MMO_BIND(Model, Description, MmoBind::Find<UTextBlock>(*this, TEXT("DescriptionText")), SetText);
	MMO_BIND(Model, DetailVisibility, MmoBind::Find<UTextBlock>(*this, TEXT("DescriptionText")), SetVisibility);
	MMO_BIND(Model, Condition, MmoBind::Find<UTextBlock>(*this, TEXT("ConditionText")), SetText);
	MMO_BIND(Model, DetailVisibility, MmoBind::Find<UTextBlock>(*this, TEXT("ConditionText")), SetVisibility);
	MMO_BIND(Model, Reward, MmoBind::Find<UTextBlock>(*this, TEXT("RewardText")), SetText);
	MMO_BIND(Model, DetailVisibility, MmoBind::Find<UTextBlock>(*this, TEXT("RewardText")), SetVisibility);
	MMO_BIND(Model, GoalLabel, GoalButton, SetLabel);
	MMO_BIND(Model, GoalVisibility, GoalButton, SetVisibility);
	MMO_BIND(Model, AcceptVisibility, AcceptButton, SetVisibility);
	MMO_BIND(Model, CompleteVisibility, CompleteButton, SetVisibility);
	MMO_BIND(Model, bAcceptWaiting, AcceptButton, SetWaiting);
	MMO_BIND(Model, bCompleteWaiting, CompleteButton, SetWaiting);
}
