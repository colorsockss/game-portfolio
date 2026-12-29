#include "UI/MmoButtonWidget.h"


#include "UI/MmoText.h"

#include "Components/Image.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/SizeBoxSlot.h"
#include "Components/TextBlock.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "Game/MmoCueSubsystem.h"
#include "UiScreenManager.h"

UMmoButtonWidget::UMmoButtonWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// 게임패드로 옮겨 다니지 않으므로 초점을 받지 않는다(누른 뒤에도 키는 뷰포트로 간다).
	SetIsFocusable(false);
	// 누를 수 없는 버튼은 스타일의 바탕으로만 보인다(기다림의 흐림은 SetWaiting이 따로 준다).
	bApplyAlphaOnDisable = false;
	// 고른 버튼도 계속 눌린다(켜진 자동 사냥을 다시 눌러 끈다).
	bToggleable = true;
}

bool UMmoButtonWidget::IsTouchDevice()
{
	return FPlatformMisc::SupportsTouchInput() || (FSlateApplication::IsInitialized() && FSlateApplication::Get().IsFakingTouchEvents());
}

void UMmoButtonWidget::RefreshText()
{
	if (!LabelKey.IsEmpty() && !Icon)
	{
		SetLabel(MmoText::Get(this, LabelKey));
	}
}

void UMmoButtonWidget::SetLabel(const FText& InLabel)
{
	Label = InLabel;
	LabelText->SetText(Label);
}

void UMmoButtonWidget::SetKeyHint(const FText& InKeyHint)
{
	KeyHint = InKeyHint;
	KeyText->SetText(KeyHint);
	KeyText->SetVisibility(KeyHint.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
}

void UMmoButtonWidget::SetSlotKey(const FText& Hint)
{
	SetKeyHint(Hint);
	UOverlaySlot* SlotHint = CastChecked<UOverlaySlot>(KeyText->Slot);
	SlotHint->SetHorizontalAlignment(HAlign_Left);
	SlotHint->SetVerticalAlignment(VAlign_Top);
	FSlateFontInfo Font = KeyText->GetFont();
	Font.OutlineSettings.OutlineColor = FLinearColor(.005f, .003f, .001f);
	Font.OutlineSettings.OutlineSize = 1;
	KeyText->SetFont(Font);
	KeyText->SetColorAndOpacity(FLinearColor(1.f, .82f, .51f));
}

void UMmoButtonWidget::SetHudSlotKey(const FText& Hint, float Inset)
{
	SetSlotKey(Hint);
	CastChecked<USizeBoxSlot>(Size->GetContentSlot())->SetPadding(FMargin(Inset));
	CastChecked<UOverlaySlot>(KeyText->Slot)->SetPadding(FMargin(2.f, 0.f, 0.f, 0.f));
	FSlateFontInfo Font = KeyText->GetFont();
	Font.OutlineSettings.OutlineSize = 2;
	KeyText->SetFont(Font);
}

void UMmoButtonWidget::SetMenuKey(const FText& Hint)
{
	SetKeyHint(Hint);
	IconImage->SetRenderTranslation(Hint.IsEmpty() ? FVector2D::ZeroVector : FVector2D(0., -5.));
	UOverlaySlot* Caption = CastChecked<UOverlaySlot>(KeyText->Slot);
	Caption->SetHorizontalAlignment(HAlign_Center);
	Caption->SetVerticalAlignment(VAlign_Bottom);
	KeyText->SetRenderTranslation(FVector2D(0., 12.));
	FSlateFontInfo Font = KeyText->GetFont();
	Font.OutlineSettings.OutlineSize = 1;
	Font.OutlineSettings.OutlineColor = FLinearColor(.004f, .003f, .007f);
	KeyText->SetFont(Font);
	KeyText->SetColorAndOpacity(FLinearColor(1.f, .86f, .59f));
}

void UMmoButtonWidget::SetRowLabel(const FText& Title, const FText& Detail)
{
	SetLabel(Title);
	SetKeyHint(Detail);
	UOverlaySlot* Top = CastChecked<UOverlaySlot>(LabelText->Slot);
	Top->SetHorizontalAlignment(HAlign_Left);
	Top->SetVerticalAlignment(Detail.IsEmpty() ? VAlign_Center : VAlign_Top);
	Top->SetPadding(FMargin(76.f, Detail.IsEmpty() ? 0.f : 5.f, 0.f, 0.f));
	UOverlaySlot* Bottom = CastChecked<UOverlaySlot>(KeyText->Slot);
	Bottom->SetHorizontalAlignment(HAlign_Left);
	Bottom->SetVerticalAlignment(VAlign_Bottom);
	Bottom->SetPadding(FMargin(76.f, 0.f, 0.f, 7.f));
	FSlateFontInfo Font = KeyText->GetFont();
	Font.Size = 17;
	KeyText->SetFont(Font);
	KeyText->SetColorAndOpacity(FSlateColor(FLinearColor(1.f, .77f, .43f)));
}

void UMmoButtonWidget::SetWaiting(bool bInWaiting)
{
	bWaiting = bInWaiting;
	SetIsEnabled(bAllowed && !bWaiting);
	SetRenderOpacity(bWaiting ? 0.5f : 1.0f);
}

void UMmoButtonWidget::SetAllowed(bool bInAllowed)
{
	bAllowed = bInAllowed;
	SetIsEnabled(bAllowed && !bWaiting);
}

void UMmoButtonWidget::SetSelected(bool bInSelected)
{
	SetSelectedInternal(bInSelected, false, false);
}

void UMmoButtonWidget::SetIcon(UTexture2D* Texture, const FText& Name)
{
	SetShownIcon(Texture);
	SetLabel(Texture ? FText::GetEmpty() : FText::FromString(Name.ToString().Left(1)));
}

float UMmoButtonWidget::MinHeight() const
{
	return IsTouchDevice() ? MinHeightTouch : MinHeightPointer;
}

void UMmoButtonWidget::SetSideIcon(UTexture2D* Texture)
{
	CastChecked<USizeBoxSlot>(Size->GetContentSlot())->SetPadding(FMargin(8.f, 7.f));
	IconImage->SetVisibility(Texture ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	CastChecked<UOverlaySlot>(IconImage->GetParent()->Slot)->SetHorizontalAlignment(HAlign_Left);
	UOverlaySlot* Caption = CastChecked<UOverlaySlot>(LabelText->Slot);
	// 글이 그림 옆의 남는 폭을 받아야 긴 이름이 버튼을 넘지 않고 줄을 바꾼다.
	Caption->SetHorizontalAlignment(Texture ? HAlign_Fill : HAlign_Center);
	Caption->SetPadding(FMargin(Texture ? MinHeight() - 2.f : 0.f, 0.f, 0.f, 0.f));
	LabelText->SetAutoWrapText(Texture != nullptr);
	if (Texture)
	{
		IconImage->SetBrushFromTexture(Texture);
		// 왼쪽에 붙은 그림은 제 크기만큼만 자리를 받으므로 버튼의 안쪽 높이를 정해 준다.
		FSlateBrush Brush = IconImage->GetBrush();
		Brush.SetImageSize(FVector2D(MinHeight() - 14.f));
		IconImage->SetBrush(Brush);
	}
}

void UMmoButtonWidget::SetSideNote(const FText& Note)
{
	SetKeyHint(Note);
	const float Left = MinHeight() - 2.f;
	UOverlaySlot* Top = CastChecked<UOverlaySlot>(LabelText->Slot);
	Top->SetVerticalAlignment(VAlign_Top);
	Top->SetPadding(FMargin(Left, 6.f, 0.f, 0.f));
	UOverlaySlot* Bottom = CastChecked<UOverlaySlot>(KeyText->Slot);
	Bottom->SetHorizontalAlignment(HAlign_Left);
	Bottom->SetVerticalAlignment(VAlign_Bottom);
	Bottom->SetPadding(FMargin(Left, 0.f, 0.f, 6.f));
	FSlateFontInfo Font = KeyText->GetFont();
	Font.Size = 14;
	KeyText->SetFont(Font);
	KeyText->SetColorAndOpacity(FLinearColor(.74f, .60f, .38f));
}

void UMmoButtonWidget::SetShownIcon(UTexture2D* Texture)
{
	ShownIcon = Texture;
	// 그림이 있는 칸은 오른쪽 아래에 수량을 놓고 글자 대체 아이콘은 중앙으로 돌린다.
	UOverlaySlot* Caption = CastChecked<UOverlaySlot>(LabelText->Slot);
	Caption->SetHorizontalAlignment(Texture ? HAlign_Right : HAlign_Center);
	Caption->SetVerticalAlignment(Texture ? VAlign_Bottom : VAlign_Center);
	FSlateFontInfo CaptionFont = LabelText->GetFont();
	CaptionFont.Size = Texture ? 15 : IconLetterSize;
	CaptionFont.OutlineSettings.OutlineSize = Texture ? 2 : 0;
	CaptionFont.OutlineSettings.OutlineColor = FLinearColor(.012f, .007f, .004f, .98f);
	LabelText->SetFont(CaptionFont);
	IconImage->SetVisibility(Texture ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	if (Texture)
	{
		IconImage->SetBrushFromTexture(Texture);
	}
}

void UMmoButtonWidget::NativePreConstruct()
{
	Super::NativePreConstruct();
	SetLabel(Label);
	if (!IsDesignTime())
	{
		RefreshText();
	}
	SetKeyHint(KeyHint);
	if (CaptionSize > 0)
	{
		FSlateFontInfo Font = LabelText->GetFont();
		Font.Size = CaptionSize;
		LabelText->SetFont(Font);
		LabelText->SetShadowOffset(FVector2D(1., 2.));
	}
	const float Height = MinHeight();
	// 글이 한두 자인 버튼(닫기, 화살표)도 손가락으로 누를 폭을 가진다.
	Size->SetMinDesiredHeight(Height);
	Size->SetMinDesiredWidth(Height);
	if (Icon)
	{
		// 그림만 있는 버튼은 그림이 작아지지 않게 라벨의 안쪽 여백을 줄인다.
		SetIcon(Icon, FText::GetEmpty());
		if (USizeBoxSlot* Content = Cast<USizeBoxSlot>(Size->GetContentSlot()))
		{
			Content->SetPadding(FMargin(FMath::RoundToFloat(Height * 0.14f)));
		}
	}
	if (bTouchOnly && !IsDesignTime() && !IsTouchDevice())
	{
		SetVisibility(ESlateVisibility::Collapsed);
	}
}

FReply UMmoButtonWidget::NativeOnPreviewMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	// 버튼이 누른 순간 그 손가락의 주인이 된다(카메라로 가지 않음). 누르기 자체는 기반 클래스 안의 버튼이 받는다.
	if (Event.IsTouchEvent())
	{
		if (UUiScreenManager* Manager = GetOwningLocalPlayer() ? GetOwningLocalPlayer()->GetSubsystem<UUiScreenManager>() : nullptr)
		{
			Manager->TouchOwners().Claim(Event.GetPointerIndex(), UiCore::ETouchOwner::Button);
		}
	}
	return Super::NativeOnPreviewMouseButtonDown(Geometry, Event);
}

void UMmoButtonWidget::NativeOnClicked()
{
	if (UMmoCueSubsystem* Cues = GetWorld() ? GetWorld()->GetSubsystem<UMmoCueSubsystem>() : nullptr)
	{
		Cues->PlayUi(EMmoCue::UiClick);
	}
	Super::NativeOnClicked();
}
