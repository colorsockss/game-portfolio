#include "UI/MmoCraftWidget.h"

#include "Components/TileView.h"
#include "Engine/LocalPlayer.h"
#include "UI/MmoButtonWidget.h"
#include "UI/MmoUiManager.h"
#include "UI/ViewModels/MmoItemSlotViewModel.h"
#include "UI/ViewModels/MmoTradeViewModels.h"

namespace
{
	UMmoCraftViewModel& Craft(const UUserWidget& Widget)
	{
		return *Widget.GetOwningLocalPlayer()->GetSubsystem<UMmoUiManager>()->ViewModel<UMmoCraftViewModel>();
	}
}

void UMmoCraftWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	UMmoCraftViewModel& ViewModel = Craft(*this);
	UMmoViewModel::SetOn(*this, ViewModel);
	for (int32 Index = 0; Index < ViewModel.GetLines().Num(); ++Index)
	{
		UMmoViewModel::SetOn(*this, *ViewModel.GetLines()[Index], Index);
	}
	RecipeGrid->SetListItems(ViewModel.GetEntries());
	RecipeGrid->OnItemClicked().AddUObject(this, &UMmoCraftWidget::HandleRecipeClicked);
	ActButton->OnClicked.AddDynamic(this, &UMmoCraftWidget::HandleActClicked);
	CloseButton->OnClicked.AddDynamic(this, &UMmoCraftWidget::HandleCloseClicked);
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
	GetOwningLocalPlayer()->GetSubsystem<UMmoUiManager>()->Close(MmoScreen::EScreen::Craft);
}
