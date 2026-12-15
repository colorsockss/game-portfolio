#include "UI/MmoEnchantWidget.h"

#include "Components/TileView.h"
#include "Engine/LocalPlayer.h"
#include "UI/MmoButtonWidget.h"
#include "UI/MmoUiManager.h"
#include "UI/ViewModels/MmoItemSlotViewModel.h"
#include "UI/ViewModels/MmoTradeViewModels.h"

namespace
{
	UMmoEnchantViewModel& Enchant(const UUserWidget& Widget)
	{
		return *Widget.GetOwningLocalPlayer()->GetSubsystem<UMmoUiManager>()->ViewModel<UMmoEnchantViewModel>();
	}
}

void UMmoEnchantWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	UMmoViewModel::SetOn(*this, Enchant(*this));
	Targets->OnItemClicked().AddUObject(this, &UMmoEnchantWidget::HandleTargetClicked);
	GoButton->OnClicked.AddDynamic(this, &UMmoEnchantWidget::HandleGoClicked);
	CloseButton->OnClicked.AddDynamic(this, &UMmoEnchantWidget::HandleCloseClicked);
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
	GetOwningLocalPlayer()->GetSubsystem<UMmoUiManager>()->Close(MmoScreen::EScreen::Enchant);
}
