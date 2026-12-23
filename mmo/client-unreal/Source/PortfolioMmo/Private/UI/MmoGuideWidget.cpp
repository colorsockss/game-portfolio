#include "UI/MmoGuideWidget.h"

#include "Components/HorizontalBox.h"
#include "Components/TextBlock.h"
#include "Engine/LocalPlayer.h"
#include "UI/MmoButtonWidget.h"
#include "Screen/MmoScreens.h"
#include "UiScreenManager.h"
#include "UI/ViewModels/MmoViewModel.h"

const TArray<FMmoGuideCell>& UMmoGuideWidget::PointerCells()
{
	static const TArray<FMmoGuideCell> Cells = {
		{ TEXT("guide.move"), { EMmoAction::MoveForward, EMmoAction::MoveLeft, EMmoAction::MoveBack, EMmoAction::MoveRight }, TEXT(" ") },
		{ TEXT("guide.walk"), {}, TEXT(""), nullptr, TEXT("guide.leftClick") },
		{ TEXT("guide.camera"), {}, TEXT(""), nullptr, TEXT("guide.rightDrag") },
		{ TEXT("guide.nearest"), { EMmoAction::TargetNearest } },
		{ TEXT("hud.attack"), { EMmoAction::Attack } },
		{ TEXT("guide.interact"), { EMmoAction::Interact } },
		{ TEXT("guide.slots"), { EMmoAction::Slot1, EMmoAction::Slot8 }, TEXT(" – ") },
		{ TEXT("hud.forceAttack"), { EMmoAction::ForceAttack } },
		{ TEXT("hud.auto"), { EMmoAction::AutoHunt } },
		{ TEXT("menu.bag"), { EMmoAction::Bag } },
		{ TEXT("menu.character"), { EMmoAction::Character } },
		{ TEXT("menu.skills"), { EMmoAction::Skills } },
		{ TEXT("menu.quest"), { EMmoAction::Quest } },
		{ TEXT("menu.map"), { EMmoAction::Map } },
		{ TEXT("guide.chat"), { EMmoAction::Chat } },
		{ TEXT("menu.settings"), { EMmoAction::Back } },
	};
	return Cells;
}

const TArray<FMmoGuideCell>& UMmoGuideWidget::TouchCells()
{
	const auto Icon = [](const TCHAR* Label, const TCHAR* Picture) { return FMmoGuideCell{ Label, {}, TEXT(""), Picture }; };
	const auto Gesture = [](const TCHAR* Label, const TCHAR* Text) { return FMmoGuideCell{ Label, {}, TEXT(""), nullptr, Text }; };
	static const TArray<FMmoGuideCell> Cells = {
		Icon(TEXT("guide.move"), TEXT("/Game/UI/Art/T_JoystickThumb")),
		Gesture(TEXT("guide.target"), TEXT("guide.tap")),
		Gesture(TEXT("guide.camera"), TEXT("guide.drag")),
		Icon(TEXT("hud.attack"), TEXT("/Game/UI/Icons/action_attack")),
		Icon(TEXT("guide.nearest"), TEXT("/Game/UI/Icons/action_target")),
		Icon(TEXT("guide.interact"), TEXT("/Game/UI/Icons/action_interact")),
		Icon(TEXT("hud.forceAttack"), TEXT("/Game/UI/Icons/action_force")),
		Icon(TEXT("hud.auto"), TEXT("/Game/UI/Icons/action_auto")),
		Gesture(TEXT("guide.slots"), TEXT("guide.belt")),
		Gesture(TEXT("menu.map"), TEXT("guide.minimap")),
		Icon(TEXT("menu.bag"), TEXT("/Game/UI/Icons/menu_bag")),
		Icon(TEXT("menu.character"), TEXT("/Game/UI/Icons/menu_character")),
		Icon(TEXT("menu.skills"), TEXT("/Game/UI/Icons/menu_skills")),
		Icon(TEXT("menu.quest"), TEXT("/Game/UI/Icons/menu_quest")),
		Icon(TEXT("menu.settings"), TEXT("/Game/UI/Icons/menu_settings")),
	};
	return Cells;
}

void UMmoGuideWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	const bool bTouch = UMmoButtonWidget::IsTouchDevice();
	UiBind::Find<UHorizontalBox>(*this, TEXT("PointerCells"))->SetVisibility(bTouch ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	UiBind::Find<UHorizontalBox>(*this, TEXT("TouchCells"))->SetVisibility(bTouch ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	// 키 이름은 키 표(89)에서 채운다. 키가 바뀌어도 안내가 어긋나지 않는다.
	for (int32 Index = 0; Index < PointerCells().Num(); ++Index)
	{
		const FMmoGuideCell& Cell = PointerCells()[Index];
		if (Cell.Gesture)
		{
			continue;
		}
		const FString Keys = FString::JoinBy(Cell.Actions, Cell.Joint, [](EMmoAction Action) { return MmoKeys::Hint(Action).ToString(); });
		UiBind::Find<UTextBlock>(*this, *FString::Printf(TEXT("PointerCap%d"), Index))->SetText(FText::FromString(Keys));
	}
	CloseButton->OnClicked().AddUObject(GetOwningLocalPlayer()->GetSubsystem<UUiScreenManager>(), &UUiScreenManager::Close, UiCore::FScreenId(MmoScreen::EScreen::Guide));
}
