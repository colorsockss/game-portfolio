#include "UI/MmoEnchantWidget.h"
#include "Screen/MmoScreens.h"

#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Components/TileView.h"
#include "Engine/LocalPlayer.h"
#include "UI/MmoBand.h"
#include "UI/MmoButtonWidget.h"
#include "UiScreenManager.h"
#include "UI/ViewModels/MmoItemSlotViewModel.h"
#include "UI/ViewModels/MmoTradeViewModels.h"

void UMmoEnchantWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	UUiScreenManager* Ui = GetOwningLocalPlayer()->GetSubsystem<UUiScreenManager>();
	UMmoEnchantViewModel* Model = Ui->ViewModel<UMmoEnchantViewModel>();
	Bind(*Model);
	const auto On = [this](const TCHAR* Name, TFunction<void()> Do)
	{
		UiBind::Find<UMmoButtonWidget>(*this, Name)->OnClicked().AddWeakLambda(this, [Do = MoveTemp(Do)] { Do(); });
	};
	Targets->OnItemClicked().AddWeakLambda(Model, [Model](UObject* Item) { Model->Pick(*CastChecked<UMmoItemSlotViewModel>(Item)); });
	On(TEXT("LessButton"), [Model] { Model->AddGoal(-1); });
	On(TEXT("MoreButton"), [Model] { Model->AddGoal(1); });
	On(TEXT("GoButton"), [Model] { Model->Go(); });
	On(TEXT("CloseButton"), [Ui] { Ui->Close(MmoScreen::EScreen::Enchant); });
}

void UMmoEnchantWidget::NativeDestruct()
{
	// 테스트는 로컬 플레이어 없이 위젯만 만든다.
	if (const ULocalPlayer* Player = GetOwningLocalPlayer())
	{
		Player->GetSubsystem<UUiScreenManager>()->ViewModel<UMmoEnchantViewModel>()->Stop();
	}
	Super::NativeDestruct();
}

void UMmoEnchantWidget::Bind(UMmoEnchantViewModel& Model)
{
	Model.RemoveAllFieldValueChangedDelegates(this);
	MmoBand::Bind(*this, Model.GetBand(), { TEXT("NameText"), TEXT("StepText") });
	const auto Text = [this](const TCHAR* Name) { return UiBind::Find<UTextBlock>(*this, Name); };
	UI_BIND(Model, Targets, Targets, SetListItems);
	UI_BIND(Model, Picture, UiBind::Find<UImage>(*this, TEXT("PictureImage")), SetBrush);
	UI_BIND(Model, ScrollPicture, UiBind::Find<UImage>(*this, TEXT("ScrollImage")), SetBrush);
	UI_BIND(Model, Scrolls, Text(TEXT("ScrollText")), SetText);
	UI_BIND(Model, ScrollsColor, Text(TEXT("ScrollText")), SetColorAndOpacity);
	UI_BIND(Model, Name, Text(TEXT("NameText")), SetText);
	UI_BIND(Model, Step, Text(TEXT("StepText")), SetText);
	UI_BIND(Model, StatNames, Text(TEXT("StatNamesText")), SetText);
	UI_BIND(Model, StatsNow, Text(TEXT("StatsNowText")), SetText);
	UI_BIND(Model, StatsNext, Text(TEXT("StatsNextText")), SetText);
	UI_BIND(Model, Chance, Text(TEXT("ChanceText")), SetText);
	UI_BIND(Model, Risk, Text(TEXT("RiskText")), SetText);
	UI_BIND(Model, GoalText, Text(TEXT("GoalText")), SetText);
	UI_BIND(Model, ChoiceVisibility, UiBind::Find<UWidget>(*this, TEXT("ChoiceBox")), SetVisibility);
	UI_BIND(Model, ChoiceVisibility, UiBind::Find<UWidget>(*this, TEXT("StepBox")), SetVisibility);
	UI_BIND(Model, GoLabel, GoButton, SetLabel);
	UI_BIND(Model, bGoAllowed, GoButton, SetAllowed);
	using FFields = UMmoEnchantViewModel::FFieldNotificationClassDescriptor;
	UiBind::To(*this, Model, FFields::Level, [this, &Model]
	{
		// 막대의 칸: 이룬 단계는 금색, 다음 단계는 옅은 금색이다.
		for (int32 Index = 0; Index < 9; ++Index)
		{
			UiBind::Find<UImage>(*this, *FString::Printf(TEXT("Step%d"), Index))->SetColorAndOpacity(
				Index < Model.Level ? FLinearColor(1.f, .70f, .30f) : Index == Model.Level ? FLinearColor(.36f, .27f, .13f) : FLinearColor(.045f, .045f, .05f));
		}
	});
}
