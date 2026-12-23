#include "UI/MmoSettingsWidget.h"

#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Engine/LocalPlayer.h"
#include "UI/MmoButtonWidget.h"
#include "UI/MmoUiManager.h"
#include "UI/ViewModels/MmoMenuViewModels.h"

void UMmoSettingsWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	UMmoUiManager* Ui = GetOwningLocalPlayer()->GetSubsystem<UMmoUiManager>();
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
	FrameBackButton->OnClicked().AddUObject(ViewModel.Get(), &UMmoSettingsViewModel::StepFrameCap, -1);
	FrameNextButton->OnClicked().AddUObject(ViewModel.Get(), &UMmoSettingsViewModel::StepFrameCap, 1);
	LanguageBackButton->OnClicked().AddUObject(ViewModel.Get(), &UMmoSettingsViewModel::ToggleLanguage);
	LanguageNextButton->OnClicked().AddUObject(ViewModel.Get(), &UMmoSettingsViewModel::ToggleLanguage);
	ShakeButton->OnClicked().AddUObject(ViewModel.Get(), &UMmoSettingsViewModel::ToggleShake);
	StatsButton->OnClicked().AddUObject(ViewModel.Get(), &UMmoSettingsViewModel::ToggleStats);
	CharacterSelectButton->OnClicked().AddUObject(Ui, &UMmoUiManager::ConfirmCharacterSelect);
	LogOutButton->OnClicked().AddUObject(Ui, &UMmoUiManager::LogOut);
	GuideButton->OnClicked().AddUObject(Ui, &UMmoUiManager::ShowGuide);
	QuitButton->OnClicked().AddUObject(Ui, &UMmoUiManager::QuitGame);
	CloseButton->OnClicked().AddUObject(Ui, &UMmoUiManager::Close, MmoScreen::EScreen::Settings);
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
	MMO_BIND(Model, EffectVolume, EffectVolumeSlider, SetValue);
	MMO_BIND(Model, EffectVolumeText, MmoBind::Find<UTextBlock>(*this, TEXT("EffectVolumeText")), SetText);
	MMO_BIND(Model, MusicVolume, MusicVolumeSlider, SetValue);
	MMO_BIND(Model, MusicVolumeText, MmoBind::Find<UTextBlock>(*this, TEXT("MusicVolumeText")), SetText);
	MMO_BIND(Model, QualityText, MmoBind::Find<UTextBlock>(*this, TEXT("QualityText")), SetText);
	MMO_BIND(Model, FrameText, MmoBind::Find<UTextBlock>(*this, TEXT("FrameText")), SetText);
	MMO_BIND(Model, LanguageText, MmoBind::Find<UTextBlock>(*this, TEXT("LanguageText")), SetText);
	MMO_BIND(Model, bShake, ShakeButton, SetSelected);
	MMO_BIND(Model, ShakeText, ShakeButton, SetLabel);
	MMO_BIND(Model, bStats, StatsButton, SetSelected);
	MMO_BIND(Model, StatsText, StatsButton, SetLabel);
}
