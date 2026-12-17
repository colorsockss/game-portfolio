#include "UI/MmoSettingsWidget.h"
#include "Screen/MmoScreens.h"

#include "Engine/LocalPlayer.h"
#include "UI/MmoButtonWidget.h"
#include "UI/MmoUiFlow.h"
#include "UiScreenManager.h"
#include "UI/ViewModels/MmoMenuViewModels.h"

void UMmoSettingsWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	UUiScreenManager* Ui = GetOwningLocalPlayer()->GetSubsystem<UUiScreenManager>();
	UMmoSettingsViewModel* ViewModel = Ui->ViewModel<UMmoSettingsViewModel>();
	UMmoUiFlow* Flow = GetOwningLocalPlayer()->GetSubsystem<UMmoUiFlow>();
	Bind(*ViewModel);
	EffectVolumeButton->OnClicked().AddUObject(ViewModel, &UMmoSettingsViewModel::NextEffectVolume);
	MusicVolumeButton->OnClicked().AddUObject(ViewModel, &UMmoSettingsViewModel::NextMusicVolume);
	QualityButton->OnClicked().AddUObject(ViewModel, &UMmoSettingsViewModel::NextQuality);
	FrameButton->OnClicked().AddUObject(ViewModel, &UMmoSettingsViewModel::NextFrameCap);
	LanguageButton->OnClicked().AddUObject(ViewModel, &UMmoSettingsViewModel::ToggleLanguage);
	ShakeButton->OnClicked().AddUObject(ViewModel, &UMmoSettingsViewModel::ToggleShake);
	StatsButton->OnClicked().AddUObject(ViewModel, &UMmoSettingsViewModel::ToggleStats);
	CharacterSelectButton->OnClicked().AddUObject(Flow, &UMmoUiFlow::ConfirmCharacterSelect);
	LogOutButton->OnClicked().AddUObject(Flow, &UMmoUiFlow::LogOut);
	GuideButton->OnClicked().AddUObject(Flow, &UMmoUiFlow::ShowGuide);
	QuitButton->OnClicked().AddUObject(Flow, &UMmoUiFlow::QuitGame);
	CloseButton->OnClicked().AddUObject(Ui, &UUiScreenManager::Close, UiCore::FScreenId(MmoScreen::EScreen::Settings));
}

void UMmoSettingsWidget::Bind(UMmoSettingsViewModel& Model)
{
	Model.RemoveAllFieldValueChangedDelegates(this);
	UI_BIND(Model, EffectVolumeLabel, EffectVolumeButton, SetLabel);
	UI_BIND(Model, MusicVolumeLabel, MusicVolumeButton, SetLabel);
	UI_BIND(Model, QualityLabel, QualityButton, SetLabel);
	UI_BIND(Model, FrameLabel, FrameButton, SetLabel);
	UI_BIND(Model, LanguageLabel, LanguageButton, SetLabel);
	UI_BIND(Model, ShakeLabel, ShakeButton, SetLabel);
	UI_BIND(Model, StatsLabel, StatsButton, SetLabel);
}
