#include "UI/MmoQuickslotBarWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Engine/LocalPlayer.h"
#include "Input/MmoKeys.h"
#include "UI/MmoButtonWidget.h"
#include "UiScreenManager.h"
#include "UI/ViewModels/MmoHudViewModels.h"

void UMmoQuickslotBarWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	const TArray<TObjectPtr<UMmoQuickslotViewModel>>& Cells = GetOwningLocalPlayer()->GetSubsystem<UUiScreenManager>()->ViewModel<UMmoQuickslotsViewModel>()->GetCells();
	for (int32 Index = 0; Index < Cells.Num(); ++Index)
	{
		Bind(*Cells[Index], Index);
		if (UMmoButtonWidget* Slot = WidgetTree->FindWidget<UMmoButtonWidget>(*SlotName(Index)))
		{
			Slot->OnClicked().AddWeakLambda(this, [this, Index] { OnPicked.Broadcast(Index); });
			// 자리의 번호는 HUD의 키와 같다(PC만 보임).
			// 칸이 작아 그림을 테두리까지 채운다.
			Slot->SetHudSlotKey(MmoKeys::Hint(MmoKeys::Slot(Index)), 2.f);
		}
	}
}

void UMmoQuickslotBarWidget::Bind(UMmoQuickslotViewModel& Model, int32 Index)
{
	Model.RemoveAllFieldValueChangedDelegates(this);
	UI_BIND(Model, Icon, UiBind::Find<UMmoButtonWidget>(*this, *FString::Printf(TEXT("Slot%d"), Index)), SetShownIcon);
	// 자리를 고르는 데 수량은 쓰이지 않는다. 작은 칸에서는 번호와 그림을 가리기만 한다.
}
