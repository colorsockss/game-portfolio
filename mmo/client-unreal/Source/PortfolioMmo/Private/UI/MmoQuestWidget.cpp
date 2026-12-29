#include "UI/MmoQuestWidget.h"
#include "Screen/MmoScreens.h"

#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Engine/LocalPlayer.h"
#include "UI/MmoButtonWidget.h"
#include "UI/MmoItemSlotWidget.h"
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
	UI_BIND(Model, ConditionRatio, UiBind::Find<UProgressBar>(*this, TEXT("ConditionBar")), SetPercent);
	UI_BIND(Model, DetailVisibility, UiBind::Find<UWidget>(*this, TEXT("GoalSheet")), SetVisibility);
	UiBind::Find<UMmoItemSlotWidget>(*this, TEXT("GoldTile"))->Show(Model.GetGoldTile());
	UiBind::Find<UMmoItemSlotWidget>(*this, TEXT("ItemTile"))->Show(Model.GetItemTile());
	UI_BIND(Model, GoldVisibility, UiBind::Find<UWidget>(*this, TEXT("GoldTileFit")), SetVisibility);
	UI_BIND(Model, ItemVisibility, UiBind::Find<UWidget>(*this, TEXT("ItemTileFit")), SetVisibility);
	UI_BIND(Model, GoalLabel, GoalButton, SetLabel);
	UI_BIND(Model, GoalVisibility, GoalButton, SetVisibility);
	UI_BIND(Model, AcceptVisibility, AcceptButton, SetVisibility);
	UI_BIND(Model, CompleteVisibility, CompleteButton, SetVisibility);
	UI_BIND(Model, bAcceptWaiting, AcceptButton, SetWaiting);
	UI_BIND(Model, bCompleteWaiting, CompleteButton, SetWaiting);
}
