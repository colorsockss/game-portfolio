#include "UI/MmoChatWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/EditableTextBox.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Engine/LocalPlayer.h"
#include "Framework/Application/SlateApplication.h"
#include "UI/MmoButtonWidget.h"
#include "UI/MmoText.h"
#include "UiScreenManager.h"
#include "UI/ViewModels/MmoChatViewModel.h"

void UMmoChatWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	Chat = GetOwningLocalPlayer()->GetSubsystem<UUiScreenManager>()->ViewModel<UMmoChatViewModel>();
	Bind(*Chat);
	Chat->AddFieldValueChangedDelegate(UMmoChatViewModel::FFieldNotificationClassDescriptor::Lines,
		INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateUObject(this, &UMmoChatWidget::ShowLines));
	// 받는 사람 칸이 펼쳐지면 줄 목록이 줄어든다. 마지막 줄이 가려지지 않게 다시 끝으로 내린다.
	Chat->AddFieldValueChangedDelegate(UMmoChatViewModel::FFieldNotificationClassDescriptor::ToVisibility,
		INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateUObject(this, &UMmoChatWidget::ShowLines));
	ShowLines(Chat, UMmoChatViewModel::FFieldNotificationClassDescriptor::Lines);
	ChannelButton->OnClicked().AddUObject(Chat.Get(), &UMmoChatViewModel::CycleChannel);
	SendButton->OnClicked().AddWeakLambda(this, [this] { Send(); });
	InputBox->OnTextCommitted.AddDynamic(this, &UMmoChatWidget::HandleCommitted);
	InputBox->OnTextChanged.AddDynamic(this, &UMmoChatWidget::HandleChanged);
}

void UMmoChatWidget::Focus()
{
	InputBox->SetKeyboardFocus();
}

void UMmoChatWidget::StartWhisper(const FString& Name)
{
	Chat->StartWhisper();
	ToBox->SetText(FText::FromString(Name));
	Focus();
}

void UMmoChatWidget::ShowLines(UObject* Source, UE::FieldNotification::FFieldId Field)
{
	const TArray<FText>& Lines = Chat->GetLines();
	// 기록이 없을 때 스크롤 영역이 이동 입력을 가리지 않게 한다.
	Back->SetVisibility(Lines.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
	for (int32 Index = 0; Index < Lines.Num(); ++Index)
	{
		if (Index >= LineTexts.Num())
		{
			UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			Text->SetFont(MmoText::Font(LineSize));
			Text->SetAutoWrapText(true);
			Text->SetShadowOffset(FVector2D(1.0, 1.0));
			Text->SetShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.8f));
			LinesBox->AddChild(Text);
			LineTexts.Add(Text);
		}
		UTextBlock* Text = LineTexts[Index];
		Text->SetText(Lines[Index]);
		const int32 Color = Chat->GetLineKinds()[Index];
		Text->SetColorAndOpacity(FSlateColor(KindColors.IsValidIndex(Color) ? KindColors[Color] : FLinearColor::White));
		Text->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	for (int32 Index = Lines.Num(); Index < LineTexts.Num(); ++Index)
	{
		LineTexts[Index]->SetVisibility(ESlateVisibility::Collapsed);
	}
	LinesBox->ScrollToEnd();
}

void UMmoChatWidget::Send()
{
	if (Chat->Send(InputBox->GetText().ToString(), ToBox->GetText().ToString()))
	{
		InputBox->SetText(FText::GetEmpty());
	}
}

void UMmoChatWidget::HandleCommitted(const FText& Text, ETextCommit::Type CommitMethod)
{
	// Enter는 보내고, Esc는 버린다. 어느 쪽이든 초점을 게임으로 돌려 키가 다시 이동과 단축키로 간다.
	if (CommitMethod == ETextCommit::OnEnter)
	{
		Send();
	}
	else if (CommitMethod == ETextCommit::OnCleared)
	{
		InputBox->SetText(FText::GetEmpty());
	}
	else
	{
		return;
	}
	FSlateApplication::Get().SetAllUserFocusToGameViewport();
}

void UMmoChatWidget::HandleChanged(const FText& Text)
{
	const FString Typed = Text.ToString();
	const FString Trimmed = Chat->Trim(Typed);
	if (Trimmed.Len() != Typed.Len())
	{
		InputBox->SetText(FText::FromString(Trimmed));
	}
}

void UMmoChatWidget::Bind(UMmoChatViewModel& Model)
{
	Model.RemoveAllFieldValueChangedDelegates(this);
	UI_BIND(Model, ChannelLabel, ChannelButton, SetLabel);
	UI_BIND(Model, ToVisibility, ToBox, SetVisibility);
	UI_BIND(Model, ToHint, ToBox, SetHintText);
	UI_BIND(Model, Hint, InputBox, SetHintText);
}
