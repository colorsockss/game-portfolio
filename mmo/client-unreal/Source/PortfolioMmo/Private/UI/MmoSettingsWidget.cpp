#include "UI/MmoSettingsWidget.h"

#include "Engine/LocalPlayer.h"
#include "UI/MmoButtonWidget.h"
#include "UI/MmoUiManager.h"
#include "UI/ViewModels/MmoMenuViewModels.h"

void UMmoSettingsWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	UMmoUiManager* Ui = GetOwningLocalPlayer()->GetSubsystem<UMmoUiManager>();
	UMmoSettingsViewModel* ViewModel = Ui->ViewModel<UMmoSettingsViewModel>();
	Bind(*ViewModel);
	EffectVolumeButton->OnClicked().AddUObject(ViewModel, &UMmoSettingsViewModel::NextEffectVolume);
	MusicVolumeButton->OnClicked().AddUObject(ViewModel, &UMmoSettingsViewModel::NextMusicVolume);
	QualityButton->OnClicked().AddUObject(ViewModel, &UMmoSettingsViewModel::NextQuality);
	FrameButton->OnClicked().AddUObject(ViewModel, &UMmoSettingsViewModel::NextFrameCap);
	LanguageButton->OnClicked().AddUObject(ViewModel, &UMmoSettingsViewModel::ToggleLanguage);
	ShakeButton->OnClicked().AddUObject(ViewModel, &UMmoSettingsViewModel::ToggleShake);
	StatsButton->OnClicked().AddUObject(ViewModel, &UMmoSettingsViewModel::ToggleStats);
	CharacterSelectButton->OnClicked().AddUObject(Ui, &UMmoUiManager::ConfirmCharacterSelect);
	LogOutButton->OnClicked().AddUObject(Ui, &UMmoUiManager::LogOut);
	GuideButton->OnClicked().AddUObject(Ui, &UMmoUiManager::ShowGuide);
	QuitButton->OnClicked().AddUObject(Ui, &UMmoUiManager::QuitGame);
	CloseButton->OnClicked().AddUObject(Ui, &UMmoUiManager::Close, MmoScreen::EScreen::Settings);
}

void UMmoSettingsWidget::Bind(UMmoSettingsViewModel& Model)
{
	Model.RemoveAllFieldValueChangedDelegates(this);
	MMO_BIND(Model, EffectVolumeLabel, EffectVolumeButton, SetLabel);
	MMO_BIND(Model, MusicVolumeLabel, MusicVolumeButton, SetLabel);
	MMO_BIND(Model, QualityLabel, QualityButton, SetLabel);
	MMO_BIND(Model, FrameLabel, FrameButton, SetLabel);
	MMO_BIND(Model, LanguageLabel, LanguageButton, SetLabel);
	MMO_BIND(Model, ShakeLabel, ShakeButton, SetLabel);
	MMO_BIND(Model, StatsLabel, StatsButton, SetLabel);
}
