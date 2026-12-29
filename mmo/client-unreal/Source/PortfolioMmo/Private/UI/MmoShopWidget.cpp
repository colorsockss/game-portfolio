#include "UI/MmoShopWidget.h"
#include "Screen/MmoScreens.h"

#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Components/TileView.h"
#include "Engine/LocalPlayer.h"
#include "UI/MmoButtonWidget.h"
#include "UI/MmoItemSlotWidget.h"
#include "UiScreenManager.h"
#include "UI/ViewModels/MmoItemSlotViewModel.h"
#include "UI/ViewModels/MmoTradeViewModels.h"

namespace
{
	UMmoShopViewModel& Shop(const UUserWidget& Widget)
	{
		return *Widget.GetOwningLocalPlayer()->GetSubsystem<UUiScreenManager>()->ViewModel<UMmoShopViewModel>();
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
	GetOwningLocalPlayer()->GetSubsystem<UUiScreenManager>()->Close(MmoScreen::EScreen::Shop);
}

void UMmoShopWidget::Bind(UMmoShopViewModel& Model)
{
	Model.RemoveAllFieldValueChangedDelegates(this);
	UMmoItemSlotViewModel& Picked = Model.GetPicture();
	Picked.RemoveAllFieldValueChangedDelegates(this);
	UI_BIND(Picked, Icon, UiBind::Find<UImage>(*this, TEXT("PictureImage")), SetBrush);
	UI_BIND(Picked, IconVisibility, UiBind::Find<UImage>(*this, TEXT("PictureImage")), SetVisibility);
	UI_BIND(Model, Name, UiBind::Find<UTextBlock>(*this, TEXT("NameText")), SetText);
	UI_BIND(Model, NameColor, UiBind::Find<UTextBlock>(*this, TEXT("NameText")), SetColorAndOpacity);
	UI_BIND(Model, Info, UiBind::Find<UTextBlock>(*this, TEXT("InfoText")), SetText);
	UI_BIND(Model, Gold, UiBind::Find<UTextBlock>(*this, TEXT("GoldText")), SetText);
	UI_BIND(Model, ActLabel, ActButton, SetLabel);
	UI_BIND(Model, bActAllowed, ActButton, SetAllowed);
	UI_BIND(Model, bActWaiting, ActButton, SetWaiting);
}
