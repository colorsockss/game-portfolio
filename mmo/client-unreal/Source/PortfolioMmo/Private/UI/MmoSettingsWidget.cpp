#include "UI/MmoSettingsWidget.h"
#include "Screen/MmoScreens.h"

#include "Components/ProgressBar.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Engine/LocalPlayer.h"
#include "UI/MmoButtonWidget.h"
#include "UI/MmoUiFlow.h"
#include "UiScreenManager.h"
#include "UI/ViewModels/MmoMenuViewModels.h"

void UMmoSettingsWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	UUiScreenManager* Ui = GetOwningLocalPlayer()->GetSubsystem<UUiScreenManager>();
	UMmoUiFlow* Flow = GetOwningLocalPlayer()->GetSubsystem<UMmoUiFlow>();
	ViewModel = Ui->ViewModel<UMmoSettingsViewModel>();
	Bind(*ViewModel);
	EffectVolumeSlider->OnValueChanged.AddDynamic(this, &UMmoSettingsWidget::HandleEffectVolume);
	MusicVolumeSlider->OnValueChanged.AddDynamic(this, &UMmoSettingsWidget::HandleMusicVolume);
	for (USlider* Volume : { EffectVolumeSlider.Get(), MusicVolumeSlider.Get() })
	{
		Volume->OnMouseCaptureEnd.AddDynamic(this, &UMmoSettingsWidget::HandleVolumeSettled);
		Volume->OnControllerCaptureEnd.AddDynamic(this, &UMmoSettingsWidget::HandleVolumeSettled);
	}
	QualityBackButton->OnClicked().AddUObject(ViewModel.Get(), &UMmoSettingsViewModel::StepQuality, -1);
	QualityNextButton->OnClicked().AddUObject(ViewModel.Get(), &UMmoSettingsViewModel::StepQuality, 1);
	ResolutionBackButton->OnClicked().AddUObject(ViewModel.Get(), &UMmoSettingsViewModel::StepResolution, -1);
	ResolutionNextButton->OnClicked().AddUObject(ViewModel.Get(), &UMmoSettingsViewModel::StepResolution, 1);
	FrameBackButton->OnClicked().AddUObject(ViewModel.Get(), &UMmoSettingsViewModel::StepFrameCap, -1);
	FrameNextButton->OnClicked().AddUObject(ViewModel.Get(), &UMmoSettingsViewModel::StepFrameCap, 1);
	LanguageBackButton->OnClicked().AddUObject(ViewModel.Get(), &UMmoSettingsViewModel::ToggleLanguage);
	LanguageNextButton->OnClicked().AddUObject(ViewModel.Get(), &UMmoSettingsViewModel::ToggleLanguage);
	ShakeButton->OnClicked().AddUObject(ViewModel.Get(), &UMmoSettingsViewModel::ToggleShake);
	StatsButton->OnClicked().AddUObject(ViewModel.Get(), &UMmoSettingsViewModel::ToggleStats);
	CharacterSelectButton->OnClicked().AddUObject(Flow, &UMmoUiFlow::ConfirmCharacterSelect);
	LogOutButton->OnClicked().AddUObject(Flow, &UMmoUiFlow::LogOut);
	GuideButton->OnClicked().AddUObject(Flow, &UMmoUiFlow::ShowGuide);
	QuitButton->OnClicked().AddUObject(Flow, &UMmoUiFlow::QuitGame);
	CloseButton->OnClicked().AddUObject(Ui, &UUiScreenManager::Close, UiCore::FScreenId(MmoScreen::EScreen::Settings));
}

void UMmoSettingsWidget::HandleEffectVolume(float Volume)
{
	ViewModel->SetEffectVolume(Volume);
}

void UMmoSettingsWidget::HandleMusicVolume(float Volume)
{
	ViewModel->SetMusicVolume(Volume);
}

void UMmoSettingsWidget::HandleVolumeSettled()
{
	ViewModel->Save();
}

void UMmoSettingsWidget::Bind(UMmoSettingsViewModel& Model)
{
	Model.RemoveAllFieldValueChangedDelegates(this);
	UI_BIND(Model, EffectVolume, EffectVolumeSlider, SetValue);
	UI_BIND(Model, EffectVolume, UiBind::Find<UProgressBar>(*this, TEXT("EffectVolumeFill")), SetPercent);
	UI_BIND(Model, EffectVolumeText, UiBind::Find<UTextBlock>(*this, TEXT("EffectVolumeText")), SetText);
	UI_BIND(Model, MusicVolume, MusicVolumeSlider, SetValue);
	UI_BIND(Model, MusicVolume, UiBind::Find<UProgressBar>(*this, TEXT("MusicVolumeFill")), SetPercent);
	UI_BIND(Model, MusicVolumeText, UiBind::Find<UTextBlock>(*this, TEXT("MusicVolumeText")), SetText);
	UI_BIND(Model, QualityText, UiBind::Find<UTextBlock>(*this, TEXT("QualityText")), SetText);
	UI_BIND(Model, ResolutionText, UiBind::Find<UTextBlock>(*this, TEXT("ResolutionText")), SetText);
	UI_BIND(Model, FrameText, UiBind::Find<UTextBlock>(*this, TEXT("FrameText")), SetText);
	UI_BIND(Model, LanguageText, UiBind::Find<UTextBlock>(*this, TEXT("LanguageText")), SetText);
	UI_BIND(Model, bShake, ShakeButton, SetSelected);
	UI_BIND(Model, ShakeText, ShakeButton, SetLabel);
	UI_BIND(Model, bStats, StatsButton, SetSelected);
	UI_BIND(Model, StatsText, StatsButton, SetLabel);
}
