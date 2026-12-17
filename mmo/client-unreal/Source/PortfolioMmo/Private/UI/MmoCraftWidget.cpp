#include "UI/MmoCraftWidget.h"
#include "Screen/MmoScreens.h"

#include "Components/TextBlock.h"
#include "Components/TextBlock.h"
#include "Components/TileView.h"
#include "Engine/LocalPlayer.h"
#include "UI/MmoButtonWidget.h"
#include "UiScreenManager.h"
#include "UI/ViewModels/MmoItemSlotViewModel.h"
#include "UI/ViewModels/MmoTradeViewModels.h"

namespace
{
	UMmoCraftViewModel& Craft(const UUserWidget& Widget)
	{
		return *Widget.GetOwningLocalPlayer()->GetSubsystem<UUiScreenManager>()->ViewModel<UMmoCraftViewModel>();
	}
}

void UMmoCraftWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	UMmoCraftViewModel& ViewModel = Craft(*this);
	Bind(ViewModel);
	for (int32 Index = 0; Index < ViewModel.GetLines().Num(); ++Index)
	{
		Bind(*ViewModel.GetLines()[Index], Index);
	}
	RecipeGrid->SetListItems(ViewModel.GetEntries());
	RecipeGrid->OnItemClicked().AddUObject(this, &UMmoCraftWidget::HandleRecipeClicked);
	ActButton->OnClicked().AddUObject(this, &UMmoCraftWidget::HandleActClicked);
	CloseButton->OnClicked().AddUObject(this, &UMmoCraftWidget::HandleCloseClicked);
}

void UMmoCraftWidget::NativeConstruct()
{
	Super::NativeConstruct();
	Craft(*this).Open();
}

void UMmoCraftWidget::HandleRecipeClicked(UObject* Item)
{
	if (const UMmoItemSlotViewModel* Entry = Cast<UMmoItemSlotViewModel>(Item))
	{
		Craft(*this).Pick(Entry->SlotIndex);
	}
}

void UMmoCraftWidget::HandleActClicked()
{
	Craft(*this).Act();
}

void UMmoCraftWidget::HandleCloseClicked()
{
	GetOwningLocalPlayer()->GetSubsystem<UUiScreenManager>()->Close(MmoScreen::EScreen::Craft);
}

void UMmoCraftWidget::Bind(UMmoCraftViewModel& Model)
{
	Model.RemoveAllFieldValueChangedDelegates(this);
	UI_BIND(Model, Result, UiBind::Find<UTextBlock>(*this, TEXT("ResultText")), SetText);
	UI_BIND(Model, bActAllowed, ActButton, SetAllowed);
	UI_BIND(Model, bActWaiting, ActButton, SetWaiting);
}

void UMmoCraftWidget::Bind(UMmoLineViewModel& Model, int32 Index)
{
	Model.RemoveAllFieldValueChangedDelegates(this);
	static const TCHAR* const Names[] = { TEXT("LevelText"), TEXT("Material0Text"), TEXT("Material1Text"), TEXT("Material2Text"), TEXT("GoldText"), TEXT("GradesText"), TEXT("RoomText") };
	UTextBlock* Line = UiBind::Find<UTextBlock>(*this, Names[Index]);
	UI_BIND(Model, Text, Line, SetText);
	UI_BIND(Model, Color, Line, SetColorAndOpacity);
	UI_BIND(Model, Visibility, Line, SetVisibility);
}
