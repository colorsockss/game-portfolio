#include "UI/MmoDeathWidget.h"

#include "Components/TextBlock.h"
#include "Game/MmoDev.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "UI/MmoButtonWidget.h"
#include "UiScreenManager.h"
#include "UI/ViewModels/MmoMenuViewModels.h"

void UMmoDeathWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	UMmoDeathViewModel* ViewModel = GetOwningLocalPlayer()->GetSubsystem<UUiScreenManager>()->ViewModel<UMmoDeathViewModel>();
	Bind(*ViewModel);
	ReviveButton->OnClicked().AddUObject(ViewModel, &UMmoDeathViewModel::Revive);
}

void UMmoDeathWidget::NativeConstruct()
{
	Super::NativeConstruct();
	UMmoDeathViewModel* ViewModel = GetOwningLocalPlayer()->GetSubsystem<UUiScreenManager>()->ViewModel<UMmoDeathViewModel>();
	ViewModel->Open();
	// 개발용: -MmoRevive면 3초 뒤에 부활을 누른다(클릭 없이 부활을 확인).
	if (MmoDev::Has(TEXT("MmoRevive")))
	{
		FTimerHandle Timer;
		GetWorld()->GetTimerManager().SetTimer(Timer, FTimerDelegate::CreateUObject(ViewModel, &UMmoDeathViewModel::Revive), 3.0f, false);
	}
}

void UMmoDeathWidget::Bind(UMmoDeathViewModel& Model)
{
	Model.RemoveAllFieldValueChangedDelegates(this);
	UI_BIND(Model, Penalty, PenaltyText, SetText);
	UI_BIND(Model, ReviveLabel, ReviveButton, SetLabel);
	UI_BIND(Model, bReviveWaiting, ReviveButton, SetWaiting);
}
