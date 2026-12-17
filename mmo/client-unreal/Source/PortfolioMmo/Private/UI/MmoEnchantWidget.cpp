#include "UI/MmoEnchantWidget.h"
#include "Screen/MmoScreens.h"

#include "Components/TextBlock.h"
#include "Components/TileView.h"
#include "Engine/LocalPlayer.h"
#include "UI/MmoButtonWidget.h"
#include "UiScreenManager.h"
#include "UI/ViewModels/MmoItemSlotViewModel.h"
#include "UI/ViewModels/MmoTradeViewModels.h"

namespace
{
	UMmoEnchantViewModel& Enchant(const UUserWidget& Widget)
	{
		return *Widget.GetOwningLocalPlayer()->GetSubsystem<UUiScreenManager>()->ViewModel<UMmoEnchantViewModel>();
	}
}

void UMmoEnchantWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	Bind(Enchant(*this));
	Targets->OnItemClicked().AddUObject(this, &UMmoEnchantWidget::HandleTargetClicked);
	GoButton->OnClicked().AddUObject(this, &UMmoEnchantWidget::HandleGoClicked);
	CloseButton->OnClicked().AddUObject(this, &UMmoEnchantWidget::HandleCloseClicked);
}

void UMmoEnchantWidget::HandleTargetClicked(UObject* Item)
{
	if (const UMmoItemSlotViewModel* Entry = Cast<UMmoItemSlotViewModel>(Item))
	{
		Enchant(*this).Pick(*Entry);
	}
}

void UMmoEnchantWidget::HandleGoClicked()
{
	Enchant(*this).Go();
}

void UMmoEnchantWidget::HandleCloseClicked()
{
	GetOwningLocalPlayer()->GetSubsystem<UUiScreenManager>()->Close(MmoScreen::EScreen::Enchant);
}

void UMmoEnchantWidget::Bind(UMmoEnchantViewModel& Model)
{
	Model.RemoveAllFieldValueChangedDelegates(this);
	UI_BIND(Model, Targets, Targets, SetListItems);
	UI_BIND(Model, Info, UiBind::Find<UTextBlock>(*this, TEXT("InfoText")), SetText);
	UI_BIND(Model, Result, UiBind::Find<UTextBlock>(*this, TEXT("ResultText")), SetText);
	UI_BIND(Model, bGoAllowed, GoButton, SetAllowed);
}
