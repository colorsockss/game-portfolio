#include "UiViewModel.h"

FDelegateHandle UUiViewModel::AddFieldValueChangedDelegate(UE::FieldNotification::FFieldId FieldId, FFieldValueChangedDelegate Delegate)
{
	return FieldId.IsValid() ? Delegates.Add(this, FieldId, MoveTemp(Delegate)) : FDelegateHandle();
}

bool UUiViewModel::RemoveFieldValueChangedDelegate(UE::FieldNotification::FFieldId FieldId, FDelegateHandle Handle)
{
	return FieldId.IsValid() && Handle.IsValid() && Delegates.RemoveFrom(this, FieldId, Handle).bRemoved;
}

int32 UUiViewModel::RemoveAllFieldValueChangedDelegates(FDelegateUserObjectConst UserObject)
{
	return UserObject ? Delegates.RemoveAll(this, UserObject).RemoveCount : 0;
}

int32 UUiViewModel::RemoveAllFieldValueChangedDelegates(UE::FieldNotification::FFieldId FieldId, FDelegateUserObjectConst UserObject)
{
	return FieldId.IsValid() && UserObject ? Delegates.RemoveAll(this, FieldId, UserObject).RemoveCount : 0;
}

const UE::FieldNotification::IClassDescriptor& UUiViewModel::GetFieldNotificationDescriptor() const
{
	static FFieldNotificationClassDescriptor Descriptor;
	return Descriptor;
}

void UUiViewModel::BroadcastFieldValueChanged(UE::FieldNotification::FFieldId FieldId)
{
	if (FieldId.IsValid())
	{
		Delegates.Broadcast(this, FieldId);
	}
}

bool UUiViewModel::SetText(FText& Value, const FText& NewValue, UE::FieldNotification::FFieldId FieldId)
{
	if (Value.EqualTo(NewValue))
	{
		return false;
	}
	Value = NewValue;
	BroadcastFieldValueChanged(FieldId);
	return true;
}
