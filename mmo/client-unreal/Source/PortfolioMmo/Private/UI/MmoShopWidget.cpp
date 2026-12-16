#include "UI/MmoShopWidget.h"

#include "Components/TextBlock.h"
#include "Components/TileView.h"
#include "Engine/LocalPlayer.h"
#include "UI/MmoButtonWidget.h"
#include "UI/MmoUiManager.h"
#include "UI/ViewModels/MmoInventoryViewModel.h"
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
	UMmoUiManager* Ui = GetOwningLocalPlayer()->GetSubsystem<UMmoUiManager>();
	Bind(Shop(*this));
	BuyGrid->SetListItems(Shop(*this).GetBuyEntries());
	SellGrid->SetListItems(Ui->ViewModel<UMmoInventoryViewModel>()->GetSlots());
	BuyGrid->OnItemClicked().AddUObject(this, &UMmoShopWidget::HandleBuyClicked);
	SellGrid->OnItemClicked().AddUObject(this, &UMmoShopWidget::HandleSellClicked);
	ActButton->OnClicked().AddUObject(this, &UMmoShopWidget::HandleActClicked);
	CloseButton->OnClicked().AddUObject(this, &UMmoShopWidget::HandleCloseClicked);
}

void UMmoShopWidget::NativeConstruct()
{
	Super::NativeConstruct();
	// 상점을 다시 열 때 이전 판매 칸을 잊고 첫 상품을 고른 채로 보인다.
	BuyGrid->SetSelectedIndex(BuyGrid->GetNumItems() > 0 ? 0 : INDEX_NONE);
	SellGrid->ClearSelection();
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
	MMO_BIND(Model, Info, MmoBind::Find<UTextBlock>(*this, TEXT("InfoText")), SetText);
	MMO_BIND(Model, Gold, MmoBind::Find<UTextBlock>(*this, TEXT("GoldText")), SetText);
	MMO_BIND(Model, ActLabel, ActButton, SetLabel);
	MMO_BIND(Model, bActAllowed, ActButton, SetAllowed);
	MMO_BIND(Model, bActWaiting, ActButton, SetWaiting);
}
