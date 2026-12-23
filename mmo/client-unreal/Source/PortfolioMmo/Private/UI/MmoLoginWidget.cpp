#include "UI/MmoLoginWidget.h"

#include "Components/TextBlock.h"
#include "Components/EditableTextBox.h"
#include "Engine/LocalPlayer.h"
#include "UI/MmoButtonWidget.h"
#include "UiScreenManager.h"
#include "UI/ViewModels/MmoFrontViewModels.h"

void UMmoLoginWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	ViewModel = GetOwningLocalPlayer()->GetSubsystem<UUiScreenManager>()->ViewModel<UMmoLoginViewModel>();
	Bind(*ViewModel);
	LoginIdBox->OnTextCommitted.AddDynamic(this, &UMmoLoginWidget::HandleLoginIdCommitted);
	LogInButton->OnClicked().AddUObject(this, &UMmoLoginWidget::LogIn);
}

void UMmoLoginWidget::NativeConstruct()
{
	Super::NativeConstruct();
	ViewModel->Open();
	// 화면이 뜨면 바로 아이디를 칠 수 있게 한다.
	LoginIdBox->SetKeyboardFocus();
}

void UMmoLoginWidget::HandleLoginIdCommitted(const FText& Text, ETextCommit::Type CommitMethod)
{
	if (CommitMethod == ETextCommit::OnEnter && !ViewModel->IsWaiting())
	{
		LogIn();
	}
}

void UMmoLoginWidget::LogIn()
{
	ViewModel->LogIn(LoginIdBox->GetText().ToString().TrimStartAndEnd());
}

void UMmoLoginWidget::Bind(UMmoLoginViewModel& Model)
{
	Model.RemoveAllFieldValueChangedDelegates(this);
	UI_BIND(Model, LoginId, LoginIdBox, SetText);
	UI_BIND(Model, Status, StatusText, SetText);
	UI_BIND(Model, bLogInWaiting, LogInButton, SetWaiting);
}
