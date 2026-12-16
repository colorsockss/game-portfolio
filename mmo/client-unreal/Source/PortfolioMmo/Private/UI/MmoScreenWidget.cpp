#include "UI/MmoScreenWidget.h"

#include "Engine/LocalPlayer.h"
#include "InputAction.h"
#include "UI/MmoUiManager.h"

UMmoScreenWidget::UMmoScreenWidget()
{
	bAutoActivate = true;
	bIsBackHandler = true;
}

TOptional<FUIInputConfig> UMmoScreenWidget::GetDesiredInputConfig() const
{
	const ULocalPlayer* Player = GetOwningLocalPlayer();
	const UMmoUiManager* Manager = Player ? Player->GetSubsystem<UMmoUiManager>() : nullptr;
	return Manager ? Manager->InputConfig() : TOptional<FUIInputConfig>();
}

bool UMmoScreenWidget::NativeOnHandleBackAction()
{
	// 닫을지, 대상을 풀지, 설정을 열지는 표가 정한다. 여기서 스스로 꺼지지 않는다.
	if (UMmoUiManager* Manager = GetOwningLocalPlayer() ? GetOwningLocalPlayer()->GetSubsystem<UMmoUiManager>() : nullptr)
	{
		Manager->Back();
	}
	return true;
}

UMmoUiInputData::UMmoUiInputData()
{
	EnhancedInputBackAction = CreateDefaultSubobject<UInputAction>(TEXT("Back"));
}
