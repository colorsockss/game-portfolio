#include "UI/MmoSkillsWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Engine/LocalPlayer.h"
#include "UI/MmoButtonWidget.h"
#include "UI/MmoQuickslotBarWidget.h"
#include "UI/MmoUiManager.h"
#include "UI/ViewModels/MmoCharacterViewModels.h"

void UMmoSkillsWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	UMmoSkillsViewModel* ViewModel = GetOwningLocalPlayer()->GetSubsystem<UMmoUiManager>()->ViewModel<UMmoSkillsViewModel>();
	UMmoViewModel::SetOn(*this, *ViewModel);
	for (int32 Index = 0; Index < ViewModel->GetCells().Num(); ++Index)
	{
		UMmoViewModel::SetOn(*this, *ViewModel->GetCells()[Index], Index);
		if (UMmoButtonWidget* Button = WidgetTree->FindWidget<UMmoButtonWidget>(*SkillName(Index)))
		{
			Button->OnClickedNative.AddUObject(ViewModel, &UMmoSkillsViewModel::Pick, Index);
		}
	}
	SlotBar->OnPicked.AddUObject(ViewModel, &UMmoSkillsViewModel::PickSlot);
	ClearButton->OnClickedNative.AddUObject(ViewModel, &UMmoSkillsViewModel::ToggleClear);
	CloseButton->OnClicked.AddDynamic(this, &UMmoSkillsWidget::HandleCloseClicked);
}

void UMmoSkillsWidget::NativeConstruct()
{
	Super::NativeConstruct();
	GetOwningLocalPlayer()->GetSubsystem<UMmoUiManager>()->ViewModel<UMmoSkillsViewModel>()->Open();
}

void UMmoSkillsWidget::HandleCloseClicked()
{
	GetOwningLocalPlayer()->GetSubsystem<UMmoUiManager>()->Close(MmoScreen::EScreen::Skills);
}
