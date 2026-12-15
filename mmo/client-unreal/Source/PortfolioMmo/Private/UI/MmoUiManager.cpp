#include "UI/MmoUiManager.h"
#include "UI/MmoCharacterSelectWidget.h"
#include "UI/MmoChatWidget.h"
#include "UI/MmoLoadingScreen.h"
#include "UI/MmoHudWidget.h"

#include <utility>

#include "Game/MmoGameUserSettings.h"
#include "Kismet/KismetSystemLibrary.h"

#include "World/DevCommand.h"
#include "World/GuideSeen.h"

#include "UI/MmoText.h"
#include "Blueprint/UserWidget.h"
#include "Engine/AssetManager.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "Game/MmoCueSubsystem.h"
#include "Game/MmoEntitySubsystem.h"
#include "Game/MmoPlayerController.h"
#include "GameFramework/PlayerController.h"
#include "Input/MmoKeys.h"
#include "Net/MmoConnection.h"
#include "Net/MmoSession.h"
#include "UI/MmoButtonWidget.h"
#include "UI/MmoConfirmWidget.h"
#include "UI/MmoItemDetailWidget.h"
#include "UI/MmoEnchantWidget.h"
#include "UI/MmoNoticeWidget.h"
#include "UI/MmoQuantityWidget.h"
#include "UI/MmoTextBlock.h"
#include "UI/MmoUiPaths.h"
#include "UI/MmoUiRoot.h"


using MmoScreen::EScreen;

namespace
{
	uint8 Key(EScreen Screen)
	{
		return static_cast<uint8>(Screen);
	}

	FSoftClassPath ClassOf(EScreen Screen)
	{
		switch (Screen)
		{
		case EScreen::Login:
			return MmoUiPaths::ClassOf(MmoUiPaths::Login);
		case EScreen::CharacterSelect:
			return MmoUiPaths::ClassOf(MmoUiPaths::CharacterSelect);
		case EScreen::CharacterCreate:
			return MmoUiPaths::ClassOf(MmoUiPaths::CharacterCreate);
		case EScreen::Hud:
			return MmoUiPaths::ClassOf(MmoUiPaths::Hud);
		case EScreen::Settings:
			return MmoUiPaths::ClassOf(MmoUiPaths::Settings);
		case EScreen::Confirm:
			return MmoUiPaths::ClassOf(MmoUiPaths::Confirm);
		case EScreen::Quantity:
			return MmoUiPaths::ClassOf(MmoUiPaths::Quantity);
		case EScreen::Death:
			return MmoUiPaths::ClassOf(MmoUiPaths::Death);
		case EScreen::Character:
			return MmoUiPaths::ClassOf(MmoUiPaths::Character);
		case EScreen::Inventory:
			return MmoUiPaths::ClassOf(MmoUiPaths::Inventory);
		case EScreen::ItemDetail:
			return MmoUiPaths::ClassOf(MmoUiPaths::ItemDetail);
		case EScreen::Enchant:
			return MmoUiPaths::ClassOf(MmoUiPaths::Enchant);
		case EScreen::Skills:
			return MmoUiPaths::ClassOf(MmoUiPaths::Skills);
		case EScreen::Shop:
			return MmoUiPaths::ClassOf(MmoUiPaths::Shop);
		case EScreen::Craft:
			return MmoUiPaths::ClassOf(MmoUiPaths::Craft);
		case EScreen::Quest:
			return MmoUiPaths::ClassOf(MmoUiPaths::Quest);
		case EScreen::Storage:
			return MmoUiPaths::ClassOf(MmoUiPaths::Storage);
		case EScreen::Map:
			return MmoUiPaths::ClassOf(MmoUiPaths::Map);
		case EScreen::Party:
			return MmoUiPaths::ClassOf(MmoUiPaths::Party);
		}
		checkNoEntry();
		return {};
	}
}

/** 터치를 떼면(위젯이 잡았든 뷰포트든) 그 손가락의 주인을 놓는다. 이벤트는 먹지 않는다. */
class FMmoTouchReleaser : public IInputProcessor
{
public:
	explicit FMmoTouchReleaser(MmoScreen::FTouchOwners& InOwners) : Owners(InOwners) {}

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
	MmoScreen::FTouchOwners& Owners;
};

void UMmoUiManager::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	// 기기에 남긴 설정의 엔진 쪽(프레임 상한, 해상도 배율, 그림자, 카메라 흔들림)을 시작할 때 적용한다(77. 소리는 월드에 들어갈 때).
	UMmoGameUserSettings::Get().ApplyMmo(nullptr);
	if (FSlateApplication::IsInitialized())
	{
		TouchReleaser = MakeShared<FMmoTouchReleaser>(Touches);
		FSlateApplication::Get().RegisterInputPreProcessor(TouchReleaser);
		KeyCodeInput = MakeShared<FMmoKeyCodeInput>();
#if !UE_BUILD_SHIPPING
		// 개발용: -MmoStats면 시연 표시를 켠 채 시작한다(클릭 없이 확인하고 영상을 찍는 데 씀).
		bShowStats = FParse::Param(FCommandLine::Get(), TEXT("MmoStats"));
#endif
		FSlateApplication::Get().RegisterInputPreProcessor(KeyCodeInput);
	}
	UMmoSession& Net = Session();
	PacketHandle = Net.OnPacket.AddUObject(this, &UMmoUiManager::HandlePacket);
	LanguageHandle = Net.OnLanguageChanged.AddUObject(this, &UMmoUiManager::RefreshTexts);
	ClosedHandle = Net.OnClosed.AddUObject(this, &UMmoUiManager::HandleClosed);
	ReconnectHandle = Net.OnReconnecting.AddUObject(this, &UMmoUiManager::HandleReconnecting);
}

void UMmoUiManager::Deinitialize()
{
	if (TouchReleaser && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().UnregisterInputPreProcessor(TouchReleaser);
	}
	if (KeyCodeInput && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().UnregisterInputPreProcessor(KeyCodeInput);
	}
	if (UMmoSession* Net = GetLocalPlayer()->GetGameInstance()->GetSubsystem<UMmoSession>())
	{
		Net->OnPacket.Remove(PacketHandle);
		Net->OnClosed.Remove(ClosedHandle);
		Net->OnReconnecting.Remove(ReconnectHandle);
		Net->OnLanguageChanged.Remove(LanguageHandle);
	}
	if (Loading)
	{
		Loading->RemoveFromParent();
	}
	Super::Deinitialize();
}

void UMmoUiManager::PlayerControllerChanged(APlayerController* NewPlayerController)
{
	Super::PlayerControllerChanged(NewPlayerController);
	if (!NewPlayerController || Root)
	{
		return;
	}
	// 레벨이 하나라 컨트롤러가 처음 생길 때 한 번 뿌리를 만들고 로그인 화면을 연다.
	Root = CreateWidget<UMmoUiRoot>(NewPlayerController, UMmoUiRoot::StaticClass());
	Root->AddToViewport();
	BeginLoading(EScreen::Login, TEXT("login.logIn"));
	Open(EScreen::Login);
	// 입장과 동시에 전투가 시작되어도 체력과 단축키가 늦게 뜨지 않도록 미리 요청한다.
	PendingHud = UAssetManager::GetStreamableManager().RequestAsyncLoad(ClassOf(EScreen::Hud));
}

void UMmoUiManager::BeginLoading(EScreen Destination, const TCHAR* MessageKey)
{
	if (!Loading)
	{
		Loading = CreateWidget<UMmoLoadingScreen>(PlayerController(), UMmoLoadingScreen::StaticClass());
	}
	Transition.Begin(Destination);
	Loading->SetMessage(MmoText::Get(GetLocalPlayer(), MessageKey));
	if (!Loading->IsInViewport())
	{
		Loading->AddToViewport(100);
	}
	ApplyInputMode();
}

void UMmoUiManager::TickLoading(float DeltaTime)
{
	if (!Transition.Active())
	{
		return;
	}
	const EScreen Destination = Transition.Target();
	const UUserWidget* Widget = Widgets.FindRef(Key(Destination));
	bool bScreenReady = Stack.IsOpen(Destination) && Widget && Widget->GetParent();
	if (Destination == EScreen::CharacterSelect && bScreenReady)
	{
		bScreenReady = CastChecked<UMmoCharacterSelectWidget>(Widget)->EnsurePreviewCamera();
	}
	bool bFieldReady = false;
	if (Destination == EScreen::Hud && bScreenReady)
	{
		const APlayerController* PC = PlayerController();
		const auto& World = Session().World();
		const UMmoEntitySubsystem* Entities = GetLocalPlayer()->GetWorld()->GetSubsystem<UMmoEntitySubsystem>();
		bFieldReady = World.SelfEntity() && Entities && Entities->EntryReady() && PC && PC->GetPawn()
			&& PC->GetPawn() == Entities->FindActor(World.SelfId()) && PC->GetViewTarget() == PC->GetPawn();
	}
	const double Opacity = Transition.Advance(DeltaTime, bScreenReady, bFieldReady);
	if (Transition.Active())
	{
		Loading->SetRenderOpacity(static_cast<float>(Opacity));
	}
	else
	{
		EndLoading();
	}
}

void UMmoUiManager::EndLoading()
{
	Transition.End();
	if (Loading && Loading->IsInViewport())
	{
		Loading->RemoveFromParent();
		ApplyInputMode();
	}
}

void UMmoUiManager::Open(EScreen Screen, FOnShown OnShown)
{
	Stack.Open(Screen);
	ApplyInputMode();
	if (UUserWidget* Widget = Widgets.FindRef(Key(Screen)))
	{
		Show(Screen, *Widget, OnShown);
		return;
	}

	const FSoftClassPath Path = ClassOf(Screen);
	UAssetManager::GetStreamableManager().RequestAsyncLoad(Path, FStreamableDelegate::CreateWeakLambda(this, [this, Screen, Path, OnShown]
	{
		// 불러오는 동안 닫혔으면 만들지 않는다. 같은 화면을 두 번 연 경우 먼저 끝난 쪽이 만든 위젯을 쓴다.
		if (!Stack.IsOpen(Screen) || !Root)
		{
			return;
		}
		UUserWidget* Widget = Widgets.FindRef(Key(Screen));
		if (!Widget)
		{
			UClass* Class = Path.ResolveClass();
			if (!Class)
			{
				if (Transition.To(Screen))
				{
					EndLoading();
				}
				UE_LOG(LogMmoNet, Error, TEXT("Widget class %s is missing. Run the MmoCreateWidgets commandlet."), *Path.ToString());
				return;
			}
			Widget = CreateWidget<UUserWidget>(PlayerController(), Class);
			Widgets.Add(Key(Screen), Widget);
			if (Screen == EScreen::Hud)
			{
				PendingHud.Reset();
			}
		}
		Show(Screen, *Widget, OnShown);
	}));
}

void UMmoUiManager::Close(EScreen Screen)
{
	Stack.Close(Screen);
	if (UUserWidget* Widget = Widgets.FindRef(Key(Screen)))
	{
		Widget->RemoveFromParent();
	}
	ApplyInputMode();
}

void UMmoUiManager::Back()
{
	UMmoSession* Session = GetLocalPlayer()->GetGameInstance()->GetSubsystem<UMmoSession>();
	switch (Stack.Back(Session->Combat().Target() != 0))
	{
	case MmoScreen::FScreenStack::EBack::Close:
		Close(*Stack.BackTarget());
		break;
	case MmoScreen::FScreenStack::EBack::ReleaseTarget:
		if (const std::optional<portfolio::mmo::Packet> Stop = Session->Combat().SetTarget(0))
		{
			Session->Send(*Stop);
		}
		break;
	case MmoScreen::FScreenStack::EBack::OpenSettings:
		Open(EScreen::Settings);
		break;
	case MmoScreen::FScreenStack::EBack::None:
		break;
	}
}

void UMmoUiManager::RefreshTexts()
{
	// 키로 채운 버튼과 글 상자를 다시 채운다. 코드가 채우는 글(상태 줄, HUD)은 화면이 Strings의 Version을 보고 다시 채운다.
	for (TObjectIterator<UMmoButtonWidget> It; It; ++It)
	{
		if (It->GetWorld() == GetLocalPlayer()->GetWorld())
		{
			It->RefreshText();
		}
	}
	for (TObjectIterator<UMmoTextBlock> It; It; ++It)
	{
		if (It->GetWorld() == GetLocalPlayer()->GetWorld())
		{
			It->RefreshText();
		}
	}
}

void UMmoUiManager::ToggleHidden()
{
	if (Root)
	{
		Root->SetVisibility(Root->GetVisibility() == ESlateVisibility::Collapsed ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}
}

void UMmoUiManager::ShowNotice(const FText& Message)
{
	if (Notice)
	{
		Notice->Show(Message);
		return;
	}
	const FSoftClassPath Path = MmoUiPaths::ClassOf(MmoUiPaths::Notice);
	UAssetManager::GetStreamableManager().RequestAsyncLoad(Path, FStreamableDelegate::CreateWeakLambda(this, [this, Path, Message]
	{
		if (!Root)
		{
			return;
		}
		if (!Notice)
		{
			Notice = CreateWidget<UMmoNoticeWidget>(PlayerController(), Path.ResolveClass());
			Root->AddNotice(*Notice);
		}
		Notice->Show(Message);
	}));
}

void UMmoUiManager::Confirm(const FText& Message, TFunction<void()> OnYes, TFunction<void()> OnNo, const TCHAR* YesKey, const TCHAR* NoKey)
{
	bInvitePopup = false;
	Open(EScreen::Confirm, [Message, OnYes = MoveTemp(OnYes), OnNo = MoveTemp(OnNo), YesKey, NoKey](UUserWidget& Widget)
	{
		CastChecked<UMmoConfirmWidget>(&Widget)->SetUp(Message, OnYes, OnNo, YesKey, NoKey);
	});
}

void UMmoUiManager::UpdateInvite()
{
	MmoWorld::FParty& Party = Session().Party();
	Party.ExpireInvite(Session().World().Clock().Now(FPlatformTime::Seconds()));
	// 답하지 않은 초대가 만료되면 팝업도 닫는다(42).
	if (bInvitePopup && !Party.Invite())
	{
		bInvitePopup = false;
		Close(EScreen::Confirm);
	}
}

void UMmoUiManager::TogglePartyWindow()
{
	if (Stack.IsOpen(EScreen::Party))
	{
		Close(EScreen::Party);
	}
	else if (Stack.IsOpen(EScreen::Hud) && !Stack.IsOpen(EScreen::Death))
	{
		Open(EScreen::Party);
	}
}

void UMmoUiManager::Quantity(const FText& Title, int32 Max, TFunction<void(int32)> OnChosen)
{
	Open(EScreen::Quantity, [Title, Max, OnChosen = MoveTemp(OnChosen)](UUserWidget& Widget)
	{
		CastChecked<UMmoQuantityWidget>(&Widget)->SetUp(Title, Max, OnChosen);
	});
}

void UMmoUiManager::LogOut()
{
	Confirm(MmoText::Get(GetLocalPlayer(), TEXT("settings.logOutQuestion")), [this]
	{
		Session().LogOut();
	});
}

void UMmoUiManager::ShowGuide()
{
	FText Text;
	if (UMmoButtonWidget::IsTouchDevice())
	{
		Text = MmoText::Get(GetLocalPlayer(), TEXT("guide.mobile"));
	}
	else
	{
		// PC는 키 표(89)에서 채운다. 이동과 퀵슬롯은 여러 키라 한데 적는다.
		const FString Move = MmoKeys::Hint(EMmoAction::MoveForward).ToString() + MmoKeys::Hint(EMmoAction::MoveLeft).ToString() + MmoKeys::Hint(EMmoAction::MoveBack).ToString() + MmoKeys::Hint(EMmoAction::MoveRight).ToString();
		Text = MmoText::Format(GetLocalPlayer(), TEXT("guide.pc"), {
			Move, MmoKeys::Hint(EMmoAction::Click).ToString(), MmoKeys::Hint(EMmoAction::Attack).ToString(), MmoKeys::Hint(EMmoAction::TargetNearest).ToString(), MmoKeys::Hint(EMmoAction::Interact).ToString(),
			MmoKeys::Hint(EMmoAction::ForceAttack).ToString(), TEXT("1–8"), MmoKeys::Hint(EMmoAction::AutoHunt).ToString(), MmoKeys::Hint(EMmoAction::Bag).ToString(), MmoKeys::Hint(EMmoAction::Character).ToString(),
			MmoKeys::Hint(EMmoAction::Skills).ToString(), MmoKeys::Hint(EMmoAction::Map).ToString(), MmoKeys::Hint(EMmoAction::Chat).ToString(), MmoKeys::Hint(EMmoAction::Back).ToString() });
	}
	const FString Server = Session().ServerAddress();
	const uint64 CharacterId = Session().EnteredCharacterId();
	Confirm(FText::FromString(MmoText::Get(GetLocalPlayer(), TEXT("guide.title")).ToString() + TEXT("\n\n") + Text.ToString()), [Server, CharacterId]
	{
		UMmoGameUserSettings& Settings = UMmoGameUserSettings::Get();
		const FString Key = UTF8_TO_TCHAR(MmoWorld::FGuideSeen::Key(TCHAR_TO_UTF8(*Server), CharacterId).c_str());
		if (!Settings.GuideSeen.Contains(Key))
		{
			Settings.GuideSeen.Add(Key);
			Settings.SaveSettings();
		}
	}, nullptr, TEXT("common.close"), nullptr);
}

void UMmoUiManager::ConfirmCharacterSelect()
{
	Confirm(MmoText::Get(GetLocalPlayer(), TEXT("settings.characterSelectQuestion")), [this] { ReturnToCharacterSelect(); });
}

void UMmoUiManager::QuitGame()
{
	Confirm(MmoText::Get(GetLocalPlayer(), TEXT("settings.quitQuestion")), [this]
	{
		// 월드 안이면 로그아웃과 같은 길(Logout을 보내고 서버가 닫기를 기다림)로 나간 뒤 끝낸다(77).
		if (Session().World().InWorld())
		{
			bQuitting = true;
			Session().LogOut();
			return;
		}
		Session().LogOut();
		UKismetSystemLibrary::QuitGame(GetLocalPlayer()->GetWorld(), nullptr, EQuitPreference::Quit, false);
	});
}

void UMmoUiManager::ReturnToCharacterSelect()
{
	BeginLoading(EScreen::CharacterSelect, TEXT("select.title"));
	Session().LeaveWorld();
	Close(EScreen::Confirm);
	Close(EScreen::Settings);
	Close(EScreen::Character);
	Close(EScreen::Inventory);
	Close(EScreen::ItemDetail);
	Close(EScreen::Enchant);
	Close(EScreen::Skills);
	Close(EScreen::Shop);
	Close(EScreen::Craft);
	Close(EScreen::Quest);
	Close(EScreen::Storage);
	Close(EScreen::Map);
	Close(EScreen::Party);
	Close(EScreen::Hud);
	Open(EScreen::CharacterSelect);
}

void UMmoUiManager::Show(EScreen Screen, UUserWidget& Widget, const FOnShown& OnShown)
{
	Root->AddToLayer(MmoScreen::RuleOf(Screen).Layer, Widget);
	UMmoCueSubsystem* Cues = Widget.GetWorld() ? Widget.GetWorld()->GetSubsystem<UMmoCueSubsystem>() : nullptr;
	if (Cues && MmoScreen::RuleOf(Screen).Layer != MmoScreen::ELayer::Hud)
	{
		Cues->PlayUi(EMmoCue::UiWindow);
	}
	if (OnShown)
	{
		OnShown(Widget);
	}
}

void UMmoUiManager::ApplyInputMode()
{
	APlayerController* Controller = PlayerController();
	if (!Controller)
	{
		return;
	}
	const MmoScreen::EInputMode Mode = Transition.Active() ? MmoScreen::EInputMode::Ui : Stack.InputMode();
	if (Mode == MmoScreen::EInputMode::Ui)
	{
		Controller->SetInputMode(FInputModeUIOnly());
	}
	else
	{
		// 커서는 보이고, 마우스 버튼을 누른 동안만 뷰포트가 마우스를 잡는다(오른쪽 끌기로 카메라를 돌린다).
		// 잡는 동안 커서를 감추면 포인터가 제자리에 묶여 터치의 끄는 자리가 갱신되지 않으므로 감추지 않는다.
		Controller->SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false));
		// 입력 모드는 따로 정한 위젯이 없으면 초점을 옮기지 않는다. 로그인 화면의 글 상자에 남은 초점을 게임으로 돌려야 키가 컨트롤러에 간다.
		FSlateApplication::Get().SetAllUserFocusToGameViewport();
	}

	// 창이 열린 동안은 손 조작(WASD, 조이스틱, 땅 누르기)으로 걷지 않는다(카메라는 돌고, 따라가던 경로는 이어 걷는다).
	if (AMmoPlayerController* Mmo = Cast<AMmoPlayerController>(Controller))
	{
		Mmo->SetManualMoveBlocked(Mode != MmoScreen::EInputMode::Game);
	}
}

void UMmoUiManager::HandlePacket(const portfolio::mmo::Packet& Packet)
{
	if (Packet.body_case() == portfolio::mmo::Packet::kCharacterList && Transition.To(EScreen::CharacterSelect))
	{
		Transition.ReceivedList();
	}
	if ((Packet.body_case() == portfolio::mmo::Packet::kLoginResult && Packet.login_result().result() != portfolio::mmo::LOGIN_RESULT_CODE_OK)
		|| (Packet.body_case() == portfolio::mmo::Packet::kEnterWorldResult && Packet.enter_world_result().result() != portfolio::mmo::ENTER_WORLD_RESULT_CODE_OK))
	{
		// 거절 사유가 원래 창의 상태 줄에 보이게 한다.
		EndLoading();
	}
	// 파티 초대(42): 초대한 사람의 이름과 수락·거절을 묻는다. 답하면 그 답을 보내고 받은 초대를 지운다.
	if (Packet.body_case() == portfolio::mmo::Packet::kPartyInvited && Stack.IsOpen(EScreen::Hud))
	{
		const auto Answer = [this](bool bAccept)
		{
			portfolio::mmo::Packet Reply;
			Reply.mutable_party_answer()->set_accept(bAccept);
			Session().Send(Reply);
			Session().Party().ClearInvite();
		};
		Confirm(MmoText::Format(GetLocalPlayer(), TEXT("party.invited"), { UTF8_TO_TCHAR(Packet.party_invited().inviter_name().c_str()) }),
			[Answer] { Answer(true); }, [Answer] { Answer(false); }, TEXT("party.accept"), TEXT("party.decline"));
		bInvitePopup = true;
	}
	// 창고를 열면(StorageOpen의 답) 창고 창을 연다(75).
	if (Packet.body_case() == portfolio::mmo::Packet::kStorage && Stack.IsOpen(EScreen::Hud) && !Stack.IsOpen(EScreen::Death))
	{
		Close(EScreen::Inventory);
		Open(EScreen::Storage);
	}
	if (Packet.body_case() == portfolio::mmo::Packet::kLoginResult
		&& Packet.login_result().result() == portfolio::mmo::LOGIN_RESULT_CODE_OK)
	{
		BeginLoading(EScreen::CharacterSelect, TEXT("select.title"));
		Close(EScreen::Login);
		Open(EScreen::CharacterSelect);
		// 마지막으로 쓴 ID를 기기에 남긴다(77. 로그인 화면이 채워 둠).
		UMmoGameUserSettings& Settings = UMmoGameUserSettings::Get();
		Settings.LastLoginId = Session().LoginId();
		Settings.SaveSettings();
	}
	else if (Packet.body_case() == portfolio::mmo::Packet::kEnterWorldResult
		&& Packet.enter_world_result().result() == portfolio::mmo::ENTER_WORLD_RESULT_CODE_OK)
	{
		// 자동 재접속은 시작 버튼을 거치지 않는다.
		if (!Transition.To(EScreen::Hud))
		{
			BeginLoading(EScreen::Hud, TEXT("select.entering"));
		}
		Close(EScreen::CharacterCreate);
		Close(EScreen::CharacterSelect);
		Open(EScreen::Hud);
		// 기기에 남긴 설정(소리의 두 크기, 이펙트 상한 등)을 이 월드의 연출에 적용한다(77).
		UMmoGameUserSettings::Get().ApplyMmo(GetLocalPlayer()->GetWorld());
		OpenFromCommandLine();
		// 처음 들어온 캐릭터에는 조작 안내를 한 번 띄운다(94).
		const TArray<FString>& Seen = UMmoGameUserSettings::Get().GuideSeen;
		std::vector<std::string> Keys;
		for (const FString& Key : Seen)
		{
			Keys.push_back(TCHAR_TO_UTF8(*Key));
		}
		if (!MmoWorld::FGuideSeen(Keys).Has(TCHAR_TO_UTF8(*Session().ServerAddress()), Session().EnteredCharacterId()))
		{
			ShowGuide();
		}
#if !UE_BUILD_SHIPPING
		// 개발용: -MmoDevCommand="level 5"면 처음 월드에 들어간 뒤 한 번 그 개발 명령을 보낸다(콘솔을 열지 않고 확인과 시연을 맞춤. --dev 서버만 실행).
		// ;로 나눈 여러 명령은 차례로 보낸다("level 10;item 2202").
		static bool bSentDevCommand = false;
		FString DevLine;
		if (!bSentDevCommand && FParse::Value(FCommandLine::Get(), TEXT("MmoDevCommand="), DevLine, false))
		{
			bSentDevCommand = true;
			TArray<FString> Lines;
			DevLine.ParseIntoArray(Lines, TEXT(";"));
			for (const FString& Line : Lines)
			{
				Session().Send(MmoWorld::DevCommandPacket(TCHAR_TO_UTF8(*Line)));
			}
		}
#endif
	}
	else if ((Packet.body_case() == portfolio::mmo::Packet::kDied && Packet.died().id() == Session().World().SelfId())
		|| (Packet.body_case() == portfolio::mmo::Packet::kEntitiesEnter && Session().World().TakeDiedOnEnter()))
	{
		ShowDeath();
	}
	else if (Packet.body_case() == portfolio::mmo::Packet::kRevived && Packet.revived().id() == Session().World().SelfId())
	{
		Close(EScreen::Death);
	}
}

void UMmoUiManager::ShowDeath()
{
	{
		// 내가 죽으면 열린 창을 닫고 사망 화면을 띄운다(대상은 전투 모델이 이미 풀었고, 자동 사냥은 컨트롤러가 끈다. 40).
		Close(EScreen::Settings);
		Close(EScreen::Character);
		Close(EScreen::Inventory);
		Close(EScreen::ItemDetail);
		Close(EScreen::Enchant);
		Close(EScreen::Skills);
		Close(EScreen::Shop);
		Close(EScreen::Craft);
		Close(EScreen::Quest);
		Close(EScreen::Storage);
		Close(EScreen::Map);
		Close(EScreen::Party);
		Close(EScreen::Confirm);
		Close(EScreen::Quantity);
		Open(EScreen::Death);
	}
}

void UMmoUiManager::ToggleCharacter()
{
	if (Stack.IsOpen(EScreen::Character))
	{
		Close(EScreen::Character);
	}
	else if (Stack.IsOpen(EScreen::Hud) && !Stack.IsOpen(EScreen::Death))
	{
		Open(EScreen::Character);
	}
}

void UMmoUiManager::ToggleMap()
{
	if (Stack.IsOpen(EScreen::Map))
	{
		Close(EScreen::Map);
	}
	else if (Stack.IsOpen(EScreen::Hud) && !Stack.IsOpen(EScreen::Death))
	{
		Open(EScreen::Map);
	}
}

void UMmoUiManager::FocusChat()
{
	UMmoHudWidget* Hud = Cast<UMmoHudWidget>(Widgets.FindRef(Key(EScreen::Hud)));
	// 죽은 동안에도 채팅한다(서버가 받음. 41).
	if (Hud && Stack.IsOpen(EScreen::Hud) && Hud->Chat())
	{
		Hud->Chat()->Focus();
	}
}

void UMmoUiManager::ShowShop()
{
	if (Stack.IsOpen(EScreen::Hud) && !Stack.IsOpen(EScreen::Death))
	{
		Open(EScreen::Shop);
	}
}

void UMmoUiManager::ShowQuest()
{
	if (Stack.IsOpen(EScreen::Hud) && !Stack.IsOpen(EScreen::Death))
	{
		Open(EScreen::Quest);
	}
}

void UMmoUiManager::ToggleQuest()
{
	if (Stack.IsOpen(EScreen::Quest))
	{
		Close(EScreen::Quest);
	}
	else
	{
		ShowQuest();
	}
}

void UMmoUiManager::ShowCraft()
{
	if (Stack.IsOpen(EScreen::Hud) && !Stack.IsOpen(EScreen::Death))
	{
		Open(EScreen::Craft);
	}
}

void UMmoUiManager::ToggleSkills()
{
	if (Stack.IsOpen(EScreen::Skills))
	{
		Close(EScreen::Skills);
	}
	else if (Stack.IsOpen(EScreen::Hud) && !Stack.IsOpen(EScreen::Death))
	{
		Open(EScreen::Skills);
	}
}

void UMmoUiManager::ToggleInventory()
{
	if (Stack.IsOpen(EScreen::Inventory))
	{
		Close(EScreen::ItemDetail);
		Close(EScreen::Inventory);
	}
	else if (Stack.IsOpen(EScreen::Hud) && !Stack.IsOpen(EScreen::Death))
	{
		Open(EScreen::Inventory);
	}
}

void UMmoUiManager::ShowItemDetail(uint32 Slot, bool bEquipment)
{
	Open(EScreen::ItemDetail, [Slot, bEquipment](UUserWidget& Widget)
	{
		CastChecked<UMmoItemDetailWidget>(&Widget)->SetUp(Slot, bEquipment);
	});
}

void UMmoUiManager::ShowEnchant(uint32 ScrollItemId)
{
	Close(EScreen::ItemDetail);
	Open(EScreen::Enchant, [ScrollItemId](UUserWidget& Widget)
	{
		CastChecked<UMmoEnchantWidget>(&Widget)->SetUp(ScrollItemId);
	});
}

void UMmoUiManager::OpenFromCommandLine()
{
	// 개발용: -MmoOpen=Settings|Character|Skills|Inventory|Confirm|Quantity|Notice면 처음 월드에 들어간 뒤 한 번 그 화면을 연다(화면 크기마다의 배치를 클릭 없이 봄).
	static bool bOpened = false;
	FString Screen;
	if (bOpened || !FParse::Value(FCommandLine::Get(), TEXT("MmoOpen="), Screen))
	{
		return;
	}
	bOpened = true;
	if (Screen == TEXT("Settings"))
	{
		Open(EScreen::Settings);
	}
	else if (Screen == TEXT("Character"))
	{
		Open(EScreen::Character);
	}
	else if (Screen == TEXT("Skills"))
	{
		Open(EScreen::Skills);
	}
	else if (Screen == TEXT("Inventory"))
	{
		Open(EScreen::Inventory);
	}
	else if (Screen == TEXT("Confirm"))
	{
		Confirm(MmoText::Get(GetLocalPlayer(), TEXT("dev.previewConfirm")), nullptr);
	}
	else if (Screen == TEXT("Quantity"))
	{
		Quantity(MmoText::Get(GetLocalPlayer(), TEXT("dev.previewQuantity")), 99, nullptr);
	}
	else if (Screen == TEXT("Map"))
	{
		ToggleMap();
	}
	else if (Screen == TEXT("Shop"))
	{
		ShowShop();
	}
	else if (Screen == TEXT("Craft"))
	{
		ShowCraft();
	}
	else if (Screen == TEXT("Storage"))
	{
		// NPC에게 말을 걸 때와 같이 창고를 열어 달라고 보낸다. 창고 NPC 곁이어야 서버가 Storage로 답하고 그때 창이 열린다(75).
		portfolio::mmo::Packet Request;
		Request.mutable_storage_open();
		Session().Send(Request);
	}
	else if (Screen == TEXT("Enchant"))
	{
		ShowEnchant(2006);
	}
	else if (Screen == TEXT("ItemDetail"))
	{
		ShowItemDetail(0);
	}
	else if (Screen == TEXT("Quest"))
	{
		ToggleQuest();
	}
	else if (Screen == TEXT("Party"))
	{
		TogglePartyWindow();
	}
	else if (Screen == TEXT("Notice"))
	{
		// 줄이 이어 와 쌓이고 3초 뒤에 사라지는 것을 보도록 1초마다 한 줄을 더한다.
		FTimerHandle Timer;
		PlayerController()->GetWorldTimerManager().SetTimer(Timer, FTimerDelegate::CreateWeakLambda(this, [this, Count = 0]() mutable
		{
			ShowNotice(MmoText::Format(GetLocalPlayer(), TEXT("dev.previewNotice"), { FString::FromInt(++Count) }));
		}), 1.0f, true);
	}
}

void UMmoUiManager::HandleClosed(const FString& Reason)
{
	if (std::exchange(bQuitting, false))
	{
		UKismetSystemLibrary::QuitGame(GetLocalPlayer()->GetWorld(), nullptr, EQuitPreference::Quit, false);
		return;
	}
	const bool bWasPlaying = Stack.IsOpen(EScreen::Hud);
	if (Stack.IsOpen(EScreen::Login))
	{
		EndLoading();
	}
	else
	{
		BeginLoading(EScreen::Login, TEXT("login.logIn"));
	}
	Close(EScreen::Confirm);
	Close(EScreen::Settings);
	Close(EScreen::Character);
	Close(EScreen::Inventory);
	Close(EScreen::ItemDetail);
	Close(EScreen::Enchant);
	Close(EScreen::Skills);
	Close(EScreen::Shop);
	Close(EScreen::Craft);
	Close(EScreen::Quest);
	Close(EScreen::Storage);
	Close(EScreen::Map);
	Close(EScreen::Party);
	Close(EScreen::Hud);
	Close(EScreen::CharacterCreate);
	Close(EScreen::CharacterSelect);
	Open(EScreen::Login);
	if (bWasPlaying && Reason != UMmoSession::LoggedOutReason)
	{
		ShowNotice(MmoText::Get(GetLocalPlayer(), TEXT("common.disconnected")));
	}
}

void UMmoUiManager::HandleReconnecting(bool bReconnecting)
{
	// 다시 붙는 동안에는 시도마다 다시 띄워(1–30초 간격) 알림이 사라지지 않게 한다.
	if (Stack.IsOpen(EScreen::Hud))
	{
		ShowNotice(MmoText::Get(GetLocalPlayer(), bReconnecting ? TEXT("connection.reconnecting") : TEXT("connection.reconnected")));
	}
}

APlayerController* UMmoUiManager::PlayerController() const
{
	return GetLocalPlayer()->GetPlayerController(GetLocalPlayer()->GetWorld());
}

UMmoSession& UMmoUiManager::Session() const
{
	return *GetLocalPlayer()->GetGameInstance()->GetSubsystem<UMmoSession>();
}

