#include "UiScreenWidget.h"

#include "Engine/LocalPlayer.h"
#include "InputAction.h"
#include "UiScreenManager.h"

UUiScreenWidget::UUiScreenWidget()
{
	bAutoActivate = true;
	bIsBackHandler = true;
}

TOptional<FUIInputConfig> UUiScreenWidget::GetDesiredInputConfig() const
{
	const ULocalPlayer* Player = GetOwningLocalPlayer();
	const UUiScreenManager* Manager = Player ? Player->GetSubsystem<UUiScreenManager>() : nullptr;
	return Manager ? Manager->InputConfig() : TOptional<FUIInputConfig>();
}

bool UUiScreenWidget::NativeOnHandleBackAction()
{
	// 닫을지, 대상을 풀지, 설정을 열지는 표가 정한다. 여기서 스스로 꺼지지 않는다.
	if (UUiScreenManager* Manager = GetOwningLocalPlayer() ? GetOwningLocalPlayer()->GetSubsystem<UUiScreenManager>() : nullptr)
	{
		Manager->Back();
	}
	return true;
}

UUiInputData::UUiInputData()
{
	EnhancedInputBackAction = CreateDefaultSubobject<UInputAction>(TEXT("Back"));
}
