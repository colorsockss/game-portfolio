#include "UI/MmoUiManager.h"

#include "ContentStreaming.h"
#include "Game/MmoDev.h"
#include "UI/MmoCharacterSelectWidget.h"
#include "UI/MmoChatWidget.h"
#include "UI/MmoLoadingScreen.h"
#include "UI/MmoHudWidget.h"
#include "UI/MmoIcons.h"

#include <utility>

#include "Game/MmoGameUserSettings.h"
#include "Kismet/KismetSystemLibrary.h"

#include "World/DevCommand.h"
#include "World/FailMessages.h"
#include "World/GuideSeen.h"

#include "UI/MmoText.h"
#include "Blueprint/UserWidget.h"
#include "Engine/AssetManager.h"
#if WITH_EDITOR
#include "ShaderCompiler.h"
#endif
#include "InputKeyEventArgs.h"
#include "Engine/GameViewportClient.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "UnrealClient.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "Game/MmoCueSubsystem.h"
#include "Game/MmoEntitySubsystem.h"
#include "Game/MmoPlayerController.h"
#include "GameFramework/PlayerController.h"
#include "Input/CommonUIActionRouterBase.h"
#include "Input/MmoKeys.h"
#include "Net/MmoConnection.h"
#include "Net/MmoSession.h"
#include "UI/MmoButtonWidget.h"
#include "UI/MmoEnchantWidget.h"
#include "UI/MmoNoticeWidget.h"
#include "UI/MmoTextBlock.h"
#include "UI/MmoUiPaths.h"
#include "UI/MmoUiRoot.h"
#include "UI/ViewModels/MmoItemDetailViewModel.h"
#include "ProfilingDebugging/CsvProfiler.h"
#include "UI/ViewModels/MmoMenuViewModels.h"
#include "UI/ViewModels/MmoTradeViewModels.h"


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
		case EScreen::Guide:
			return MmoUiPaths::ClassOf(MmoUiPaths::Guide);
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
	// 개발용: 이 실행의 그래픽 품질을 준다(-MmoQuality=0|1|2. 남기지 않음). 단계별로 잴 때 쓴다(CSV 프로파일러 옵션과 함께 띄우면 엔진이 남긴 단계를 읽지 않았다. 111).
	if (int32 Quality = 0; MmoDev::Value(TEXT("MmoQuality="), Quality))
	{
		UMmoGameUserSettings::Get().SetQualityLevel(FMath::Clamp(Quality, 0, 2));
	}
	// 기기에 남긴 설정의 엔진 쪽(프레임 상한, scalability 단계, 카메라 흔들림)을 시작할 때 적용한다(77. 소리는 월드에 들어갈 때).
	UMmoGameUserSettings::Get().ApplyMmo(nullptr);
	if (FSlateApplication::IsInitialized())
	{
		TouchReleaser = MakeShared<FMmoTouchReleaser>(Touches);
		FSlateApplication::Get().RegisterInputPreProcessor(TouchReleaser);
		KeyCodeInput = MakeShared<FMmoKeyCodeInput>();
		// 개발용: -MmoStats면 시연 표시를 켠 채 시작한다(클릭 없이 확인하고 영상을 찍는 데 씀).
		bShowStats = MmoDev::Has(TEXT("MmoStats"));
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

void UMmoUiManager::Tick(float DeltaTime)
{
	RefreshViewModels();
	if (Stack.IsOpen(EScreen::Hud))
	{
		UpdateInvite();
		ShowEvents();
	}
}

void UMmoUiManager::RefreshViewModels()
{
	UMmoSession& Net = Session();
	for (const TPair<TObjectPtr<UClass>, TObjectPtr<UMmoViewModel>>& Pair : ViewModels)
	{
		Pair.Value->Refresh(Net);
	}
}

void UMmoUiManager::ShowEvents()
{
	UMmoSession& Net = Session();
	const auto Name = [&Net](const std::string& Key) { return MmoText::Get(&Net, UTF8_TO_TCHAR(Key.c_str())).ToString(); };
	UMmoCueSubsystem* Cues = GetLocalPlayer()->GetWorld() ? GetLocalPlayer()->GetWorld()->GetSubsystem<UMmoCueSubsystem>() : nullptr;
	// 실패한 요청의 이유를 알림 층에 띄운다(93의 알림 틀). 요청 번호가 있는 요청의 실패와 얻은 것(32)도 같다.
	for (const portfolio::mmo::FailReason Reason : Net.Combat().TakeNotices())
	{
		ShowNotice(MmoText::Get(&Net, UTF8_TO_TCHAR(MmoWorld::FailKey(Reason))), EMmoNoticeTone::Warning);
	}
	if (Net.Combat().TakeForceNotice())
	{
		ShowNotice(MmoText::Get(&Net, TEXT("notice.forceAttack")));
	}
	for (const MmoWorld::FRequestFailure& Failure : Net.Inventory().TakeFailures())
	{
		ShowNotice(MmoText::Get(&Net, UTF8_TO_TCHAR(MmoWorld::FailKey(Failure.Reason))), EMmoNoticeTone::Warning);
	}
	if (Net.World().TakeRevivedOnEnter())
	{
		ShowNotice(MmoText::Get(&Net, TEXT("notice.revivedOnEnter")));
	}
	// 필드 보스의 등장(43): 알림 층의 글과 소리. 죽음은 채팅의 시스템 줄로만 알린다.
	for (const uint32_t Boss : Net.Bosses().TakeAppeared())
	{
		const portfolio::mmo::data::MonstersRow* Row = Net.Data().Monster(Boss);
		ShowNotice(MmoText::Format(&Net, TEXT("notice.bossAppeared"), { Row ? Name(Row->name_key()) : FString() }));
		if (Cues)
		{
			Cues->PlayUi(EMmoCue::UiBossAppeared);
		}
	}
	for (const uint32_t Skill : Net.Skills().TakeLearned())
	{
		const portfolio::mmo::data::SkillsRow* Row = Net.Data().Skill(Skill);
		ShowNotice(MmoText::Format(&Net, TEXT("notice.skillLearned"), { Row ? Name(Row->name_key()) : FString() }), EMmoNoticeTone::Reward);
	}
	for (const MmoWorld::FItemGain& Gain : Net.Inventory().TakeGains())
	{
		if (Cues && Gain.Reason == portfolio::mmo::GAIN_REASON_PICK_UP)
		{
			Cues->PlayUi(EMmoCue::UiPickUp);
		}
		if (Gain.Reason == portfolio::mmo::GAIN_REASON_CRAFT && Stack.IsOpen(EScreen::Craft))
		{
			// 제작 화면은 결과의 띠로 알린다.
			continue;
		}
		const portfolio::mmo::data::ItemsRow* Item = Net.Data().Item(Gain.ItemId);
		ShowNotice(Item
			? MmoText::Format(&Net, TEXT("notice.gainItem"), { Name(Item->name_key()), FString::FromInt(Gain.Count) })
			: MmoText::Format(&Net, TEXT("notice.gainGold"), { FText::AsNumber(static_cast<uint64>(Gain.Gold)).ToString() }), EMmoNoticeTone::Reward);
	}
}

TStatId UMmoUiManager::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UMmoUiManager, STATGROUP_Tickables);
}

UMmoViewModel* UMmoUiManager::ViewModelOf(UClass* Class)
{
	if (UMmoViewModel* Found = ViewModels.FindRef(Class))
	{
		return Found;
	}
	UMmoViewModel* Created = NewObject<UMmoViewModel>(this, Class);
	ViewModels.Add(Class, Created);
	Created->Start();
	Created->Refresh(Session());
	return Created;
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
	if (FString Id; !MmoDev::Value(TEXT("MmoLogin="), Id))
	{
		ShootFromCommandLine(12.0f);
	}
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
	bFieldStreamed = false;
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
#if WITH_EDITOR
		// -game의 첫 실행에서는 메시가 있어도 가림용 셰이더가 아직 기본 머티리얼일 수 있다.
		// 에디터의 다른 월드와 패키지 실행은 기다리지 않는다. 기존 전환 제한 시간은 유지한다.
		if (bFieldReady && !GIsEditor && GShaderCompilingManager && GShaderCompilingManager->IsCompiling())
		{
			bFieldReady = false;
		}
#endif
	}
	if (bFieldReady && !bFieldStreamed)
	{
		// 패키지는 흐린 텍스처부터 올리므로 화면에 필요한 것이 다 올라올 때까지 기다린다. 한 번 되면 걷히는 도중에 되돌리지 않는다.
		bFieldStreamed = IStreamingManager::Get().StreamAllResources(.005f) == 0;
	}
	const double Opacity = Transition.Advance(DeltaTime, bScreenReady, bFieldReady && bFieldStreamed);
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
		// 불러오기는 그 프레임의 Tick이 지난 뒤에 끝난다. 여기서 채우지 않으면 화면을 열기 전의 값으로 자리를 잡는다(Show).
		RefreshViewModels();
	}));
}

void UMmoUiManager::Close(EScreen Screen)
{
	// 확인 창을 닫으면(사망, 로그아웃, 캐릭터 선택으로) 뒤에 선 물음도 버린다. 물음 하나에 답한 것은 뷰모델이 다음을 보이고, 남은 것이 없을 때만 여기로 온다.
	if (UMmoConfirmViewModel* Asked = Screen == EScreen::Confirm ? Cast<UMmoConfirmViewModel>(ViewModels.FindRef(UMmoConfirmViewModel::StaticClass())) : nullptr)
	{
		Asked->Clear();
	}
	Stack.Close(Screen);
	if (UUserWidget* Widget = Widgets.FindRef(Key(Screen)))
	{
		Widget->RemoveFromParent();
	}
	ApplyInputMode();
}

void UMmoUiManager::PreloadWorldAssets()
{
	TArray<FSoftObjectPath> Paths;
	for (int32 Index = 0; Index <= static_cast<int32>(EScreen::Guide); ++Index)
	{
		if (const EScreen Screen = static_cast<EScreen>(Index); MmoScreen::RuleOf(Screen).Scope == MmoScreen::EScope::Window)
		{
			Paths.Add(ClassOf(Screen));
		}
	}
	if (const UMmoIcons* Icons = LoadObject<UMmoIcons>(nullptr, UMmoIcons::Path))
	{
		for (const FMmoIcon& Icon : Icons->Rows)
		{
			Paths.Add(Icon.Texture.ToSoftObjectPath());
		}
	}
	WorldAssets = UAssetManager::GetStreamableManager().RequestAsyncLoad(MoveTemp(Paths));
}

void UMmoUiManager::CloseFor(MmoScreen::ELeave Leave)
{
	if (Leave != MmoScreen::ELeave::Died)
	{
		WorldAssets.Reset();
	}
	for (const EScreen Screen : Stack.ClosedBy(Leave))
	{
		Close(Screen);
	}
	// 확인 창이 떠 있지 않아도(불러오는 중) 뒤에 선 물음은 버린다.
	if (UMmoConfirmViewModel* Asked = Cast<UMmoConfirmViewModel>(ViewModels.FindRef(UMmoConfirmViewModel::StaticClass())))
	{
		Asked->Clear();
	}
}

void UMmoUiManager::Back()
{
	UMmoSession* Session = GetLocalPlayer()->GetGameInstance()->GetSubsystem<UMmoSession>();
	switch (Stack.Back(Session->Combat().Target() != 0))
	{
	case MmoScreen::FScreenStack::EBack::Close:
		if (*Stack.BackTarget() == EScreen::Confirm)
		{
			// 답 없이 내린다. 뒤에 선 물음이 있으면 그것이 보인다.
			ViewModel<UMmoConfirmViewModel>()->Dismiss();
			break;
		}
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

void UMmoUiManager::ShowNotice(const FText& Message, EMmoNoticeTone Tone)
{
	if (Notice)
	{
		Notice->Show(Message, Tone);
		return;
	}
	const FSoftClassPath Path = MmoUiPaths::ClassOf(MmoUiPaths::Notice);
	UAssetManager::GetStreamableManager().RequestAsyncLoad(Path, FStreamableDelegate::CreateWeakLambda(this, [this, Path, Message, Tone]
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
		Notice->Show(Message, Tone);
	}));
}

int32 UMmoUiManager::Confirm(const FText& Message, TFunction<void()> OnYes, TFunction<void()> OnNo, const TCHAR* YesKey, const TCHAR* NoKey)
{
	return ViewModel<UMmoConfirmViewModel>()->Ask(Message, MoveTemp(OnYes), MoveTemp(OnNo), YesKey, NoKey);
}

void UMmoUiManager::UpdateInvite()
{
	MmoWorld::FParty& Party = Session().Party();
	Party.ExpireInvite(Session().World().Clock().Now(FPlatformTime::Seconds()));
	// 답하지 않은 초대가 만료되면 그 물음만 내린다(42). 떠 있든 다른 물음 뒤에 서 있든 같다.
	if (InviteConfirm != 0 && !Party.Invite())
	{
		ViewModel<UMmoConfirmViewModel>()->Remove(std::exchange(InviteConfirm, 0));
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

void UMmoUiManager::Quantity(const FText& Title, int32 Max, TFunction<void(int32)> OnChosen, uint32 UnitPrice)
{
	ViewModel<UMmoQuantityViewModel>()->Ask(Title, Max, MoveTemp(OnChosen), UnitPrice);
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
	Open(EScreen::Guide);
	// 처음 들어온 캐릭터에게 한 번만 스스로 뜬다(94).
	UMmoGameUserSettings& Settings = UMmoGameUserSettings::Get();
	const FString Key = UTF8_TO_TCHAR(MmoWorld::FGuideSeen::Key(TCHAR_TO_UTF8(*Session().ServerAddress()), Session().EnteredCharacterId()).c_str());
	if (!Settings.GuideSeen.Contains(Key))
	{
		Settings.GuideSeen.Add(Key);
		Settings.SaveSettings();
	}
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
	CloseFor(MmoScreen::ELeave::LeftWorld);
	Open(EScreen::CharacterSelect);
}

void UMmoUiManager::Show(EScreen Screen, UUserWidget& Widget, const FOnShown& OnShown)
{
	const bool bNew = !Widget.GetParent();
	Root->AddToLayer(MmoScreen::RuleOf(Screen).Layer, Widget);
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

FUIInputConfig UMmoUiManager::InputConfig() const
{
	if ((Transition.Active() ? MmoScreen::EInputMode::Ui : Stack.InputMode()) == MmoScreen::EInputMode::Ui)
	{
		// 게임은 키와 터치를 받지 않는다.
		return FUIInputConfig(ECommonInputMode::Menu, EMouseCaptureMode::NoCapture, EMouseLockMode::DoNotLock, false);
	}
	// 커서는 보이고, 마우스 버튼을 누른 동안만 뷰포트가 마우스를 잡는다(오른쪽 끌기로 카메라를 돌린다).
	// 잡는 동안 커서를 감추면 포인터가 제자리에 묶여 터치의 끄는 자리가 갱신되지 않으므로 감추지 않는다.
	return FUIInputConfig(ECommonInputMode::All, EMouseCaptureMode::CaptureDuringMouseDown, EMouseLockMode::DoNotLock, false);
}

void UMmoUiManager::ApplyInputMode()
{
	// 표가 정한 설정을 CommonUI에 넣는다. 맨 위 화면이 바뀔 때는 CommonUI가 그 화면에 물어 같은 답(InputConfig)을 다시 넣는다.
	const FUIInputConfig Config = InputConfig();
	if (UCommonUIActionRouterBase* Router = GetLocalPlayer()->GetSubsystem<UCommonUIActionRouterBase>())
	{
		Router->SetActiveUIInputConfig(Config);
	}
	if (Config.GetInputMode() != ECommonInputMode::Menu)
	{
		// 로그인 화면의 글 상자에 남은 초점을 게임으로 돌려야 키가 뷰포트(CommonUI와 컨트롤러)에 간다.
		FSlateApplication::Get().SetAllUserFocusToGameViewport();
	}

	// 창이 열린 동안은 손 조작(WASD, 조이스틱, 땅 누르기)으로 걷지 않는다(카메라는 돌고, 따라가던 경로는 이어 걷는다).
	if (AMmoPlayerController* Mmo = Cast<AMmoPlayerController>(PlayerController()))
	{
		Mmo->SetManualMoveBlocked(Transition.Active() || Stack.InputMode() != MmoScreen::EInputMode::Game);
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
		// 초대는 하나뿐이라(새 초대가 옛 초대를 바꿈) 옛 초대의 물음이 남아 있으면 먼저 내린다.
		ViewModel<UMmoConfirmViewModel>()->Remove(InviteConfirm);
		InviteConfirm = Confirm(MmoText::Format(GetLocalPlayer(), TEXT("party.invited"), { UTF8_TO_TCHAR(Packet.party_invited().inviter_name().c_str()) }),
			[Answer] { Answer(true); }, [Answer] { Answer(false); }, TEXT("party.accept"), TEXT("party.decline"));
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
		if (!MmoDev::Has(TEXT("MmoEnter")))
		{
			ShootFromCommandLine(12.0f);
			// 개발용: -MmoOpen=CharacterCreate면 만들기 화면까지 연다.
			if (FString Screen; MmoDev::Value(TEXT("MmoOpen="), Screen) && Screen == TEXT("CharacterCreate"))
			{
				Open(EScreen::CharacterCreate);
			}
		}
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
		PreloadWorldAssets();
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
		bool bGuide = !MmoWorld::FGuideSeen(Keys).Has(TCHAR_TO_UTF8(*Session().ServerAddress()), Session().EnteredCharacterId());
		// 개발용: 화면을 찍을 때(-MmoShot)는 안내가 찍으려는 창을 가리지 않게 띄우지 않는다.
		FString Shot;
		bGuide = bGuide && !MmoDev::Value(TEXT("MmoShot="), Shot) && !MmoDev::Value(TEXT("MmoTourDir="), Shot);
		if (bGuide)
		{
			ShowGuide();
		}
#if !UE_BUILD_SHIPPING
		// 개발용: -MmoDevCommand="level 5"면 처음 월드에 들어간 뒤 한 번 그 개발 명령을 보낸다(콘솔을 열지 않고 확인과 시연을 맞춤. --dev 서버만 실행).
		// ;로 나눈 여러 명령은 차례로 보낸다("level 10;item 2202").
		static bool bSentDevCommand = false;
		FString DevLine;
		if (!bSentDevCommand && MmoDev::List(TEXT("MmoDevCommand="), DevLine))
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
		CloseFor(MmoScreen::ELeave::Died);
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
	// 칸에 아이템이 있을 때만 연다. 창은 뷰모델의 값을 바인딩으로 그린다.
	if (ViewModel<UMmoItemDetailViewModel>()->Show(Session(), Slot, bEquipment))
	{
		Open(EScreen::ItemDetail);
	}
}

void UMmoUiManager::ShowEnchant(uint32 ScrollItemId)
{
	Close(EScreen::ItemDetail);
	ViewModel<UMmoEnchantViewModel>()->Open(ScrollItemId);
	Open(EScreen::Enchant);
}

void UMmoUiManager::ShootFromCommandLine(float Delay)
{
#if !UE_BUILD_SHIPPING
	// 개발용: -MmoShot=<파일>이면 UI까지 든 화면을 그 파일로 한 번 찍는다(화면 녹화 권한 없이 배치를 확인). 명령줄이 멈추는 화면에서 찍는다:
	// -MmoLogin이 없으면 로그인, -MmoEnter가 없으면 캐릭터 선택, 둘 다 있으면 월드.
	static bool bShot = false;
	if (FString File; !bShot && MmoDev::Value(TEXT("MmoShot="), File))
	{
		bShot = true;
		FTimerHandle Handle;
		GetLocalPlayer()->GetWorld()->GetTimerManager().SetTimer(Handle, [File] { FScreenshotRequest::RequestScreenshot(File, true, false); }, Delay, false);
	}
#endif
}

void UMmoUiManager::OpenFromCommandLine()
{
#if !UE_BUILD_SHIPPING
	ShootFromCommandLine(5.0f);
	// 개발용: -MmoTour="0 0;47 -97;@Skills" -MmoTourDir=<폴더>면 그 자리(x z)를 5초마다 옮겨 다니며 UI 없는 화면을 00.png부터 찍고 끝낸다(--dev 서버. 아트를 고치기 전후로 같은 자리를 비교).
	// @로 시작하면 -MmoOpen의 화면을 열어 UI까지 찍는다. @만 적으면 HUD다. 뒤에 !x,y(화면의 비율 0–1)를 붙이면 1.5초 뒤부터 1초마다 그 자리를 차례로 누른다. @+는 열린 것을 그대로 두고 누르기만 한다.
	static bool bToured = false;
	FString TourDir, Places;
	if (!bToured && MmoDev::List(TEXT("MmoTour="), Places) && MmoDev::Value(TEXT("MmoTourDir="), TourDir))
	{
		bToured = true;
		TArray<FString> Stops;
		Places.ParseIntoArray(Stops, TEXT(";"));
		FTimerManager& Timers = GetLocalPlayer()->GetWorld()->GetTimerManager();
		for (int32 I = 0; I < Stops.Num(); ++I)
		{
			FTimerHandle Move, Shoot;
			const bool bScreen = Stops[I].StartsWith(TEXT("@"));
			Timers.SetTimer(Move, FTimerDelegate::CreateWeakLambda(this, [this, bScreen, Stop = Stops[I]]
			{
				if (bScreen)
				{
					TArray<FString> Parts;
					Stop.Mid(1).ParseIntoArray(Parts, TEXT("!"), false);
					const FString Name = Parts.IsEmpty() ? FString() : Parts[0];
					if (Name != TEXT("+"))
					{
						CloseFor(MmoScreen::ELeave::Died);
						OpenNamed(Name);
					}
					for (int32 Tap = 1; Tap < Parts.Num(); ++Tap)
					{
						FString X, Y;
						Parts[Tap].Split(TEXT(","), &X, &Y);
						const auto Send = [this, At = FVector2D(FCString::Atod(*X), FCString::Atod(*Y))](bool bPress, bool bRelease)
						{
							const FGeometry& View = GetLocalPlayer()->ViewportClient->GetGameViewportWidget()->GetCachedGeometry();
							const FVector2D Point = View.LocalToAbsolute(View.GetLocalSize() * At);
							FSlateApplication& Slate = FSlateApplication::Get();
							const auto Event = [&](bool bDown)
							{
								return UMmoButtonWidget::IsTouchDevice() ? FPointerEvent(0, 1, Point, Point, bDown ? 1.f : 0.f, true)
									: FPointerEvent(FSlateApplication::CursorPointerIndex, Point, Point, bDown ? TSet<FKey>{ EKeys::LeftMouseButton } : TSet<FKey>(), EKeys::LeftMouseButton, 0.f, {});
							};
							// 위젯에 바로 전한다: Process…로 보내면 맥은 뒤에 있는 창의 누름을 창을 켜는 데 쓴다.
							const FWidgetPath Path = Slate.LocateWindowUnderMouse(Point, Slate.GetInteractiveTopLevelWindows());
							if (bPress)
							{
								Slate.RoutePointerMoveEvent(Path, Event(false), false);
								Slate.RoutePointerDownEvent(Path, Event(true));
							}
							if (bRelease)
							{
								Slate.RoutePointerUpEvent(Path, Event(false));
							}
						};
						// 마우스는 실제 커서가 사이에 끼지 않게 한 프레임에 누르고 뗀다. 터치는 카메라가 프레임마다 손가락의 상태를 읽으므로 조금 뒤에 뗀다.
						const bool bTouch = UMmoButtonWidget::IsTouchDevice();
						FTimerManager& Timers = GetLocalPlayer()->GetWorld()->GetTimerManager();
						FTimerHandle Press, Release;
						Timers.SetTimer(Press, FTimerDelegate::CreateWeakLambda(this, [Send, bTouch] { Send(true, !bTouch); }), .5f + Tap, false);
						if (bTouch)
						{
							Timers.SetTimer(Release, FTimerDelegate::CreateWeakLambda(this, [Send] { Send(false, true); }), .6f + Tap, false);
						}
					}
					return;
				}
				Session().Send(MmoWorld::DevCommandPacket(TCHAR_TO_UTF8(*(TEXT("tp ") + Stop))));
			}), 5.f * I + .1f, false);
			Timers.SetTimer(Shoot, FTimerDelegate::CreateWeakLambda(this, [bScreen, File = TourDir / FString::Printf(TEXT("%02d.png"), I)]
			{
				FScreenshotRequest::RequestScreenshot(File, bScreen, false);
			}), 5.f * I + 4.8f, false);
		}
		FTimerHandle Quit;
		Timers.SetTimer(Quit, FTimerDelegate::CreateLambda([] { FPlatformMisc::RequestExit(false); }), 5.f * Stops.Num() + 1.f, false);
	}
	// 개발용: -MmoKey=<키 이름>이면 처음 월드에 들어가고 4초 뒤에 그 키를 뷰포트에 한 번 누른다(입력 장치 없이 키가 가는 길을 확인. Escape는 CommonUI의 뒤로 가기).
	static bool bKeyed = false;
	if (FString KeyName; !bKeyed && MmoDev::Value(TEXT("MmoKey="), KeyName))
	{
		bKeyed = true;
		FTimerHandle Handle;
		GetLocalPlayer()->GetWorld()->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [this, KeyName]
		{
			UGameViewportClient* Client = GetLocalPlayer()->ViewportClient;
			for (const EInputEvent Event : { IE_Pressed, IE_Released })
			{
				Client->InputKey(FInputKeyEventArgs::CreateSimulated(FKey(*KeyName), Event, 1.0f, 1, FInputDeviceId::CreateFromInternalId(0), false, Client->Viewport));
			}
		}), 4.0f, false);
	}
#endif
	// 개발용: -MmoOpen=Settings|Character|Skills|Inventory|Confirm|Quantity|Notice|Whisper면 처음 월드에 들어간 뒤 한 번 그 화면을 연다(화면 크기마다의 배치를 클릭 없이 봄).
	static bool bOpened = false;
	FString Screen;
	if (bOpened || !MmoDev::Value(TEXT("MmoOpen="), Screen))
	{
		return;
	}
	// 개발용: -MmoOpenAfter=<초>면 그만큼 기다렸다가 연다(여는 프레임의 비용을 입장하는 프레임과 떼어 잼. CSV 프로파일러에는 MmoOpen 이벤트가 남음).
	static bool bWaited = false;
	if (float Seconds = 0.0f; !bWaited && MmoDev::Value(TEXT("MmoOpenAfter="), Seconds) && Seconds > 0.0f)
	{
		bWaited = true;
		FTimerHandle Timer;
		PlayerController()->GetWorldTimerManager().SetTimer(Timer, FTimerDelegate::CreateUObject(this, &UMmoUiManager::OpenFromCommandLine), Seconds, false);
		return;
	}
	bOpened = true;
	CSV_EVENT_GLOBAL(TEXT("MmoOpen"));
	OpenNamed(Screen);
}

void UMmoUiManager::OpenNamed(const FString& Screen)
{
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
		Quantity(MmoText::Get(GetLocalPlayer(), TEXT("dev.previewQuantity")), 99, nullptr, 40);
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
	else if (Screen == TEXT("Guide"))
	{
		ShowGuide();
	}
	else if (Screen == TEXT("Whisper"))
	{
		// 귓속말의 네 칸을 언어와 화면 크기별로 확인한다. 받는 사람은 비워 두고 보내지 않는다.
		if (UMmoHudWidget* Hud = Cast<UMmoHudWidget>(Widgets.FindRef(Key(EScreen::Hud))); Hud && Hud->Chat())
		{
			Hud->Chat()->StartWhisper(FString());
		}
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
	CloseFor(MmoScreen::ELeave::Disconnected);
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

