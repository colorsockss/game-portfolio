#include "UI/MmoItemDetailWidget.h"

#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "UI/MmoTextBlock.h"
#include "Engine/LocalPlayer.h"
#include "UI/MmoButtonWidget.h"
#include "UI/MmoItemSlotWidget.h"
#include "UI/MmoQuickslotBarWidget.h"
#include "UiScreenManager.h"
#include "UI/ViewModels/MmoItemDetailViewModel.h"

void UMmoItemDetailWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	Detail = GetOwningLocalPlayer()->GetSubsystem<UUiScreenManager>()->ViewModel<UMmoItemDetailViewModel>();
	Bind(*Detail);
	UseButton->OnClicked().AddUObject(this, &UMmoItemDetailWidget::HandleUseClicked);
	SlotBar->OnPicked.AddWeakLambda(this, [this](int32 Index) { Detail->SetQuickslot(Index); });
	DropButton->OnClicked().AddUObject(this, &UMmoItemDetailWidget::HandleDropClicked);
	EquipButton->OnClicked().AddUObject(this, &UMmoItemDetailWidget::HandleEquipClicked);
	EnchantButton->OnClicked().AddUObject(this, &UMmoItemDetailWidget::HandleEnchantClicked);
	CloseButton->OnClicked().AddUObject(this, &UMmoItemDetailWidget::HandleCloseClicked);
}

void UMmoItemDetailWidget::HandleUseClicked()
{
	Detail->Use();
}

void UMmoItemDetailWidget::HandleDropClicked()
{
	Detail->Drop();
}

void UMmoItemDetailWidget::HandleEquipClicked()
{
	Detail->Equip();
}

void UMmoItemDetailWidget::HandleEnchantClicked()
{
	Detail->OpenEnchant();
}

void UMmoItemDetailWidget::HandleCloseClicked()
{
	Detail->Close();
}

void UMmoItemDetailWidget::Bind(UMmoItemDetailViewModel& Model)
{
	Model.RemoveAllFieldValueChangedDelegates(this);
	UI_BIND(Model, Name, UiBind::Find<UTextBlock>(*this, TEXT("NameText")), SetText);
	UI_BIND(Model, NameColor, UiBind::Find<UTextBlock>(*this, TEXT("NameText")), SetColorAndOpacity);
	UI_BIND(Model, NameColor, UiBind::Find<UImage>(*this, TEXT("GradeBand")), SetBrushTintColor);
	UI_BIND(Model, NameColor, UiBind::Find<UTextBlock>(*this, TEXT("KindText")), SetColorAndOpacity);
	UI_BIND(Model, GradeName, UiBind::Find<UTextBlock>(*this, TEXT("KindText")), SetText);
	UiBind::Find<UMmoItemSlotWidget>(*this, TEXT("PictureTile"))->Show(Model.GetPicture());
	UI_BIND(Model, Info, UiBind::Find<UTextBlock>(*this, TEXT("InfoText")), SetText);
	UI_BIND(Model, Stats, UiBind::Find<UTextBlock>(*this, TEXT("StatsText")), SetText);
	UI_BIND(Model, StatsVisibility, UiBind::Find<UTextBlock>(*this, TEXT("StatsText")), SetVisibility);
	UI_BIND(Model, Warning, UiBind::Find<UTextBlock>(*this, TEXT("WarnText")), SetText);
	UI_BIND(Model, WarningVisibility, UiBind::Find<UTextBlock>(*this, TEXT("WarnText")), SetVisibility);
	UI_BIND(Model, Description, UiBind::Find<UTextBlock>(*this, TEXT("DescText")), SetText);
	UI_BIND(Model, EquipVisibility, EquipButton, SetVisibility);
	UI_BIND(Model, EquipLabel, EquipButton, SetLabel);
	UI_BIND(Model, bEquipAllowed, EquipButton, SetAllowed);
	UI_BIND(Model, bEquipWaiting, EquipButton, SetWaiting);
	UI_BIND(Model, EnchantVisibility, EnchantButton, SetVisibility);
	UI_BIND(Model, UseVisibility, UseButton, SetVisibility);
	UI_BIND(Model, bUseWaiting, UseButton, SetWaiting);
	UI_BIND(Model, QuickslotVisibility, UiBind::Find<UMmoTextBlock>(*this, TEXT("QuickslotTitle")), SetVisibility);
	UI_BIND(Model, QuickslotVisibility, SlotBar, SetVisibility);
	UI_BIND(Model, DropVisibility, DropButton, SetVisibility);
	UI_BIND(Model, bDropWaiting, DropButton, SetWaiting);
}
