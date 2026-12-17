#include "UI/ViewModels/MmoViewModel.h"

#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Game/MmoCueSubsystem.h"
#include "Game/MmoPlayerController.h"
#include "Net/MmoConnection.h"
#include "Net/MmoSession.h"
#include "UI/MmoText.h"
#include "UI/MmoUiFlow.h"
#include "UiScreenManager.h"

void UMmoViewModel::Update()
{
	Refresh(Session());
}

UUiScreenManager& UMmoViewModel::Ui() const
{
	return *GetTypedOuter<UUiScreenManager>();
}

UMmoUiFlow& UMmoViewModel::Flow() const
{
	return *Ui().GetLocalPlayer()->GetSubsystem<UMmoUiFlow>();
}

UMmoSession& UMmoViewModel::Session() const
{
	return *Ui().GetLocalPlayer()->GetGameInstance()->GetSubsystem<UMmoSession>();
}

AMmoPlayerController* UMmoViewModel::Controller() const
{
	return Cast<AMmoPlayerController>(Ui().GetLocalPlayer()->PlayerController);
}

void UMmoViewModel::PlayUi(EMmoCue Cue) const
{
	const UWorld* World = Ui().GetLocalPlayer()->GetWorld();
	if (UMmoCueSubsystem* Cues = World ? World->GetSubsystem<UMmoCueSubsystem>() : nullptr)
	{
		Cues->PlayUi(Cue);
	}
}

FText UMmoViewModel::Named(const UMmoSession& InSession, const std::string& Key)
{
	return MmoText::Get(&InSession, UTF8_TO_TCHAR(Key.c_str()));
}
