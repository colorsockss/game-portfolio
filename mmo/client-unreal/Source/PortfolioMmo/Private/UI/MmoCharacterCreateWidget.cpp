#include "UI/MmoCharacterCreateWidget.h"

#include "Components/EditableTextBox.h"
#include "Engine/LocalPlayer.h"
#include "Game/MmoEntityVisuals.h"
#include "Protocol/MmoPackets.h"
#include "UI/MmoButtonWidget.h"
#include "UI/MmoUiManager.h"
#include "UI/ViewModels/MmoFrontViewModels.h"

void UMmoCharacterCreateWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	UMmoUiManager* Ui = GetOwningLocalPlayer()->GetSubsystem<UMmoUiManager>();
	ViewModel = Ui->ViewModel<UMmoCharacterCreateViewModel>();
	UMmoViewModel::SetOn(*this, *ViewModel);
	KnightButton->OnClickedNative.AddUObject(ViewModel.Get(), &UMmoCharacterCreateViewModel::PickClass, portfolio::mmo::CHARACTER_CLASS_KNIGHT);
	MageButton->OnClickedNative.AddUObject(ViewModel.Get(), &UMmoCharacterCreateViewModel::PickClass, portfolio::mmo::CHARACTER_CLASS_MAGE);
	ArcherButton->OnClickedNative.AddUObject(ViewModel.Get(), &UMmoCharacterCreateViewModel::PickClass, portfolio::mmo::CHARACTER_CLASS_ARCHER);
	DemoButton->OnClickedNative.AddUObject(ViewModel.Get(), &UMmoCharacterCreateViewModel::ToggleDemo);
	CreateButton->OnClickedNative.AddWeakLambda(this, [this] { ViewModel->Create(NameBox->GetText().ToString().TrimStartAndEnd()); });
	CancelButton->OnClickedNative.AddUObject(Ui, &UMmoUiManager::Close, MmoScreen::EScreen::CharacterCreate);
}

void UMmoCharacterCreateWidget::NativeConstruct()
{
	Super::NativeConstruct();
	ViewModel->Open();
	// 직업 데이터를 먼저 배포했어도 본체가 빠진 빌드에서는 빈 미리보기로 진입하지 않는다.
	const auto* Visuals = LoadObject<UMmoEntityVisuals>(nullptr, UMmoEntityVisuals::Path);
	const auto* Archer = Visuals ? Visuals->Find(UMmoEntityVisuals::PlayerKind(), UMmoEntityVisuals::ArcherKey()) : nullptr;
	ArcherButton->SetIsEnabled(Archer && !Archer->Mesh.IsNull() && !Archer->SelectionIdle.IsNull());
	NameBox->SetText(FText::GetEmpty());
	NameBox->SetKeyboardFocus();
}
