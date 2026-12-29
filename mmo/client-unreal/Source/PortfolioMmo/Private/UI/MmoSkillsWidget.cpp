#include "UI/MmoSkillsWidget.h"
#include "Screen/MmoScreens.h"

#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Blueprint/WidgetTree.h"
#include "Engine/LocalPlayer.h"
#include "UI/MmoButtonWidget.h"
#include "UI/MmoQuickslotBarWidget.h"
#include "UiScreenManager.h"
#include "UI/ViewModels/MmoCharacterViewModels.h"

void UMmoSkillsWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	UMmoSkillsViewModel* ViewModel = GetOwningLocalPlayer()->GetSubsystem<UUiScreenManager>()->ViewModel<UMmoSkillsViewModel>();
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
	GetOwningLocalPlayer()->GetSubsystem<UUiScreenManager>()->ViewModel<UMmoSkillsViewModel>()->Open();
}

void UMmoSkillsWidget::HandleCloseClicked()
{
	GetOwningLocalPlayer()->GetSubsystem<UUiScreenManager>()->Close(MmoScreen::EScreen::Skills);
}

void UMmoSkillsWidget::Bind(UMmoSkillsViewModel& Model)
{
	Model.RemoveAllFieldValueChangedDelegates(this);
	UI_BIND(Model, Name, UiBind::Find<UTextBlock>(*this, TEXT("NameText")), SetText);
	UI_BIND(Model, Cost, UiBind::Find<UTextBlock>(*this, TEXT("CostText")), SetText);
	UI_BIND(Model, Picture, UiBind::Find<UImage>(*this, TEXT("PictureImage")), SetBrushFromTexture);
	UI_BIND(Model, Detail, UiBind::Find<UTextBlock>(*this, TEXT("DetailText")), SetText);
	UI_BIND(Model, Hint, UiBind::Find<UTextBlock>(*this, TEXT("HintText")), SetText);
}

void UMmoSkillsWidget::Bind(UMmoSkillCellViewModel& Model, int32 Index)
{
	Model.RemoveAllFieldValueChangedDelegates(this);
	UI_BIND(Model, Label, UiBind::Find<UMmoButtonWidget>(*this, *FString::Printf(TEXT("Skill%d"), Index)), SetLabel);
	UI_BIND(Model, Icon, UiBind::Find<UMmoButtonWidget>(*this, *FString::Printf(TEXT("Skill%d"), Index)), SetSideIcon);
	UI_BIND(Model, Note, UiBind::Find<UMmoButtonWidget>(*this, *FString::Printf(TEXT("Skill%d"), Index)), SetSideNote);
	UI_BIND(Model, Visibility, UiBind::Find<UMmoButtonWidget>(*this, *FString::Printf(TEXT("Skill%d"), Index)), SetVisibility);
	UI_BIND(Model, bSelected, UiBind::Find<UMmoButtonWidget>(*this, *FString::Printf(TEXT("Skill%d"), Index)), SetSelected);
	UI_BIND(Model, Opacity, UiBind::Find<UMmoButtonWidget>(*this, *FString::Printf(TEXT("Skill%d"), Index)), SetRenderOpacity);
}
