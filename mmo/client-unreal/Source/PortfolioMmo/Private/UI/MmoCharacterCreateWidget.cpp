#include "UI/MmoCharacterCreateWidget.h"

#include "Components/EditableTextBox.h"
#include "Engine/LocalPlayer.h"
#include "UI/MmoButtonWidget.h"
#include "UI/MmoUiManager.h"
#include "UI/ViewModels/MmoFrontViewModels.h"

void UMmoCharacterCreateWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	UMmoUiManager* Ui = GetOwningLocalPlayer()->GetSubsystem<UMmoUiManager>();
	ViewModel = Ui->ViewModel<UMmoCharacterCreateViewModel>();
	UMmoViewModel::SetOn(*this, *ViewModel);
	KnightButton->OnClickedNative.AddUObject(ViewModel.Get(), &UMmoCharacterCreateViewModel::PickClass, false);
	MageButton->OnClickedNative.AddUObject(ViewModel.Get(), &UMmoCharacterCreateViewModel::PickClass, true);
	DemoButton->OnClickedNative.AddUObject(ViewModel.Get(), &UMmoCharacterCreateViewModel::ToggleDemo);
	CreateButton->OnClickedNative.AddWeakLambda(this, [this] { ViewModel->Create(NameBox->GetText().ToString().TrimStartAndEnd()); });
	CancelButton->OnClickedNative.AddUObject(Ui, &UMmoUiManager::Close, MmoScreen::EScreen::CharacterCreate);
}

void UMmoCharacterCreateWidget::NativeConstruct()
{
	Super::NativeConstruct();
	ViewModel->Open();
	NameBox->SetText(FText::GetEmpty());
	NameBox->SetKeyboardFocus();
}
