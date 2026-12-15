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
	UMmoViewModel::SetOn(*this, *ViewModel);
	EffectVolumeButton->OnClickedNative.AddUObject(ViewModel, &UMmoSettingsViewModel::NextEffectVolume);
	MusicVolumeButton->OnClickedNative.AddUObject(ViewModel, &UMmoSettingsViewModel::NextMusicVolume);
	QualityButton->OnClickedNative.AddUObject(ViewModel, &UMmoSettingsViewModel::NextQuality);
	FrameButton->OnClickedNative.AddUObject(ViewModel, &UMmoSettingsViewModel::NextFrameCap);
	LanguageButton->OnClickedNative.AddUObject(ViewModel, &UMmoSettingsViewModel::ToggleLanguage);
	ShakeButton->OnClickedNative.AddUObject(ViewModel, &UMmoSettingsViewModel::ToggleShake);
	StatsButton->OnClickedNative.AddUObject(ViewModel, &UMmoSettingsViewModel::ToggleStats);
	CharacterSelectButton->OnClickedNative.AddUObject(Ui, &UMmoUiManager::ConfirmCharacterSelect);
	LogOutButton->OnClickedNative.AddUObject(Ui, &UMmoUiManager::LogOut);
	GuideButton->OnClickedNative.AddUObject(Ui, &UMmoUiManager::ShowGuide);
	QuitButton->OnClickedNative.AddUObject(Ui, &UMmoUiManager::QuitGame);
	CloseButton->OnClickedNative.AddUObject(Ui, &UMmoUiManager::Close, MmoScreen::EScreen::Settings);
}
