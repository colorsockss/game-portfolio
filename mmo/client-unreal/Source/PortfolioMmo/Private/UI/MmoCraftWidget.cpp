#include "UI/MmoCraftWidget.h"

#include "Components/HorizontalBox.h"
#include "Components/Image.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/TileView.h"
#include "Engine/LocalPlayer.h"
#include "UI/MmoButtonWidget.h"
#include "UI/MmoUiManager.h"
#include "UI/ViewModels/MmoItemSlotViewModel.h"
#include "UI/ViewModels/MmoTradeViewModels.h"

void UMmoCraftWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	UMmoUiManager* Ui = GetOwningLocalPlayer()->GetSubsystem<UMmoUiManager>();
	UMmoCraftViewModel* Model = Ui->ViewModel<UMmoCraftViewModel>();
	Bind(*Model);
	const auto On = [this](const TCHAR* Name, TFunction<void()> Do)
	{
		MmoBind::Find<UMmoButtonWidget>(*this, Name)->OnClicked().AddWeakLambda(this, [Do = MoveTemp(Do)] { Do(); });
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
	GetOwningLocalPlayer()->GetSubsystem<UMmoUiManager>()->ViewModel<UMmoCraftViewModel>()->Open();
}

void UMmoCraftWidget::Bind(UMmoCraftViewModel& Model)
{
	Model.RemoveAllFieldValueChangedDelegates(this);
	BindBand(Model.GetBand());
	const auto Text = [this](const TCHAR* Name) { return MmoBind::Find<UTextBlock>(*this, Name); };
	const auto Button = [this](const TCHAR* Name) { return MmoBind::Find<UMmoButtonWidget>(*this, Name); };
	MMO_BIND(Model, Recipes, RecipeList, SetListItems);
	MMO_BIND(Model, Materials, MaterialList, SetListItems);
	MMO_BIND(Model, Empty, Text(TEXT("EmptyText")), SetText);
	MMO_BIND(Model, Gold, Text(TEXT("GoldText")), SetText);
	MMO_BIND(Model, Result, Text(TEXT("ResultText")), SetText);
	MMO_BIND(Model, Stats, Text(TEXT("StatsText")), SetText);
	MMO_BIND(Model, Picture, MmoBind::Find<UImage>(*this, TEXT("PictureImage")), SetBrush);
	MMO_BIND(Model, Notice, Text(TEXT("NoticeText")), SetText);
	MMO_BIND(Model, Cost, Text(TEXT("CostText")), SetText);
	MMO_BIND(Model, CostColor, Text(TEXT("CostText")), SetColorAndOpacity);
	MMO_BIND(Model, Time, Text(TEXT("TimeText")), SetText);
	MMO_BIND(Model, WorkVisibility, MmoBind::Find<USizeBox>(*this, TEXT("WorkBarSize")), SetVisibility);
	MMO_BIND(Model, WorkPercent, MmoBind::Find<UProgressBar>(*this, TEXT("WorkBar")), SetPercent);
	MMO_BIND(Model, ActLabel, ActButton, SetLabel);
	MMO_BIND(Model, bActAllowed, ActButton, SetAllowed);
	MMO_BIND(Model, bActWaiting, ActButton, SetWaiting);
	MMO_BIND(Model, bReadyOnly, Button(TEXT("ReadyButton")), SetSelected);
	MMO_BIND(Model, bMineOnly, Button(TEXT("MineButton")), SetSelected);
	using FFields = UMmoCraftViewModel::FFieldNotificationClassDescriptor;
	MmoBind::To(*this, Model, FFields::Tab, [&Model, Button]
	{
		for (int32 Index = 0; Index < 5; ++Index)
		{
			Button(*FString::Printf(TEXT("Tab%d"), Index))->SetSelected(Index == Model.Tab);
		}
	});
	MmoBind::To(*this, Model, FFields::Detail, [&Model, Text]
	{
		Text(TEXT("DetailText"))->SetText(Model.Detail);
		Text(TEXT("DetailText"))->SetVisibility(Model.Detail.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	});
	MmoBind::To(*this, Model, FFields::Count, [&Model, Text] { Text(TEXT("CountText"))->SetText(FText::AsNumber(Model.Count)); });
	MmoBind::To(*this, Model, FFields::Grades, [this, &Model, Text]
	{
		MmoBind::Find<UHorizontalBox>(*this, TEXT("GradesLine"))->SetVisibility(Model.Grades.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
		for (int32 Index = 0; Index < Model.Grades.Num(); ++Index)
		{
			Text(*FString::Printf(TEXT("Grade%d"), Index))->SetText(Model.Grades[Index]);
		}
	});
}
