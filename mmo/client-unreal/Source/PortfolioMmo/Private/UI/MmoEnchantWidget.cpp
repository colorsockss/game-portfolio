#include "UI/MmoEnchantWidget.h"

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
	UMmoEnchantViewModel& Enchant(const UUserWidget& Widget)
	{
		return *Widget.GetOwningLocalPlayer()->GetSubsystem<UMmoUiManager>()->ViewModel<UMmoEnchantViewModel>();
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
	GetOwningLocalPlayer()->GetSubsystem<UMmoUiManager>()->Close(MmoScreen::EScreen::Enchant);
}

void UMmoEnchantWidget::Bind(UMmoEnchantViewModel& Model)
{
	Model.RemoveAllFieldValueChangedDelegates(this);
	MMO_BIND(Model, Targets, Targets, SetListItems);
	MMO_BIND(Model, Info, MmoBind::Find<UTextBlock>(*this, TEXT("InfoText")), SetText);
	MMO_BIND(Model, Result, MmoBind::Find<UTextBlock>(*this, TEXT("ResultText")), SetText);
	MMO_BIND(Model, Picture, MmoBind::Find<UImage>(*this, TEXT("PictureImage")), SetBrush);
	MMO_BIND(Model, bGoAllowed, GoButton, SetAllowed);
}
