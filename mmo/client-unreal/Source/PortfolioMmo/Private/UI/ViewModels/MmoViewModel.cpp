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

void UMmoRequestViewModel::Refresh(UMmoSession& InSession)
{
	if (PendingRequest != 0 && !InSession.Inventory().IsWaiting(PendingRequest))
	{
		ForgetRequest();
	}
	RefreshView(InSession);
}

bool UMmoRequestViewModel::Request(TFunctionRef<portfolio::mmo::Packet(MmoWorld::FInventory&)> Build)
{
	if (IsWaiting())
	{
		return false;
	}
	UMmoSession& Net = Session();
	Net.Send(Build(Net.Inventory()));
	PendingRequest = Net.Inventory().RequestId();
	return true;
}

void UMmoRequestViewModel::ForgetRequest()
{
	PendingRequest = 0;
	OnSettled();
}

void UMmoRequestViewModel::AskCount(const FText& Title, uint32 Max, TFunction<void(uint32)> Send, uint32 UnitPrice)
{
	if (Max <= 1)
	{
		if (Max == 1)
		{
			Send(1);
		}
		return;
	}
	Flow().Quantity(Title, static_cast<int32>(FMath::Min<uint32>(Max, MAX_int32)), [Self = TWeakObjectPtr<UMmoRequestViewModel>(this), Send = MoveTemp(Send)](int32 Chosen)
	{
		if (Self.IsValid() && Chosen > 0)
		{
			Send(static_cast<uint32>(Chosen));
		}
	}, UnitPrice);
}
