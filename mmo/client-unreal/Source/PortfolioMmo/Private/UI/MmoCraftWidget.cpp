#include "UI/MmoCraftWidget.h"
#include "Screen/MmoScreens.h"

#include "Components/HorizontalBox.h"
#include "Components/Image.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/TileView.h"
#include "Engine/LocalPlayer.h"
#include "UI/MmoBand.h"
#include "UI/MmoButtonWidget.h"
#include "UI/MmoHudTrim.h"
#include "UiScreenManager.h"
#include "UI/ViewModels/MmoItemSlotViewModel.h"
#include "UI/ViewModels/MmoTradeViewModels.h"

void UMmoCraftWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	UUiScreenManager* Ui = GetOwningLocalPlayer()->GetSubsystem<UUiScreenManager>();
	UMmoCraftViewModel* Model = Ui->ViewModel<UMmoCraftViewModel>();
	Bind(*Model);
	const auto On = [this](const TCHAR* Name, TFunction<void()> Do)
	{
		UiBind::Find<UMmoButtonWidget>(*this, Name)->OnClicked().AddWeakLambda(this, [Do = MoveTemp(Do)] { Do(); });
	};
	RecipeList->OnItemClicked().AddWeakLambda(Model, [Model](UObject* Item) { Model->Pick(CastChecked<UMmoItemSlotViewModel>(Item)->SlotIndex); });
	for (int32 Index = 0; Index < 5; ++Index)
	{
		On(*FString::Printf(TEXT("Tab%d"), Index), [Model, Index] { Model->PickTab(Index); });
	}
	On(TEXT("ReadyButton"), [Model] { Model->ToggleReady(); });
	On(TEXT("MineButton"), [Model] { Model->ToggleMine(); });
	On(TEXT("LessButton"), [Model] { Model->AddCount(-1); });
	On(TEXT("MoreButton"), [Model] { Model->AddCount(1); });
	On(TEXT("MaxButton"), [Model] { Model->MaxCount(); });
	On(TEXT("ActButton"), [Model] { Model->Act(); });
	On(TEXT("CloseButton"), [Ui] { Ui->Close(MmoScreen::EScreen::Craft); });
}

void UMmoCraftWidget::NativeConstruct()
{
	Super::NativeConstruct();
	GetOwningLocalPlayer()->GetSubsystem<UUiScreenManager>()->ViewModel<UMmoCraftViewModel>()->Open();
}

void UMmoCraftWidget::Bind(UMmoCraftViewModel& Model)
{
	Model.RemoveAllFieldValueChangedDelegates(this);
	MmoBand::Bind(*this, Model.GetBand(), { TEXT("ResultText"), TEXT("DetailText") });
	const auto Text = [this](const TCHAR* Name) { return UiBind::Find<UTextBlock>(*this, Name); };
	const auto Button = [this](const TCHAR* Name) { return UiBind::Find<UMmoButtonWidget>(*this, Name); };
	UI_BIND(Model, Recipes, RecipeList, SetListItems);
	UI_BIND(Model, Materials, MaterialList, SetListItems);
	UI_BIND(Model, Empty, Text(TEXT("EmptyText")), SetText);
	UI_BIND(Model, Gold, Text(TEXT("GoldText")), SetText);
	UI_BIND(Model, Result, Text(TEXT("ResultText")), SetText);
	UI_BIND(Model, Stats, Text(TEXT("StatsText")), SetText);
	UI_BIND(Model, Picture, UiBind::Find<UImage>(*this, TEXT("PictureImage")), SetBrush);
	UI_BIND(Model, Notice, Text(TEXT("NoticeText")), SetText);
	UI_BIND(Model, Cost, Text(TEXT("CostText")), SetText);
	UI_BIND(Model, CostColor, Text(TEXT("CostText")), SetColorAndOpacity);
	UI_BIND(Model, Time, Text(TEXT("TimeText")), SetText);
	UI_BIND(Model, WorkVisibility, UiBind::Find<USizeBox>(*this, TEXT("WorkBarSize")), SetVisibility);
	UI_BIND(Model, ActLabel, ActButton, SetLabel);
	UI_BIND(Model, bActAllowed, ActButton, SetAllowed);
	UI_BIND(Model, bActWaiting, ActButton, SetWaiting);
	UI_BIND(Model, bReadyOnly, Button(TEXT("ReadyButton")), SetSelected);
	UI_BIND(Model, bMineOnly, Button(TEXT("MineButton")), SetSelected);
	using FFields = UMmoCraftViewModel::FFieldNotificationClassDescriptor;
	UiBind::To(*this, Model, FFields::WorkPercent, [this, &Model]
	{
		UiBind::Find<UProgressBar>(*this, TEXT("WorkBar"))->SetPercent(Model.WorkPercent);
		UiBind::Find<UMmoHudTrim>(*this, TEXT("AltarBurst"))->SetCharge(Model.WorkPercent);
	});
	UiBind::To(*this, Model, FFields::Tab, [&Model, Button]
	{
		for (int32 Index = 0; Index < 5; ++Index)
		{
			Button(*FString::Printf(TEXT("Tab%d"), Index))->SetSelected(Index == Model.Tab);
		}
	});
	UiBind::To(*this, Model, FFields::Detail, [&Model, Text]
	{
		Text(TEXT("DetailText"))->SetText(Model.Detail);
		Text(TEXT("DetailText"))->SetVisibility(Model.Detail.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	});
	UiBind::To(*this, Model, FFields::Count, [&Model, Text] { Text(TEXT("CountText"))->SetText(FText::AsNumber(Model.Count)); });
	UiBind::To(*this, Model, FFields::Grades, [this, &Model, Text]
	{
		UiBind::Find<UHorizontalBox>(*this, TEXT("GradesLine"))->SetVisibility(Model.Grades.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
		for (int32 Index = 0; Index < Model.Grades.Num(); ++Index)
		{
			Text(*FString::Printf(TEXT("Grade%d"), Index))->SetText(Model.Grades[Index]);
		}
	});
}
