#include "UiScreenManager.h"

#include "Blueprint/UserWidget.h"
#include "Containers/Ticker.h"
#include "Engine/AssetManager.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "Input/CommonUIActionRouterBase.h"
#include "UiRoot.h"
#include "UiViewModel.h"

DEFINE_LOG_CATEGORY_STATIC(LogUiScreens, Log, All);

using UiCore::FScreenId;

/** 터치를 떼면(위젯이 잡았든 뷰포트든) 그 손가락의 주인을 놓는다. 이벤트는 먹지 않는다. */
class FUiTouchReleaser : public IInputProcessor
{
public:
	explicit FUiTouchReleaser(UiCore::FTouchOwners& InOwners) : Owners(InOwners) {}

	virtual void Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor) override {}

	virtual bool HandleMouseButtonUpEvent(FSlateApplication& SlateApp, const FPointerEvent& Event) override
	{
		if (Event.IsTouchEvent())
		{
			Owners.Release(Event.GetPointerIndex());
		}
		return false;
	}

	virtual const TCHAR* GetDebugName() const override { return TEXT("MmoTouchReleaser"); }

private:
	UiCore::FTouchOwners& Owners;
};

void UUiScreenManager::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	if (FSlateApplication::IsInitialized())
	{
		TouchReleaser = MakeShared<FUiTouchReleaser>(Touches);
		FSlateApplication::Get().RegisterInputPreProcessor(TouchReleaser);
	}
}

void UUiScreenManager::Deinitialize()
{
	if (TouchReleaser && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().UnregisterInputPreProcessor(TouchReleaser);
	}
	Super::Deinitialize();
}

void UUiScreenManager::Tick(float DeltaTime)
{
	UpdateViewModels();
	OnRefreshed.Broadcast();
}

void UUiScreenManager::UpdateViewModels()
{
	for (const TPair<TObjectPtr<UClass>, TObjectPtr<UUiViewModel>>& Pair : ViewModels)
	{
		Pair.Value->Update();
	}
}

TStatId UUiScreenManager::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UUiScreenManager, STATGROUP_Tickables);
}

UUiViewModel* UUiScreenManager::ViewModelOf(UClass* Class)
{
	if (UUiViewModel* Found = ViewModels.FindRef(Class))
	{
		return Found;
	}
	UUiViewModel* Created = NewObject<UUiViewModel>(this, Class);
	ViewModels.Add(Class, Created);
	Created->Start();
	Created->Update();
	return Created;
}

void UUiScreenManager::PlayerControllerChanged(APlayerController* NewPlayerController)
{
	Super::PlayerControllerChanged(NewPlayerController);
	if (!NewPlayerController || Root)
	{
		return;
	}
	// 레벨이 하나라 컨트롤러가 처음 생길 때 한 번 뿌리를 만든다. 첫 화면은 게임이 연다.
	Root = CreateWidget<UUiRoot>(NewPlayerController, UUiRoot::StaticClass());
	Root->AddToViewport();
	OnRootCreated.Broadcast();
}

void UUiScreenManager::SetRules(UiCore::FRuleOf Rules)
{
	Stack = UiCore::FScreenStack(Rules);
}

void UUiScreenManager::Open(FScreenId Screen, FOnShown OnShown)
{
	Stack.Open(Screen);
	ApplyInputMode();
	if (UUserWidget* Found = Widgets.FindRef(Screen.Value))
	{
		Show(Screen, *Found, OnShown);
		return;
	}

	const FSoftClassPath Path = ClassPath(Screen);
	UAssetManager::GetStreamableManager().RequestAsyncLoad(Path, FStreamableDelegate::CreateWeakLambda(this, [this, Screen, Path, OnShown]
	{
		// 불러오는 동안 닫혔으면 만들지 않는다. 같은 화면을 두 번 연 경우 먼저 끝난 쪽이 만든 위젯을 쓴다.
		if (!Stack.IsOpen(Screen) || !Root)
		{
			return;
		}
		UUserWidget* Created = Widgets.FindRef(Screen.Value);
		if (!Created)
		{
			UClass* Class = Path.ResolveClass();
			if (!Class)
			{
				UE_LOG(LogUiScreens, Error, TEXT("Widget class %s is missing. Regenerate the widget blueprints."), *Path.ToString());
				OnScreenMissing.Broadcast(Screen);
				return;
			}
			Created = CreateWidget<UUserWidget>(PlayerController(), Class);
			Widgets.Add(Screen.Value, Created);
			Preloads.Remove(Screen.Value);
			OnScreenCreated.Broadcast(Screen, *Created);
		}
		Show(Screen, *Created, OnShown);
		// 불러오기는 그 프레임의 Tick이 지난 뒤에 끝난다. 여기서 채우지 않으면 화면을 열기 전의 값으로 자리를 잡는다(Show).
		UpdateViewModels();
	}));
}

void UUiScreenManager::Close(FScreenId Screen)
{
	UUserWidget* Found = Widgets.FindRef(Screen.Value);
	if (!Stack.IsOpen(Screen) && (!Found || !Found->GetParent()))
	{
		// 이미 닫힌 화면이다. 입력 모드를 다시 걸면 쓰고 있던 채팅의 포커스가 빠진다.
		return;
	}
	Stack.Close(Screen);
	if (Found)
	{
		Found->RemoveFromParent();
	}
	ApplyInputMode();
	OnScreenClosed.Broadcast(Screen);
}

UUserWidget* UUiScreenManager::Widget(FScreenId Screen) const
{
	return Widgets.FindRef(Screen.Value);
}

void UUiScreenManager::Preload(FScreenId Screen)
{
	if (!Widgets.Contains(Screen.Value))
	{
		Preloads.Add(Screen.Value, UAssetManager::GetStreamableManager().RequestAsyncLoad(ClassPath(Screen)));
	}
}

FSoftClassPath UUiScreenManager::ClassPath(FScreenId Screen) const
{
	return ClassOf(UTF8_TO_TCHAR(Stack.RuleOf(Screen).Asset));
}

FSoftClassPath UUiScreenManager::ClassOf(const FString& Package)
{
	return FSoftClassPath(FString::Printf(TEXT("%s.%s_C"), *Package, *FPaths::GetBaseFilename(Package)));
}

void UUiScreenManager::Back()
{
	const std::optional<FScreenId> Target = Stack.BackTarget();
	if (OnBack.IsBound() && OnBack.Execute(Target))
	{
		return;
	}
	if (Target)
	{
		Close(*Target);
	}
}

void UUiScreenManager::ToggleHidden()
{
	if (Root)
	{
		Root->SetVisibility(Root->GetVisibility() == ESlateVisibility::Collapsed ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}
}

void UUiScreenManager::Show(FScreenId Screen, UUserWidget& Widget, const FOnShown& OnShown)
{
	const bool bNew = !Widget.GetParent();
	Root->AddToLayer(Stack.RuleOf(Screen).Layer, Widget);
	if (bNew)
	{
		// 엔진은 글의 자동 줄바꿈과 화면에 맞춘 축소(ScaleBox)를 한 번 그린 뒤에야 맞춘다. 첫 프레임은 투명하게 그려 자리를 잡고 다음 프레임부터 보인다.
		// 코어 티커는 그 프레임을 그린 뒤에 돈다.
		Widget.SetRenderOpacity(0.f);
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(&Widget, [&Widget](float)
		{
			Widget.SetRenderOpacity(1.f);
			return false;
		}));
	}
	OnScreenShown.Broadcast(Screen);
	if (OnShown)
	{
		OnShown(Widget);
	}
}

FUIInputConfig UUiScreenManager::InputConfig() const
{
	if (InputMode() == UiCore::EInputMode::Ui)
	{
		// 게임은 키와 터치를 받지 않는다.
		return FUIInputConfig(ECommonInputMode::Menu, EMouseCaptureMode::NoCapture, EMouseLockMode::DoNotLock, false);
	}
	// 커서는 보이고, 마우스 버튼을 누른 동안만 뷰포트가 마우스를 잡는다(오른쪽 끌기로 카메라를 돌린다).
	// 잡는 동안 커서를 감추면 포인터가 제자리에 묶여 터치의 끄는 자리가 갱신되지 않으므로 감추지 않는다.
	return FUIInputConfig(ECommonInputMode::All, EMouseCaptureMode::CaptureDuringMouseDown, EMouseLockMode::DoNotLock, false);
}

void UUiScreenManager::SetCovered(bool bInCovered)
{
	bCovered = bInCovered;
	ApplyInputMode();
}

void UUiScreenManager::ApplyInputMode()
{
	// 표가 정한 설정을 CommonUI에 넣는다. 맨 위 화면이 바뀔 때는 CommonUI가 그 화면에 물어 같은 답(InputConfig)을 다시 넣는다.
	const FUIInputConfig Config = InputConfig();
	if (UCommonUIActionRouterBase* Router = GetLocalPlayer()->GetSubsystem<UCommonUIActionRouterBase>())
	{
		Router->SetActiveUIInputConfig(Config);
	}
	if (Config.GetInputMode() != ECommonInputMode::Menu)
	{
		// 글 상자에 남은 초점을 게임으로 돌려야 키가 뷰포트(CommonUI와 컨트롤러)에 간다.
		FSlateApplication::Get().SetAllUserFocusToGameViewport();
	}
	OnInputModeChanged.Broadcast();
}

APlayerController* UUiScreenManager::PlayerController() const
{
	return GetLocalPlayer()->GetPlayerController(GetLocalPlayer()->GetWorld());
}
