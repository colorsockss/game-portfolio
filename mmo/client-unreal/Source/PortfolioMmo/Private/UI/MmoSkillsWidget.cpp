#include "UI/MmoSkillsWidget.h"

#include "Components/TextBlock.h"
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
	Bind(*ViewModel);
	for (int32 Index = 0; Index < ViewModel->GetCells().Num(); ++Index)
	{
		Bind(*ViewModel->GetCells()[Index], Index);
		if (UMmoButtonWidget* Button = WidgetTree->FindWidget<UMmoButtonWidget>(*SkillName(Index)))
		{
			Button->OnClicked().AddUObject(ViewModel, &UMmoSkillsViewModel::Pick, Index);
		}
	}
	SlotBar->OnPicked.AddUObject(ViewModel, &UMmoSkillsViewModel::PickSlot);
	ClearButton->OnClicked().AddUObject(ViewModel, &UMmoSkillsViewModel::ToggleClear);
	CloseButton->OnClicked().AddUObject(this, &UMmoSkillsWidget::HandleCloseClicked);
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

void UMmoSkillsWidget::Bind(UMmoSkillsViewModel& Model)
{
	Model.RemoveAllFieldValueChangedDelegates(this);
	MMO_BIND(Model, Name, MmoBind::Find<UTextBlock>(*this, TEXT("NameText")), SetText);
	MMO_BIND(Model, Detail, MmoBind::Find<UTextBlock>(*this, TEXT("DetailText")), SetText);
	MMO_BIND(Model, Hint, MmoBind::Find<UTextBlock>(*this, TEXT("HintText")), SetText);
}

void UMmoSkillsWidget::Bind(UMmoSkillCellViewModel& Model, int32 Index)
{
	Model.RemoveAllFieldValueChangedDelegates(this);
	MMO_BIND(Model, Label, MmoBind::Find<UMmoButtonWidget>(*this, *FString::Printf(TEXT("Skill%d"), Index)), SetLabel);
	MMO_BIND(Model, Icon, MmoBind::Find<UMmoButtonWidget>(*this, *FString::Printf(TEXT("Skill%d"), Index)), SetSideIcon);
	MMO_BIND(Model, Visibility, MmoBind::Find<UMmoButtonWidget>(*this, *FString::Printf(TEXT("Skill%d"), Index)), SetVisibility);
	MMO_BIND(Model, bSelected, MmoBind::Find<UMmoButtonWidget>(*this, *FString::Printf(TEXT("Skill%d"), Index)), SetSelected);
	MMO_BIND(Model, Opacity, MmoBind::Find<UMmoButtonWidget>(*this, *FString::Printf(TEXT("Skill%d"), Index)), SetRenderOpacity);
}
