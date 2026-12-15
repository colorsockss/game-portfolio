#include "UI/MmoDeathWidget.h"

#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Misc/CommandLine.h"
#include "TimerManager.h"
#include "UI/MmoButtonWidget.h"
#include "UI/MmoUiManager.h"
#include "UI/ViewModels/MmoMenuViewModels.h"

void UMmoDeathWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	UMmoDeathViewModel* ViewModel = GetOwningLocalPlayer()->GetSubsystem<UMmoUiManager>()->ViewModel<UMmoDeathViewModel>();
	UMmoViewModel::SetOn(*this, *ViewModel);
	ReviveButton->OnClickedNative.AddUObject(ViewModel, &UMmoDeathViewModel::Revive);
}

void UMmoDeathWidget::NativeConstruct()
{
	Super::NativeConstruct();
	UMmoDeathViewModel* ViewModel = GetOwningLocalPlayer()->GetSubsystem<UMmoUiManager>()->ViewModel<UMmoDeathViewModel>();
	ViewModel->Open();
	// 개발용: -MmoRevive면 3초 뒤에 부활을 누른다(클릭 없이 부활을 확인).
	if (FParse::Param(FCommandLine::Get(), TEXT("MmoRevive")))
	{
		FTimerHandle Timer;
		GetWorld()->GetTimerManager().SetTimer(Timer, FTimerDelegate::CreateUObject(ViewModel, &UMmoDeathViewModel::Revive), 3.0f, false);
	}
}
