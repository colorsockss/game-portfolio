#include "UI/ViewModels/MmoViewModel.h"

#include "Blueprint/UserWidget.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Game/MmoCueSubsystem.h"
#include "Game/MmoPlayerController.h"
#include "MVVMSubsystem.h"
#include "Net/MmoConnection.h"
#include "Net/MmoSession.h"
#include "UI/MmoText.h"
#include "UI/MmoUiManager.h"
#include "View/MVVMView.h"

namespace
{
	void Set(UUserWidget& Widget, FName Name, UMmoViewModel* ViewModel)
	{
		UMVVMView* View = UMVVMSubsystem::GetViewFromUserWidget(&Widget);
		if (!View)
		{
			UE_LOG(LogMmoNet, Error, TEXT("%s has no viewmodel. Run the MmoCreateWidgets commandlet."), *Widget.GetClass()->GetName());
		}
		else if (!View->SetViewModel(Name, TScriptInterface<INotifyFieldValueChanged>(ViewModel)))
		{
			UE_LOG(LogMmoNet, Error, TEXT("%s did not take the viewmodel %s."), *Widget.GetClass()->GetName(), *Name.ToString());
		}
	}
}

FName UMmoViewModel::SlotName(const UClass* Class, int32 Index)
{
	return Index == INDEX_NONE ? Class->GetFName() : FName(*FString::Printf(TEXT("%s%d"), *Class->GetName(), Index));
}

void UMmoViewModel::SetOn(UUserWidget& Widget, UMmoViewModel& ViewModel, int32 Index)
{
	Set(Widget, SlotName(ViewModel.GetClass(), Index), &ViewModel);
}

void UMmoViewModel::ClearOn(UUserWidget& Widget, const UClass* Class, int32 Index)
{
	Set(Widget, SlotName(Class, Index), nullptr);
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
