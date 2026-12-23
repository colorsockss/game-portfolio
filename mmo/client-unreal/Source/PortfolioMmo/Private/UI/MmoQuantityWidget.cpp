#include "UI/MmoQuantityWidget.h"

#include "Components/EditableTextBox.h"
#include "Components/TextBlock.h"
#include "Engine/LocalPlayer.h"
#include "UI/MmoButtonWidget.h"
#include "UiScreenManager.h"
#include "UI/ViewModels/MmoMenuViewModels.h"

void UMmoQuantityWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	UMmoQuantityViewModel* ViewModel = GetOwningLocalPlayer()->GetSubsystem<UUiScreenManager>()->ViewModel<UMmoQuantityViewModel>();
	Bind(*ViewModel);
	MinusTenButton->OnClicked().AddUObject(ViewModel, &UMmoQuantityViewModel::Change, -10);
	MinusOneButton->OnClicked().AddUObject(ViewModel, &UMmoQuantityViewModel::Change, -1);
	PlusOneButton->OnClicked().AddUObject(ViewModel, &UMmoQuantityViewModel::Change, 1);
	PlusTenButton->OnClicked().AddUObject(ViewModel, &UMmoQuantityViewModel::Change, 10);
	// 최대: 최대만큼 더하면 최대에서 멈춘다.
	MaxButton->OnClicked().AddWeakLambda(ViewModel, [ViewModel] { ViewModel->Change(ViewModel->Maximum()); });
	ValueBox->OnTextChanged.AddDynamic(this, &UMmoQuantityWidget::HandleTyped);
	ValueBox->OnTextCommitted.AddDynamic(this, &UMmoQuantityWidget::HandleCommitted);
	OkButton->OnClicked().AddUObject(ViewModel, &UMmoQuantityViewModel::Ok);
	CancelButton->OnClicked().AddUObject(ViewModel, &UMmoQuantityViewModel::Cancel);
}

void UMmoQuantityWidget::HandleTyped(const FText& Text)
{
	GetOwningLocalPlayer()->GetSubsystem<UUiScreenManager>()->ViewModel<UMmoQuantityViewModel>()->Type(Text);
}

void UMmoQuantityWidget::HandleCommitted(const FText& Text, ETextCommit::Type Method)
{
	GetOwningLocalPlayer()->GetSubsystem<UUiScreenManager>()->ViewModel<UMmoQuantityViewModel>()->Settle();
}

void UMmoQuantityWidget::Bind(UMmoQuantityViewModel& Model)
{
	Model.RemoveAllFieldValueChangedDelegates(this);
	UI_BIND(Model, Title, TitleText, SetText);
	UI_BIND(Model, Value, ValueBox, SetText);
	UI_BIND(Model, MaxText, UiBind::Find<UTextBlock>(*this, TEXT("MaxText")), SetText);
	UI_BIND(Model, Total, UiBind::Find<UTextBlock>(*this, TEXT("TotalText")), SetText);
	UI_BIND(Model, TotalVisibility, UiBind::Find<UTextBlock>(*this, TEXT("TotalText")), SetVisibility);
	UI_BIND(Model, bCanDecrease, MinusTenButton, SetAllowed);
	UI_BIND(Model, bCanDecrease, MinusOneButton, SetAllowed);
	UI_BIND(Model, bCanIncrease, PlusOneButton, SetAllowed);
	UI_BIND(Model, bCanIncrease, PlusTenButton, SetAllowed);
	UI_BIND(Model, bCanIncrease, MaxButton, SetAllowed);
}
