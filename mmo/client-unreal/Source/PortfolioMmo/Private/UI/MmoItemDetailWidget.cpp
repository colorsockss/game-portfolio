#include "UI/MmoItemDetailWidget.h"

#include "Components/TextBlock.h"
#include "UI/MmoTextBlock.h"
#include "Engine/LocalPlayer.h"
#include "UI/MmoButtonWidget.h"
#include "UI/MmoQuickslotBarWidget.h"
#include "UI/MmoUiManager.h"
#include "UI/ViewModels/MmoItemDetailViewModel.h"

void UMmoItemDetailWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	Detail = GetOwningLocalPlayer()->GetSubsystem<UMmoUiManager>()->ViewModel<UMmoItemDetailViewModel>();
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
	MMO_BIND(Model, Name, MmoBind::Find<UTextBlock>(*this, TEXT("NameText")), SetText);
	MMO_BIND(Model, NameColor, MmoBind::Find<UTextBlock>(*this, TEXT("NameText")), SetColorAndOpacity);
	MMO_BIND(Model, Info, MmoBind::Find<UTextBlock>(*this, TEXT("InfoText")), SetText);
	MMO_BIND(Model, Stats, MmoBind::Find<UTextBlock>(*this, TEXT("StatsText")), SetText);
	MMO_BIND(Model, StatsVisibility, MmoBind::Find<UTextBlock>(*this, TEXT("StatsText")), SetVisibility);
	MMO_BIND(Model, Warning, MmoBind::Find<UTextBlock>(*this, TEXT("WarnText")), SetText);
	MMO_BIND(Model, WarningVisibility, MmoBind::Find<UTextBlock>(*this, TEXT("WarnText")), SetVisibility);
	MMO_BIND(Model, Description, MmoBind::Find<UTextBlock>(*this, TEXT("DescText")), SetText);
	MMO_BIND(Model, EquipVisibility, EquipButton, SetVisibility);
	MMO_BIND(Model, EquipLabel, EquipButton, SetLabel);
	MMO_BIND(Model, bEquipAllowed, EquipButton, SetAllowed);
	MMO_BIND(Model, bEquipWaiting, EquipButton, SetWaiting);
	MMO_BIND(Model, EnchantVisibility, EnchantButton, SetVisibility);
	MMO_BIND(Model, UseVisibility, UseButton, SetVisibility);
	MMO_BIND(Model, bUseWaiting, UseButton, SetWaiting);
	MMO_BIND(Model, QuickslotVisibility, MmoBind::Find<UMmoTextBlock>(*this, TEXT("QuickslotTitle")), SetVisibility);
	MMO_BIND(Model, QuickslotVisibility, SlotBar, SetVisibility);
	MMO_BIND(Model, DropVisibility, DropButton, SetVisibility);
	MMO_BIND(Model, bDropWaiting, DropButton, SetWaiting);
}
