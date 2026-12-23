#include "UI/MmoEnchantWidget.h"

#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Components/TileView.h"
#include "Engine/LocalPlayer.h"
#include "UI/MmoButtonWidget.h"
#include "UI/MmoUiManager.h"
#include "UI/ViewModels/MmoItemSlotViewModel.h"
#include "UI/ViewModels/MmoTradeViewModels.h"

void UMmoEnchantWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	UMmoUiManager* Ui = GetOwningLocalPlayer()->GetSubsystem<UMmoUiManager>();
	UMmoEnchantViewModel* Model = Ui->ViewModel<UMmoEnchantViewModel>();
	Bind(*Model);
	const auto On = [this](const TCHAR* Name, TFunction<void()> Do)
	{
		MmoBind::Find<UMmoButtonWidget>(*this, Name)->OnClicked().AddWeakLambda(this, [Do = MoveTemp(Do)] { Do(); });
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
		Player->GetSubsystem<UMmoUiManager>()->ViewModel<UMmoEnchantViewModel>()->Stop();
	}
	Super::NativeDestruct();
}

void UMmoEnchantWidget::Bind(UMmoEnchantViewModel& Model)
{
	Model.RemoveAllFieldValueChangedDelegates(this);
	BindBand(Model.GetBand());
	const auto Text = [this](const TCHAR* Name) { return MmoBind::Find<UTextBlock>(*this, Name); };
	MMO_BIND(Model, Targets, Targets, SetListItems);
	MMO_BIND(Model, Picture, MmoBind::Find<UImage>(*this, TEXT("PictureImage")), SetBrush);
	MMO_BIND(Model, ScrollPicture, MmoBind::Find<UImage>(*this, TEXT("ScrollImage")), SetBrush);
	MMO_BIND(Model, Scrolls, Text(TEXT("ScrollText")), SetText);
	MMO_BIND(Model, ScrollsColor, Text(TEXT("ScrollText")), SetColorAndOpacity);
	MMO_BIND(Model, Name, Text(TEXT("NameText")), SetText);
	MMO_BIND(Model, Step, Text(TEXT("StepText")), SetText);
	MMO_BIND(Model, StatNames, Text(TEXT("StatNamesText")), SetText);
	MMO_BIND(Model, StatsNow, Text(TEXT("StatsNowText")), SetText);
	MMO_BIND(Model, StatsNext, Text(TEXT("StatsNextText")), SetText);
	MMO_BIND(Model, Chance, Text(TEXT("ChanceText")), SetText);
	MMO_BIND(Model, Risk, Text(TEXT("RiskText")), SetText);
	MMO_BIND(Model, GoalText, Text(TEXT("GoalText")), SetText);
	MMO_BIND(Model, ChoiceVisibility, MmoBind::Find<UWidget>(*this, TEXT("ChoiceBox")), SetVisibility);
	MMO_BIND(Model, GoLabel, GoButton, SetLabel);
	MMO_BIND(Model, bGoAllowed, GoButton, SetAllowed);
	using FFields = UMmoEnchantViewModel::FFieldNotificationClassDescriptor;
	MmoBind::To(*this, Model, FFields::Level, [this, &Model]
	{
		// 막대의 칸: 이룬 단계는 금색, 다음 단계는 옅은 금색이다.
		for (int32 Index = 0; Index < 9; ++Index)
		{
			MmoBind::Find<UImage>(*this, *FString::Printf(TEXT("Step%d"), Index))->SetColorAndOpacity(
				Index < Model.Level ? FLinearColor(1.f, .70f, .30f) : Index == Model.Level ? FLinearColor(.36f, .27f, .13f) : FLinearColor(.045f, .045f, .05f));
		}
	});
}
