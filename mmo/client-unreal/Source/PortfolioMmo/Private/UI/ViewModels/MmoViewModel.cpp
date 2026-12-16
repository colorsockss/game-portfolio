#include "UI/ViewModels/MmoViewModel.h"

#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Game/MmoCueSubsystem.h"
#include "Game/MmoPlayerController.h"
#include "Net/MmoConnection.h"
#include "Net/MmoSession.h"
#include "UI/MmoText.h"
#include "UI/MmoUiManager.h"

FDelegateHandle UMmoViewModel::AddFieldValueChangedDelegate(UE::FieldNotification::FFieldId FieldId, FFieldValueChangedDelegate Delegate)
{
	return FieldId.IsValid() ? Delegates.Add(this, FieldId, MoveTemp(Delegate)) : FDelegateHandle();
}

bool UMmoViewModel::RemoveFieldValueChangedDelegate(UE::FieldNotification::FFieldId FieldId, FDelegateHandle Handle)
{
	return FieldId.IsValid() && Handle.IsValid() && Delegates.RemoveFrom(this, FieldId, Handle).bRemoved;
}

int32 UMmoViewModel::RemoveAllFieldValueChangedDelegates(FDelegateUserObjectConst UserObject)
{
	return UserObject ? Delegates.RemoveAll(this, UserObject).RemoveCount : 0;
}

int32 UMmoViewModel::RemoveAllFieldValueChangedDelegates(UE::FieldNotification::FFieldId FieldId, FDelegateUserObjectConst UserObject)
{
	return FieldId.IsValid() && UserObject ? Delegates.RemoveAll(this, FieldId, UserObject).RemoveCount : 0;
}

const UE::FieldNotification::IClassDescriptor& UMmoViewModel::GetFieldNotificationDescriptor() const
{
	static FFieldNotificationClassDescriptor Descriptor;
	return Descriptor;
}

void UMmoViewModel::BroadcastFieldValueChanged(UE::FieldNotification::FFieldId FieldId)
{
	if (FieldId.IsValid())
	{
		Delegates.Broadcast(this, FieldId);
	}
}

UMmoUiManager& UMmoViewModel::Ui() const
{
	return *GetTypedOuter<UMmoUiManager>();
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

bool UMmoViewModel::SetText(FText& Value, const FText& NewValue, UE::FieldNotification::FFieldId FieldId)
{
	if (Value.EqualTo(NewValue))
	{
		return false;
	}
	Value = NewValue;
	BroadcastFieldValueChanged(FieldId);
	return true;
}
