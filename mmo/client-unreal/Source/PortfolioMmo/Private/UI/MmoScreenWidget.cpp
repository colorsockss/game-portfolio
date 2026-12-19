#include "UI/MmoScreenWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateNoResource.h"
#include "Components/Border.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Engine/LocalPlayer.h"
#include "UI/MmoHudTrim.h"
#include "InputAction.h"
#include "UI/MmoUiManager.h"

UMmoScreenWidget::UMmoScreenWidget()
{
	bAutoActivate = true;
	bIsBackHandler = true;
}

void UMmoScreenWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	// 생성기의 공통 창만 꾸민다. 각 화면의 배치·포커스·버튼 입력은 기존 위젯이 맡는다.
	USizeBox* Box = WidgetTree->FindWidget<USizeBox>(TEXT("PanelSize"));
	UBorder* Panel = Box ? Cast<UBorder>(Box->GetContent()) : nullptr;
	if (!Panel)
	{
		return;
	}
	// 표지는 글자 뒤에서, 모서리와 보석은 기존처럼 맨 위에서 그린다.
	Panel->SetBrush(FSlateNoResource());
	UMmoHudTrim* Back = WidgetTree->ConstructWidget<UMmoHudTrim>();
	Back->Kind = EMmoTrim::WindowBack;
	Back->SetVisibility(ESlateVisibility::HitTestInvisible);
	UOverlay* Frame = WidgetTree->ConstructWidget<UOverlay>();
	Box->SetContent(Frame);
	UMmoHudTrim* Edge = WidgetTree->ConstructWidget<UMmoHudTrim>();
	Edge->Kind = EMmoTrim::Window;
	Edge->SetVisibility(ESlateVisibility::HitTestInvisible);
	for (UWidget* Child : {static_cast<UWidget*>(Back), static_cast<UWidget*>(Panel), static_cast<UWidget*>(Edge)})
	{
		UOverlaySlot* Layer = Frame->AddChildToOverlay(Child);
		Layer->SetHorizontalAlignment(HAlign_Fill);
		Layer->SetVerticalAlignment(VAlign_Fill);
	}

	if (UTextBlock* Title = WidgetTree->FindWidget<UTextBlock>(TEXT("Title")))
	{
		FSlateFontInfo Font = Title->GetFont();
		Font.LetterSpacing = 62;
		Title->SetFont(Font);
		Title->SetColorAndOpacity(FLinearColor(1.f, .80f, .48f));
		Title->SetShadowOffset(FVector2D(0, 2));
		Title->SetShadowColorAndOpacity(FLinearColor::Black);
	}
}

TOptional<FUIInputConfig> UMmoScreenWidget::GetDesiredInputConfig() const
{
	const ULocalPlayer* Player = GetOwningLocalPlayer();
	const UMmoUiManager* Manager = Player ? Player->GetSubsystem<UMmoUiManager>() : nullptr;
	return Manager ? Manager->InputConfig() : TOptional<FUIInputConfig>();
}

bool UMmoScreenWidget::NativeOnHandleBackAction()
{
	// 닫을지, 대상을 풀지, 설정을 열지는 표가 정한다. 여기서 스스로 꺼지지 않는다.
	if (UMmoUiManager* Manager = GetOwningLocalPlayer() ? GetOwningLocalPlayer()->GetSubsystem<UMmoUiManager>() : nullptr)
	{
		Manager->Back();
	}
	return true;
}

UMmoUiInputData::UMmoUiInputData()
{
	EnhancedInputBackAction = CreateDefaultSubobject<UInputAction>(TEXT("Back"));
}
