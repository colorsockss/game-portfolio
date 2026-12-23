#pragma once

#include "CoreMinimal.h"
#include <optional>

#include "UiCore/ScreenStack.h"
#include "UiCore/TouchOwners.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "Tickable.h"

#include "UiScreenManager.generated.h"

struct FStreamableHandle;
class IInputProcessor;
class UUiRoot;
class UUiViewModel;
class UUserWidget;
struct FUIInputConfig;

/**
 * 화면 관리자. 뿌리 위젯(UUiRoot)의 층에 화면을 올리고 내리며, 무엇이 열렸는지와 뒤로 가기, 입력 모드는 FScreenStack의 판단을 따른다.
 * 화면은 번호(FScreenId)이고, 층·뒤로 가기·입력·위젯 에셋은 게임이 준 화면 표(SetRules)에서 읽는다.
 * 화면은 위젯 블루프린트를 비동기로 불러와 만들고, 닫아도 지우지 않고 다음에 다시 쓴다.
 * 화면의 뷰모델(UUiViewModel)도 여기서 만들어 가지고, 프레임마다 한 번 Update를 부른다(Tick).
 * 게임을 모른다: 언제 무엇을 여는지(로그인, 입장, 죽음, 끊김)는 게임의 흐름(UMmoUiFlow)이 정하고, 여기서 게임으로 가는 길은 아래의 델리게이트뿐이다.
 */
UCLASS()
class PORTFOLIOUI_API UUiScreenManager : public ULocalPlayerSubsystem, public FTickableGameObject
{
	GENERATED_BODY()

public:
	/** 화면이 보이게 된 뒤에 부른다(이미 만든 화면이면 바로). */
	using FOnShown = TFunction<void(UUserWidget&)>;

	DECLARE_MULTICAST_DELEGATE_OneParam(FOnScreen, UiCore::FScreenId);
	DECLARE_MULTICAST_DELEGATE_TwoParams(FOnScreenWidget, UiCore::FScreenId, UUserWidget&);
	DECLARE_DELEGATE_RetVal_OneParam(bool, FOnBack, std::optional<UiCore::FScreenId>);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void PlayerControllerChanged(APlayerController* NewPlayerController) override;

	/** 만든 뷰모델을 모두 Update한다. 월드의 틱에서 돌아 Slate가 그리기 전에 값이 맞는다. */
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual ETickableTickType GetTickableTickType() const override { return IsTemplate() ? ETickableTickType::Never : ETickableTickType::Always; }
	virtual UWorld* GetTickableGameObjectWorld() const override { return GetWorld(); }

	/** 그 클래스의 화면 뷰모델. 처음 달라고 할 때 만들어 한 번 채우고, 앱이 끝날 때까지 가진다(화면 위젯을 닫아도 다시 쓰는 것과 같음). */
	template <typename T>
	T* ViewModel()
	{
		return CastChecked<T>(ViewModelOf(T::StaticClass()));
	}

	/** 이미 만든 뷰모델만 준다(없으면 nullptr. 만들지 않는다). */
	template <typename T>
	T* FindViewModel() const
	{
		return Cast<T>(ViewModels.FindRef(T::StaticClass()));
	}

	/** 게임의 화면 표를 준다. 화면을 열기 전에 한 번 부른다. */
	void SetRules(UiCore::FRuleOf Rules);

	/** 화면을 연다. 이미 열려 있으면 그 층의 맨 위로 올린다. */
	void Open(UiCore::FScreenId Screen, FOnShown OnShown = nullptr);

	void Close(UiCore::FScreenId Screen);

	bool IsOpen(UiCore::FScreenId Screen) const { return Stack.IsOpen(Screen); }
	const UiCore::FScreenStack& Screens() const { return Stack; }

	/** 그 화면의 만든 위젯(아직 만들지 않았으면 nullptr). */
	UUserWidget* Widget(UiCore::FScreenId Screen) const;

	/** 화면의 위젯 클래스를 미리 불러와 그 화면을 처음 만들 때까지 잡아 둔다(열 때 기다리지 않게). */
	void Preload(UiCore::FScreenId Screen);

	/** 화면의 위젯 클래스 경로(화면 표의 에셋에서 만든다. 여러 화면을 한꺼번에 미리 불러올 때 씀). */
	FSoftClassPath ClassPath(UiCore::FScreenId Screen) const;

	/** 위젯 블루프린트의 패키지 경로 → 그것이 만든 클래스(…/WBP_X.WBP_X_C). */
	static FSoftClassPath ClassOf(const FString& Package);

	/** 뒤로 가기(Esc, Android 뒤로 버튼). CommonUI가 맨 위 화면(UUiScreenWidget)에 준 뒤로 가기가 여기로 온다. OnBack이 처리하지 않으면 표가 고른 화면을 닫는다. */
	void Back();

	/** 지금의 입력 설정: 입력 모드(InputMode)를 CommonUI의 설정으로 옮긴 것. 화면 위젯도 이것을 답한다. */
	FUIInputConfig InputConfig() const;

	/** 화면 규칙 표의 입력 모드. 덮여 있으면(SetCovered) Ui다. */
	UiCore::EInputMode InputMode() const { return bCovered ? UiCore::EInputMode::Ui : Stack.InputMode(); }

	/** 전체 화면 덮개(불러오는 중)가 떠 있는 동안 게임이 입력을 받지 않게 한다. */
	void SetCovered(bool bInCovered);

	/** 뿌리 위젯의 층(이름표, HUD, 창, 팝업, 알림)을 모두 감추거나 다시 보인다. */
	void ToggleHidden();

	/** 뿌리 위젯. 컨트롤러가 처음 생기기 전에는 없다. */
	UUiRoot* GetRoot() const { return Root; }

	/** 손가락마다의 주인(조이스틱, 버튼, 카메라). 위젯과 컨트롤러가 누를 때 가지고, 뗄 때는 입력 전처리기가 놓는다. */
	UiCore::FTouchOwners& TouchOwners() { return Touches; }

	/** 뿌리 위젯을 만들었다(컨트롤러가 처음 생길 때 한 번). 게임은 여기서 첫 화면을 연다. */
	FSimpleMulticastDelegate OnRootCreated;

	/** 이 프레임의 뷰모델 Update를 마쳤다. */
	FSimpleMulticastDelegate OnRefreshed;

	/** 입력 모드를 다시 적용했다(화면을 열거나 닫을 때, 덮개가 바뀔 때). */
	FSimpleMulticastDelegate OnInputModeChanged;

	/** 화면의 위젯을 처음 만들었다(층에 놓기 전, 화면마다 한 번). 게임이 그 위젯을 꾸미거나 다른 위젯에 알리는 자리다. */
	FOnScreenWidget OnScreenCreated;

	/** 화면이 층에 놓였다. */
	FOnScreen OnScreenShown;

	/** 화면을 닫았다(열려 있지 않던 화면을 닫으라고 해도 부른다). */
	FOnScreen OnScreenClosed;

	/** 화면의 위젯 클래스가 없어 만들지 못했다(위젯 블루프린트를 다시 생성해야 함). */
	FOnScreen OnScreenMissing;

	/**
	 * 뒤로 가기를 관리자보다 먼저 본다. 인자는 표가 고른 닫을 화면이고, 닫을 화면이 없으면 비어 있다.
	 * true를 답하면 관리자는 아무것도 하지 않는다(화면이 스스로 답했거나, 닫을 화면이 없을 때의 일을 게임이 했다).
	 */
	FOnBack OnBack;

private:
	UUiViewModel* ViewModelOf(UClass* Class);
	void UpdateViewModels();
	void Show(UiCore::FScreenId Screen, UUserWidget& Widget, const FOnShown& OnShown);
	void ApplyInputMode();
	APlayerController* PlayerController() const;

	/** 뷰모델의 클래스 → 만든 뷰모델. */
	UPROPERTY()
	TMap<TObjectPtr<UClass>, TObjectPtr<UUiViewModel>> ViewModels;

	UPROPERTY()
	TObjectPtr<UUiRoot> Root;

	/** 화면의 번호 → 만든 위젯. */
	UPROPERTY()
	TMap<uint8, TObjectPtr<UUserWidget>> Widgets;

	/** 화면의 번호 → 미리 불러온 위젯 클래스의 핸들(Preload). 그 화면을 만들면 놓는다. */
	TMap<uint8, TSharedPtr<FStreamableHandle>> Preloads;

	UiCore::FScreenStack Stack;
	bool bCovered = false;

	UiCore::FTouchOwners Touches;
	/** 모든 터치의 뗌을 위젯보다 먼저 보는 Slate 입력 전처리기(손가락의 주인을 놓음). */
	TSharedPtr<IInputProcessor> TouchReleaser;
};
