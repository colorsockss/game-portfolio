#include "UI/MmoScreenWidget.h"

#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/LocalPlayer.h"
#include "InputAction.h"
#include "UI/MmoUiManager.h"
#include "UI/ViewModels/MmoTradeViewModels.h"

UMmoScreenWidget::UMmoScreenWidget()
{
	bAutoActivate = true;
	bIsBackHandler = true;
}

void UMmoScreenWidget::BindBand(UMmoBandViewModel& Model)
{
	Model.RemoveAllFieldValueChangedDelegates(this);
	UWidget* Band = MmoBind::Find<UWidget>(*this, TEXT("ResultBand"));
	UTextBlock* Text = MmoBind::Find<UTextBlock>(*this, TEXT("BandText"));
	UWidget* Content = MmoBind::Find<UWidget>(*this, TEXT("BandLine"));
	MMO_BIND(Model, Text, Text, SetText);
	MMO_BIND(Model, Color, Text, SetColorAndOpacity);
	MMO_BIND(Model, Opacity, Band, SetRenderOpacity);
	using FFields = UMmoBandViewModel::FFieldNotificationClassDescriptor;
	MmoBind::To(*this, Model, FFields::Scale, [&Model, Content] { Content->SetRenderScale(FVector2D(Model.Scale)); });
	UImage* Picture = MmoBind::Find<UImage>(*this, TEXT("BandImage"));
	MmoBind::To(*this, Model, FFields::Picture, [&Model, Picture]
	{
		Picture->SetBrushResourceObject(Model.Picture.GetResourceObject());
		Picture->SetVisibility(Model.Picture.GetResourceObject() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	});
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
