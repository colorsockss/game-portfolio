#include "UI/MmoCharacterCreateWidget.h"
#include "Screen/MmoScreens.h"

#include "Components/TextBlock.h"
#include "Components/EditableTextBox.h"
#include "Components/Image.h"
#include "Components/ProgressBar.h"
#include "Engine/LocalPlayer.h"
#include "Game/MmoEntityVisuals.h"
#include "Protocol/MmoPackets.h"
#include "UI/MmoButtonWidget.h"
#include "UI/MmoFrontTrim.h"
#include "UiScreenManager.h"
#include "UI/ViewModels/MmoFrontViewModels.h"

void UMmoCharacterCreateWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	UUiScreenManager* Ui = GetOwningLocalPlayer()->GetSubsystem<UUiScreenManager>();
	ViewModel = Ui->ViewModel<UMmoCharacterCreateViewModel>();
	Bind(*ViewModel);
	KnightButton->OnClicked().AddUObject(ViewModel.Get(), &UMmoCharacterCreateViewModel::PickClass, portfolio::mmo::CHARACTER_CLASS_KNIGHT);
	MageButton->OnClicked().AddUObject(ViewModel.Get(), &UMmoCharacterCreateViewModel::PickClass, portfolio::mmo::CHARACTER_CLASS_MAGE);
	ArcherButton->OnClicked().AddUObject(ViewModel.Get(), &UMmoCharacterCreateViewModel::PickClass, portfolio::mmo::CHARACTER_CLASS_ARCHER);
	DemoButton->OnClicked().AddUObject(ViewModel.Get(), &UMmoCharacterCreateViewModel::ToggleDemo);
	CreateButton->OnClicked().AddWeakLambda(this, [this] { ViewModel->Create(NameBox->GetText().ToString().TrimStartAndEnd()); });
	CancelButton->OnClicked().AddUObject(Ui, &UUiScreenManager::Close, UiCore::FScreenId(MmoScreen::EScreen::CharacterCreate));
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
	UI_BIND(Model, Description, UiBind::Find<UTextBlock>(*this, TEXT("DescriptionText")), SetText);
	UI_BIND(Model, PickedClass, this, ShowClass);
	UI_BIND(Model, NameHint, NameBox, SetHintText);
	UI_BIND(Model, Status, StatusText, SetText);
	UI_BIND(Model, bKnightSelected, KnightButton, SetSelected);
	UI_BIND(Model, bMageSelected, MageButton, SetSelected);
	UI_BIND(Model, bArcherSelected, ArcherButton, SetSelected);
	const auto Emblem = [this](const TCHAR* Name, int32 Class)
	{
		UMmoFrontTrim* Found = UiBind::Find<UMmoFrontTrim>(*this, Name);
		Found->SetCharacterClass(Class);
		return Found;
	};
	UMmoFrontTrim* Knight = Emblem(TEXT("KnightEmblem"), portfolio::mmo::CHARACTER_CLASS_KNIGHT);
	UMmoFrontTrim* Mage = Emblem(TEXT("MageEmblem"), portfolio::mmo::CHARACTER_CLASS_MAGE);
	UMmoFrontTrim* Archer = Emblem(TEXT("ArcherEmblem"), portfolio::mmo::CHARACTER_CLASS_ARCHER);
	UI_BIND(Model, bKnightSelected, Knight, SetPicked);
	UI_BIND(Model, bMageSelected, Mage, SetPicked);
	UI_BIND(Model, bArcherSelected, Archer, SetPicked);
	UI_BIND(Model, bDemoSelected, DemoButton, SetSelected);
	UI_BIND(Model, DemoVisibility, DemoButton, SetVisibility);
	UI_BIND(Model, bCreateWaiting, CreateButton, SetWaiting);
}

void UMmoCharacterCreateWidget::ShowClass(int32 Class)
{
	const UMmoCharacterCreateViewModel* Model = ViewModel;
	for (int32 Index = 0; Index < TraitCount && Model; ++Index)
	{
		UiBind::Find<UProgressBar>(*this, *FString::Printf(TEXT("Trait%dBar"), Index))->SetPercent(Model->Traits.IsValidIndex(Index) ? Model->Traits[Index] : 0.f);
	}
	for (int32 Index = 0; Index < SkillCount && Model; ++Index)
	{
		UTexture2D* Icon = Model->SkillIcons.IsValidIndex(Index) ? Model->SkillIcons[Index].Get() : nullptr;
		UiBind::Find<UWidget>(*this, *FString::Printf(TEXT("Skill%d"), Index))->SetVisibility(Icon ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
		if (Icon)
		{
			UiBind::Find<UImage>(*this, *FString::Printf(TEXT("Skill%dIcon"), Index))->SetBrushResourceObject(Icon);
			UiBind::Find<UTextBlock>(*this, *FString::Printf(TEXT("Skill%dName"), Index))->SetText(Model->SkillNames[Index]);
		}
	}
}
