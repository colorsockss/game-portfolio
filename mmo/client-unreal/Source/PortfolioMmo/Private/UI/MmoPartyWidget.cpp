#include "UI/MmoPartyWidget.h"
#include "Screen/MmoScreens.h"

#include "Components/HorizontalBox.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "UI/MmoTextBlock.h"
#include "Blueprint/WidgetTree.h"
#include "Engine/LocalPlayer.h"
#include "Protocol/MmoPackets.h"
#include "UI/MmoButtonWidget.h"
#include "UiScreenManager.h"
#include "UI/ViewModels/MmoPartyViewModel.h"

int32 UMmoPartyWidget::MaxMembers()
{
	return portfolio::mmo::CONSTANT_MAX_PARTY_SIZE;
}

void UMmoPartyWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	UMmoPartyViewModel* ViewModel = GetOwningLocalPlayer()->GetSubsystem<UUiScreenManager>()->ViewModel<UMmoPartyViewModel>();
	Bind(*ViewModel);
	for (int32 Index = 0; Index < ViewModel->GetRows().Num(); ++Index)
	{
		Bind(*ViewModel->GetRows()[Index], Index);
		if (UMmoButtonWidget* Kick = WidgetTree->FindWidget<UMmoButtonWidget>(*KickName(Index)))
		{
			Kick->OnClicked().AddUObject(ViewModel->GetRows()[Index].Get(), &UMmoPartyRowViewModel::Kick);
		}
	}
	LeaveButton->OnClicked().AddUObject(ViewModel, &UMmoPartyViewModel::Leave);
	CloseButton->OnClicked().AddWeakLambda(this, [this] { GetOwningLocalPlayer()->GetSubsystem<UUiScreenManager>()->Close(MmoScreen::EScreen::Party); });
}

void UMmoPartyWidget::Bind(UMmoPartyViewModel& Model)
{
	Model.RemoveAllFieldValueChangedDelegates(this);
	UI_BIND(Model, EmptyVisibility, UiBind::Find<UMmoTextBlock>(*this, TEXT("EmptyText")), SetVisibility);
	UI_BIND(Model, EmptyVisibility, UiBind::Find<UWidget>(*this, TEXT("EmptySignSize")), SetVisibility);
	UI_BIND(Model, LeaveVisibility, LeaveButton, SetVisibility);
}

void UMmoPartyWidget::Bind(UMmoPartyRowViewModel& Model, int32 Index)
{
	Model.RemoveAllFieldValueChangedDelegates(this);
	UI_BIND(Model, Visibility, UiBind::Find<UHorizontalBox>(*this, *FString::Printf(TEXT("Member%dRow"), Index)), SetVisibility);
	UI_BIND(Model, Name, UiBind::Find<UTextBlock>(*this, *FString::Printf(TEXT("Member%dText"), Index)), SetText);
	UI_BIND(Model, Detail, UiBind::Find<UTextBlock>(*this, *FString::Printf(TEXT("Member%dDetail"), Index)), SetText);
	UI_BIND(Model, HpPercent, UiBind::Find<UProgressBar>(*this, *FString::Printf(TEXT("Member%dHpBar"), Index)), SetPercent);
	UI_BIND(Model, HpText, UiBind::Find<UTextBlock>(*this, *FString::Printf(TEXT("Member%dHpText"), Index)), SetText);
	UI_BIND(Model, KickVisibility, UiBind::Find<UMmoButtonWidget>(*this, *FString::Printf(TEXT("Member%dKick"), Index)), SetVisibility);
}
