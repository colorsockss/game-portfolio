#include "UI/MmoItemDetailWidget.h"

#include "Engine/LocalPlayer.h"
#include "UI/MmoButtonWidget.h"
#include "UI/MmoQuickslotBarWidget.h"
#include "UI/MmoUiManager.h"
#include "UI/ViewModels/MmoItemDetailViewModel.h"

void UMmoItemDetailWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	Detail = GetOwningLocalPlayer()->GetSubsystem<UMmoUiManager>()->ViewModel<UMmoItemDetailViewModel>();
	UMmoViewModel::SetOn(*this, *Detail);
	UseButton->OnClicked.AddDynamic(this, &UMmoItemDetailWidget::HandleUseClicked);
	SlotBar->OnPicked.AddWeakLambda(this, [this](int32 Index) { Detail->SetQuickslot(Index); });
	DropButton->OnClicked.AddDynamic(this, &UMmoItemDetailWidget::HandleDropClicked);
	EquipButton->OnClicked.AddDynamic(this, &UMmoItemDetailWidget::HandleEquipClicked);
	EnchantButton->OnClicked.AddDynamic(this, &UMmoItemDetailWidget::HandleEnchantClicked);
	CloseButton->OnClicked.AddDynamic(this, &UMmoItemDetailWidget::HandleCloseClicked);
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
