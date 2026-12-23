#include "UI/MmoBand.h"

#include "Blueprint/UserWidget.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "UI/ViewModels/MmoTradeViewModels.h"

void MmoBand::Bind(UUserWidget& Widget, UMmoBandViewModel& Model)
{
	Model.RemoveAllFieldValueChangedDelegates(&Widget);
	UWidget* Band = UiBind::Find<UWidget>(Widget, TEXT("ResultBand"));
	UTextBlock* Text = UiBind::Find<UTextBlock>(Widget, TEXT("BandText"));
	UWidget* Content = UiBind::Find<UWidget>(Widget, TEXT("BandLine"));
	UImage* Picture = UiBind::Find<UImage>(Widget, TEXT("BandImage"));
	using FFields = UMmoBandViewModel::FFieldNotificationClassDescriptor;
	UiBind::To(Widget, Model, FFields::Text, [&Model, Text] { Text->SetText(Model.Text); });
	UiBind::To(Widget, Model, FFields::Color, [&Model, Text] { Text->SetColorAndOpacity(Model.Color); });
	UiBind::To(Widget, Model, FFields::Opacity, [&Model, Band] { Band->SetRenderOpacity(Model.Opacity); });
	UiBind::To(Widget, Model, FFields::Scale, [&Model, Content] { Content->SetRenderScale(FVector2D(Model.Scale)); });
	UiBind::To(Widget, Model, FFields::Picture, [&Model, Picture]
	{
		Picture->SetBrushResourceObject(Model.Picture.GetResourceObject());
		Picture->SetVisibility(Model.Picture.GetResourceObject() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	});
}
