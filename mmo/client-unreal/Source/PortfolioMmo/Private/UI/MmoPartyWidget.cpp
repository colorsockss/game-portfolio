#include "UI/MmoPartyWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Engine/LocalPlayer.h"
#include "Protocol/MmoPackets.h"
#include "UI/MmoButtonWidget.h"
#include "UI/MmoUiManager.h"
#include "UI/ViewModels/MmoPartyViewModel.h"

int32 UMmoPartyWidget::MaxMembers()
{
	return portfolio::mmo::CONSTANT_MAX_PARTY_SIZE;
}

void UMmoPartyWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	UMmoPartyViewModel* ViewModel = GetOwningLocalPlayer()->GetSubsystem<UMmoUiManager>()->ViewModel<UMmoPartyViewModel>();
	UMmoViewModel::SetOn(*this, *ViewModel);
	for (int32 Index = 0; Index < ViewModel->GetRows().Num(); ++Index)
	{
		UMmoViewModel::SetOn(*this, *ViewModel->GetRows()[Index], Index);
		if (UMmoButtonWidget* Kick = WidgetTree->FindWidget<UMmoButtonWidget>(*KickName(Index)))
		{
			Kick->OnClickedNative.AddUObject(ViewModel->GetRows()[Index].Get(), &UMmoPartyRowViewModel::Kick);
		}
	}
	LeaveButton->OnClickedNative.AddUObject(ViewModel, &UMmoPartyViewModel::Leave);
	CloseButton->OnClickedNative.AddWeakLambda(this, [this] { GetOwningLocalPlayer()->GetSubsystem<UMmoUiManager>()->Close(MmoScreen::EScreen::Party); });
}
