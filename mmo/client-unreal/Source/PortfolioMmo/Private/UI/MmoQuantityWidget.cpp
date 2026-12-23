#include "UI/MmoQuantityWidget.h"

#include "Components/EditableTextBox.h"
#include "Components/TextBlock.h"
#include "Engine/LocalPlayer.h"
#include "UI/MmoButtonWidget.h"
#include "UI/MmoUiManager.h"
#include "UI/ViewModels/MmoMenuViewModels.h"

void UMmoQuantityWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	UMmoQuantityViewModel* ViewModel = GetOwningLocalPlayer()->GetSubsystem<UMmoUiManager>()->ViewModel<UMmoQuantityViewModel>();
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
	GetOwningLocalPlayer()->GetSubsystem<UMmoUiManager>()->ViewModel<UMmoQuantityViewModel>()->Type(Text);
}

void UMmoQuantityWidget::HandleCommitted(const FText& Text, ETextCommit::Type Method)
{
	GetOwningLocalPlayer()->GetSubsystem<UMmoUiManager>()->ViewModel<UMmoQuantityViewModel>()->Settle();
}

void UMmoQuantityWidget::Bind(UMmoQuantityViewModel& Model)
{
	Model.RemoveAllFieldValueChangedDelegates(this);
	MMO_BIND(Model, Title, TitleText, SetText);
	MMO_BIND(Model, Value, ValueBox, SetText);
	MMO_BIND(Model, MaxText, MmoBind::Find<UTextBlock>(*this, TEXT("MaxText")), SetText);
	MMO_BIND(Model, Total, MmoBind::Find<UTextBlock>(*this, TEXT("TotalText")), SetText);
	MMO_BIND(Model, TotalVisibility, MmoBind::Find<UTextBlock>(*this, TEXT("TotalText")), SetVisibility);
	MMO_BIND(Model, bCanDecrease, MinusTenButton, SetAllowed);
	MMO_BIND(Model, bCanDecrease, MinusOneButton, SetAllowed);
	MMO_BIND(Model, bCanIncrease, PlusOneButton, SetAllowed);
	MMO_BIND(Model, bCanIncrease, PlusTenButton, SetAllowed);
	MMO_BIND(Model, bCanIncrease, MaxButton, SetAllowed);
}
