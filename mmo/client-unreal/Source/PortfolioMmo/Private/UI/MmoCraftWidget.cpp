#include "UI/MmoCraftWidget.h"

#include "Components/Image.h"
#include "Components/TextBlock.h"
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
	GetOwningLocalPlayer()->GetSubsystem<UMmoUiManager>()->Close(MmoScreen::EScreen::Craft);
}

void UMmoCraftWidget::Bind(UMmoCraftViewModel& Model)
{
	Model.RemoveAllFieldValueChangedDelegates(this);
	MMO_BIND(Model, Result, MmoBind::Find<UTextBlock>(*this, TEXT("ResultText")), SetText);
	MMO_BIND(Model, Picture, MmoBind::Find<UImage>(*this, TEXT("PictureImage")), SetBrush);
	MMO_BIND(Model, bActAllowed, ActButton, SetAllowed);
	MMO_BIND(Model, bActWaiting, ActButton, SetWaiting);
}

void UMmoCraftWidget::Bind(UMmoLineViewModel& Model, int32 Index)
{
	Model.RemoveAllFieldValueChangedDelegates(this);
	static const TCHAR* const Names[] = { TEXT("LevelText"), TEXT("Material0Text"), TEXT("Material1Text"), TEXT("Material2Text"), TEXT("GoldText"), TEXT("GradesText"), TEXT("RoomText") };
	UTextBlock* Line = MmoBind::Find<UTextBlock>(*this, Names[Index]);
	MMO_BIND(Model, Text, Line, SetText);
	MMO_BIND(Model, Color, Line, SetColorAndOpacity);
	MMO_BIND(Model, Visibility, Line, SetVisibility);
}
