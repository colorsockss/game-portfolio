#include "UI/MmoBand.h"

#include "Blueprint/UserWidget.h"
#include "Components/TextBlock.h"
#include "UI/MmoHudTrim.h"
#include "UI/ViewModels/MmoTradeViewModels.h"

void MmoBand::Bind(UUserWidget& Widget, UMmoBandViewModel& Model, std::initializer_list<const TCHAR*> Under)
{
	Model.RemoveAllFieldValueChangedDelegates(&Widget);
	UWidget* Band = UiBind::Find<UWidget>(Widget, TEXT("ResultBand"));
	UTextBlock* Text = UiBind::Find<UTextBlock>(Widget, TEXT("BandText"));
	UWidget* Content = UiBind::Find<UWidget>(Widget, TEXT("BandLine"));
	TArray<UWidget*> Hidden;
	for (const TCHAR* Name : Under)
	{
		Hidden.Add(UiBind::Find<UWidget>(Widget, Name));
	}
	using FFields = UMmoBandViewModel::FFieldNotificationClassDescriptor;
	UiBind::To(Widget, Model, FFields::Text, [&Model, Text] { Text->SetText(Model.Text); });
	UiBind::To(Widget, Model, FFields::Color, [&Model, Text] { Text->SetColorAndOpacity(Model.Color); });
	UiBind::To(Widget, Model, FFields::Opacity, [&Model, Band, Hidden]
	{
		Band->SetRenderOpacity(Model.Opacity);
		for (UWidget* Name : Hidden)
		{
			Name->SetRenderOpacity(1.f - Model.Opacity);
		}
	});
	UiBind::To(Widget, Model, FFields::Scale, [&Model, Content] { Content->SetRenderScale(FVector2D(Model.Scale)); });
	UMmoHudTrim* Burst = UiBind::Find<UMmoHudTrim>(Widget, TEXT("AltarBurst"));
	UiBind::To(Widget, Model, FFields::Age, [&Model, Burst] { Burst->SetBurst(Model.Age, Model.Color.GetSpecifiedColor(), Model.Broken); });
}
