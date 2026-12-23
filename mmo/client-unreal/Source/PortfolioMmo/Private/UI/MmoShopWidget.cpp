#include "UI/MmoShopWidget.h"

#include "Components/TextBlock.h"
#include "Components/TileView.h"
#include "Engine/LocalPlayer.h"
#include "UI/MmoButtonWidget.h"
#include "UI/MmoUiManager.h"
#include "UI/ViewModels/MmoItemSlotViewModel.h"
#include "UI/ViewModels/MmoTradeViewModels.h"

namespace
{
	UMmoShopViewModel& Shop(const UUserWidget& Widget)
	{
		return *Widget.GetOwningLocalPlayer()->GetSubsystem<UMmoUiManager>()->ViewModel<UMmoShopViewModel>();
	}
}

void UMmoShopWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	Bind(Shop(*this));
	BuyGrid->SetListItems(Shop(*this).GetBuyEntries());
	SellGrid->SetListItems(Shop(*this).GetSellEntries());
	BuyGrid->OnItemClicked().AddUObject(this, &UMmoShopWidget::HandleBuyClicked);
	SellGrid->OnItemClicked().AddUObject(this, &UMmoShopWidget::HandleSellClicked);
	ActButton->OnClicked().AddUObject(this, &UMmoShopWidget::HandleActClicked);
	CloseButton->OnClicked().AddUObject(this, &UMmoShopWidget::HandleCloseClicked);
}

void UMmoShopWidget::NativeConstruct()
{
	Super::NativeConstruct();
	Shop(*this).Open();
}

void UMmoShopWidget::HandleBuyClicked(UObject* Item)
{
	if (const UMmoItemSlotViewModel* Entry = Cast<UMmoItemSlotViewModel>(Item))
	{
		Shop(*this).PickBuy(Entry->ItemId);
	}
}

void UMmoShopWidget::HandleSellClicked(UObject* Item)
{
	if (const UMmoItemSlotViewModel* Entry = Cast<UMmoItemSlotViewModel>(Item))
	{
		Shop(*this).PickSell(static_cast<uint32>(Entry->SlotIndex));
	}
}

void UMmoShopWidget::HandleActClicked()
{
	Shop(*this).Act();
}

void UMmoShopWidget::HandleCloseClicked()
{
	GetOwningLocalPlayer()->GetSubsystem<UMmoUiManager>()->Close(MmoScreen::EScreen::Shop);
}

void UMmoShopWidget::Bind(UMmoShopViewModel& Model)
{
	Model.RemoveAllFieldValueChangedDelegates(this);
	MMO_BIND(Model, Name, MmoBind::Find<UTextBlock>(*this, TEXT("NameText")), SetText);
	MMO_BIND(Model, NameColor, MmoBind::Find<UTextBlock>(*this, TEXT("NameText")), SetColorAndOpacity);
	MMO_BIND(Model, Info, MmoBind::Find<UTextBlock>(*this, TEXT("InfoText")), SetText);
	MMO_BIND(Model, Gold, MmoBind::Find<UTextBlock>(*this, TEXT("GoldText")), SetText);
	MMO_BIND(Model, ActLabel, ActButton, SetLabel);
	MMO_BIND(Model, bActAllowed, ActButton, SetAllowed);
	MMO_BIND(Model, bActWaiting, ActButton, SetWaiting);
}
