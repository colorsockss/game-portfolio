#include "UI/MmoCharacterCreateWidget.h"

#include "Components/TextBlock.h"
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
	Bind(*ViewModel);
	KnightButton->OnClicked().AddUObject(ViewModel.Get(), &UMmoCharacterCreateViewModel::PickClass, portfolio::mmo::CHARACTER_CLASS_KNIGHT);
	MageButton->OnClicked().AddUObject(ViewModel.Get(), &UMmoCharacterCreateViewModel::PickClass, portfolio::mmo::CHARACTER_CLASS_MAGE);
	ArcherButton->OnClicked().AddUObject(ViewModel.Get(), &UMmoCharacterCreateViewModel::PickClass, portfolio::mmo::CHARACTER_CLASS_ARCHER);
	DemoButton->OnClicked().AddUObject(ViewModel.Get(), &UMmoCharacterCreateViewModel::ToggleDemo);
	CreateButton->OnClicked().AddWeakLambda(this, [this] { ViewModel->Create(NameBox->GetText().ToString().TrimStartAndEnd()); });
	CancelButton->OnClicked().AddUObject(Ui, &UMmoUiManager::Close, MmoScreen::EScreen::CharacterCreate);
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

void UMmoCharacterCreateWidget::NativeDestruct()
{
	if (GetOwningLocalPlayer())
	{
		ViewModel->Close();
	}
	Super::NativeDestruct();
}

void UMmoCharacterCreateWidget::Bind(UMmoCharacterCreateViewModel& Model)
{
	Model.RemoveAllFieldValueChangedDelegates(this);
	MMO_BIND(Model, Description, MmoBind::Find<UTextBlock>(*this, TEXT("DescriptionText")), SetText);
	MMO_BIND(Model, NameHint, NameBox, SetHintText);
	MMO_BIND(Model, Status, StatusText, SetText);
	MMO_BIND(Model, bKnightSelected, KnightButton, SetSelected);
	MMO_BIND(Model, bMageSelected, MageButton, SetSelected);
	MMO_BIND(Model, bArcherSelected, ArcherButton, SetSelected);
	MMO_BIND(Model, bDemoSelected, DemoButton, SetSelected);
	MMO_BIND(Model, DemoVisibility, DemoButton, SetVisibility);
	MMO_BIND(Model, bCreateWaiting, CreateButton, SetWaiting);
}
