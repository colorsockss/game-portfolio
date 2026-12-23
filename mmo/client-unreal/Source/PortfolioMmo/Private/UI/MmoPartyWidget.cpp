#include "UI/MmoPartyWidget.h"

#include "Components/HorizontalBox.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "UI/MmoTextBlock.h"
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
	CloseButton->OnClicked().AddWeakLambda(this, [this] { GetOwningLocalPlayer()->GetSubsystem<UMmoUiManager>()->Close(MmoScreen::EScreen::Party); });
}

void UMmoPartyWidget::Bind(UMmoPartyViewModel& Model)
{
	Model.RemoveAllFieldValueChangedDelegates(this);
	MMO_BIND(Model, EmptyVisibility, MmoBind::Find<UMmoTextBlock>(*this, TEXT("EmptyText")), SetVisibility);
	MMO_BIND(Model, LeaveVisibility, LeaveButton, SetVisibility);
}

void UMmoPartyWidget::Bind(UMmoPartyRowViewModel& Model, int32 Index)
{
	Model.RemoveAllFieldValueChangedDelegates(this);
	MMO_BIND(Model, Visibility, MmoBind::Find<UHorizontalBox>(*this, *FString::Printf(TEXT("Member%dRow"), Index)), SetVisibility);
	MMO_BIND(Model, Name, MmoBind::Find<UTextBlock>(*this, *FString::Printf(TEXT("Member%dText"), Index)), SetText);
	MMO_BIND(Model, Detail, MmoBind::Find<UTextBlock>(*this, *FString::Printf(TEXT("Member%dDetail"), Index)), SetText);
	MMO_BIND(Model, HpPercent, MmoBind::Find<UProgressBar>(*this, *FString::Printf(TEXT("Member%dHpBar"), Index)), SetPercent);
	MMO_BIND(Model, HpText, MmoBind::Find<UTextBlock>(*this, *FString::Printf(TEXT("Member%dHpText"), Index)), SetText);
	MMO_BIND(Model, KickVisibility, MmoBind::Find<UMmoButtonWidget>(*this, *FString::Printf(TEXT("Member%dKick"), Index)), SetVisibility);
}
