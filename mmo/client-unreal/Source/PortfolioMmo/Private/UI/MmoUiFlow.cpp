#include "UI/MmoUiFlow.h"
#include "UI/MmoNameTagLayer.h"
#include "Screen/MmoScreens.h"

#include <utility>

#include "ContentStreaming.h"
#include "Engine/AssetManager.h"
#if WITH_EDITOR
#include "ShaderCompiler.h"
#endif
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "Game/MmoCueSubsystem.h"
#include "Game/MmoDev.h"
#include "Game/MmoEntitySubsystem.h"
#include "Game/MmoGameUserSettings.h"
#include "Game/MmoPlayerController.h"
#include "Input/MmoKeys.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Net/MmoConnection.h"
#include "Net/MmoSession.h"
#include "RenderingThread.h"
#include "UI/MmoButtonWidget.h"
#include "UI/MmoCharacterSelectWidget.h"
#include "UI/MmoChatWidget.h"
#include "UI/MmoHudWidget.h"
#include "UI/MmoIcons.h"
#include "UI/MmoLoadingScreen.h"
#include "UI/MmoNoticeWidget.h"
#include "UI/MmoText.h"
#include "UI/MmoTextBlock.h"
#include "UiScreenManager.h"
#include "UI/MmoUiPaths.h"
#include "UiRoot.h"
#include "UI/ViewModels/MmoItemDetailViewModel.h"
#include "UI/ViewModels/MmoItemSlotViewModel.h"
#include "UI/ViewModels/MmoMenuViewModels.h"
#include "UI/ViewModels/MmoTradeViewModels.h"
#include "World/DevCommand.h"
#include "World/FailMessages.h"
#include "World/GuideSeen.h"

using MmoScreen::EScreen;

void UMmoUiFlow::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Ui = Collection.InitializeDependency<UUiScreenManager>();
	Ui->SetRules(&MmoScreen::RuleOf);
	// 개발용: 이 실행의 그래픽 품질을 준다(-MmoQuality=0|1|2. 남기지 않음). 단계별로 잴 때 쓴다(CSV 프로파일러 옵션과 함께 띄우면 엔진이 남긴 단계를 읽지 않았다. 111).
	if (int32 Quality = 0; MmoDev::Value(TEXT("MmoQuality="), Quality))
	{
		UMmoGameUserSettings::Get().SetQualityLevel(FMath::Clamp(Quality, 0, 2));
	}
	// 기기에 남긴 설정의 엔진 쪽(프레임 상한, scalability 단계, 카메라 흔들림)을 시작할 때 적용한다(77. 소리는 월드가 생기는 HandleRootCreated에서).
	UMmoGameUserSettings::Get().ApplyMmo(nullptr);
	if (FSlateApplication::IsInitialized())
	{
		KeyCodeInput = MakeShared<FMmoKeyCodeInput>();
		// 개발용: -MmoStats면 시연 표시를 켠 채 시작한다(클릭 없이 확인하고 영상을 찍는 데 씀).
		bShowStats = MmoDev::Has(TEXT("MmoStats"));
		FSlateApplication::Get().RegisterInputPreProcessor(KeyCodeInput);
	}
	Ui->OnRootCreated.AddUObject(this, &UMmoUiFlow::HandleRootCreated);
	Ui->OnRefreshed.AddUObject(this, &UMmoUiFlow::HandleRefreshed);
	Ui->OnInputModeChanged.AddUObject(this, &UMmoUiFlow::HandleInputMode);
	Ui->OnScreenCreated.AddUObject(this, &UMmoUiFlow::HandleScreenCreated);
	Ui->OnScreenShown.AddUObject(this, &UMmoUiFlow::HandleScreenShown);
	Ui->OnScreenClosed.AddUObject(this, &UMmoUiFlow::HandleScreenClosed);
	Ui->OnScreenMissing.AddUObject(this, &UMmoUiFlow::HandleScreenMissing);
	Ui->OnBack.BindUObject(this, &UMmoUiFlow::HandleBack);
	UMmoSession& Net = Session();
	PacketHandle = Net.OnPacket.AddUObject(this, &UMmoUiFlow::HandlePacket);
	LanguageHandle = Net.OnLanguageChanged.AddUObject(this, &UMmoUiFlow::RefreshTexts);
	ClosedHandle = Net.OnClosed.AddUObject(this, &UMmoUiFlow::HandleClosed);
	ReconnectHandle = Net.OnReconnecting.AddUObject(this, &UMmoUiFlow::HandleReconnecting);
}

void UMmoUiFlow::Deinitialize()
{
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
	if (Ui)
	{
		Ui->OnRootCreated.RemoveAll(this);
		Ui->OnRefreshed.RemoveAll(this);
		Ui->OnInputModeChanged.RemoveAll(this);
		Ui->OnScreenCreated.RemoveAll(this);
		Ui->OnScreenShown.RemoveAll(this);
		Ui->OnScreenClosed.RemoveAll(this);
		Ui->OnScreenMissing.RemoveAll(this);
		Ui->OnBack.Unbind();
	}
	if (Loading)
	{
		Loading->RemoveFromParent();
	}
	Super::Deinitialize();
}

void UMmoUiFlow::HandleRootCreated()
{
	// 로그인과 캐릭터 화면의 소리도 기기에 남긴 크기로 낸다.
	UMmoGameUserSettings::Get().ApplyMmo(GetLocalPlayer()->GetWorld());
	// 이름표와 피해 숫자는 화면들 아래, 월드 위에 그린다.
	NameTags = CastChecked<UMmoNameTagLayer>(Ui->GetRoot()->AddBelowScreens(UMmoNameTagLayer::StaticClass()));
	// 컨트롤러가 처음 생기면 로그인 화면을 연다.
	BeginLoading(EScreen::Login, TEXT("login.logIn"));
	Ui->Open(EScreen::Login);
	if (FString Id; !MmoDev::Value(TEXT("MmoLogin="), Id))
	{
		ShootFromCommandLine(12.0f);
	}
	// 입장과 동시에 전투가 시작되어도 체력과 단축키가 늦게 뜨지 않도록 미리 요청한다.
	Ui->Preload(EScreen::Hud);
}

void UMmoUiFlow::HandleRefreshed()
{
	if (Ui->IsOpen(EScreen::Hud))
	{
		UpdateInvite();
		ShowEvents();
	}
}

void UMmoUiFlow::HandleInputMode()
{
	// 창이 열린 동안과 불러오는 동안은 손 조작(WASD, 조이스틱, 땅 누르기)으로 걷지 않는다(카메라는 돌고, 따라가던 경로는 이어 걷는다).
	if (AMmoPlayerController* Mmo = Cast<AMmoPlayerController>(PlayerController()))
	{
		Mmo->SetManualMoveBlocked(Ui->InputMode() != UiCore::EInputMode::Game);
	}
}

void UMmoUiFlow::HandleScreenCreated(UiCore::FScreenId Screen, UUserWidget& Widget)
{
	if (Screen == EScreen::Hud)
	{
		NameTags->SetHud(Widget);
	}
}

void UMmoUiFlow::HandleScreenShown(UiCore::FScreenId Screen)
{
	// HUD가 아닌 화면(창, 팝업, 앞 화면)이 뜨면 창 여는 소리를 튼다.
	UMmoCueSubsystem* Cues = GetLocalPlayer()->GetWorld() ? GetLocalPlayer()->GetWorld()->GetSubsystem<UMmoCueSubsystem>() : nullptr;
	if (Cues && Ui->Screens().RuleOf(Screen).Layer != UiCore::ELayer::Hud)
	{
		Cues->PlayUi(EMmoCue::UiWindow);
	}
}

void UMmoUiFlow::HandleScreenClosed(UiCore::FScreenId Screen)
{
	// 확인 창을 닫으면(사망, 로그아웃, 캐릭터 선택으로) 뒤에 선 물음도 버린다. 물음 하나에 답한 것은 뷰모델이 다음을 보이고, 남은 것이 없을 때만 여기로 온다.
	if (UMmoConfirmViewModel* Asked = Screen == EScreen::Confirm ? Ui->FindViewModel<UMmoConfirmViewModel>() : nullptr)
	{
		Asked->Clear();
	}
}

void UMmoUiFlow::HandleScreenMissing(UiCore::FScreenId Screen)
{
	if (Transition.To(Screen.As<EScreen>()))
	{
		EndLoading();
	}
}

bool UMmoUiFlow::HandleBack(std::optional<UiCore::FScreenId> Target)
{
	if (Target == EScreen::Confirm)
	{
		// 답 없이 내린다. 뒤에 선 물음이 있으면 그것이 보인다.
		Ui->ViewModel<UMmoConfirmViewModel>()->Dismiss();
		return true;
	}
	if (Target)
	{
		return false;
	}
	// 닫을 창이 없다: 게임 중이면 대상을 풀고, 대상도 없으면 설정을 연다.
	UMmoSession& Net = Session();
	switch (MmoScreen::BackOf(Ui->Screens(), Net.Combat().Target() != 0))
	{
	case MmoScreen::EBack::ReleaseTarget:
		// 손으로 푼 것이라 다가가던 스킬도 거두고 자동 사냥도 잠깐 멈춘다.
		if (AMmoPlayerController* Player = Cast<AMmoPlayerController>(PlayerController()))
		{
			Player->PickTarget(0);
		}
		break;
	case MmoScreen::EBack::OpenSettings:
		Ui->Open(EScreen::Settings);
		break;
	default:
		break;
	}
	return true;
}

void UMmoUiFlow::CloseFor(MmoScreen::ELeave Leave)
{
	if (Leave != MmoScreen::ELeave::Died)
	{
		WorldAssets.Reset();
	}
	for (const EScreen Screen : MmoScreen::ClosedBy(Ui->Screens(), Leave))
	{
		Ui->Close(Screen);
	}
	// 확인 창이 떠 있지 않아도(불러오는 중) 뒤에 선 물음은 버린다.
	if (UMmoConfirmViewModel* Asked = Ui->FindViewModel<UMmoConfirmViewModel>())
	{
		Asked->Clear();
	}
}

void UMmoUiFlow::PreloadWorldAssets()
{
	TArray<FSoftObjectPath> Paths;
	for (const MmoScreen::FScreen& Row : MmoScreen::Screens)
	{
		if (Row.Scope == MmoScreen::EScope::Window)
		{
			Paths.Add(Ui->ClassPath(Row.Screen));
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

void UMmoUiFlow::ShowEvents()
{
	UMmoSession& Net = Session();
	UMmoCueSubsystem* Cues = GetLocalPlayer()->GetWorld() ? GetLocalPlayer()->GetWorld()->GetSubsystem<UMmoCueSubsystem>() : nullptr;
	// 실패한 요청의 이유를 알림 층에 띄운다(93의 알림 틀). 요청 번호가 있는 요청의 실패와 얻은 것(32)도 같다.
	const AMmoPlayerController* Hunter = Cast<AMmoPlayerController>(PlayerController());
	const bool bAuto = Hunter && Hunter->IsAutoHunting();
	for (const portfolio::mmo::FailReason Reason : Net.Combat().TakeNotices())
	{
		// 자동 사냥은 대상을 놓치면 스스로 다음 대상을 고른다. 내가 한 일이 아니라서 알리지 않는다.
		if (bAuto && (Reason == portfolio::mmo::FAIL_REASON_NO_TARGET || Reason == portfolio::mmo::FAIL_REASON_INVALID_TARGET
			|| Reason == portfolio::mmo::FAIL_REASON_OUT_OF_RANGE || Reason == portfolio::mmo::FAIL_REASON_BLOCKED))
		{
			continue;
		}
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
	if (const MmoWorld::EPartyEnd End = Net.Party().TakeEnd(); End != MmoWorld::EPartyEnd::None)
	{
		ShowNotice(MmoText::Get(&Net, End == MmoWorld::EPartyEnd::Kicked ? TEXT("notice.partyKicked") : TEXT("notice.partyDissolved")), EMmoNoticeTone::Warning);
	}
	// 필드 보스의 등장(43): 가운데 위의 큰 글과 소리. 죽음은 채팅의 시스템 줄로만 알린다.
	for (const uint32_t Boss : Net.Bosses().TakeAppeared())
	{
		const portfolio::mmo::data::MonstersRow* Row = Net.Data().Monster(Boss);
		ShowBanner(Row ? MmoText::Get(&Net, Row->name_key()) : FText(), MmoText::Get(&Net, TEXT("banner.boss")), EMmoNoticeTone::Warning);
		if (Cues)
		{
			Cues->PlayUi(EMmoCue::UiBossAppeared);
		}
	}
	// 한 번에 여럿이 와도 소리는 종류마다 하나만 낸다.
	TSet<EMmoCue> Heard;
	for (const uint32_t Skill : Net.Skills().TakeLearned())
	{
		Heard.Add(EMmoCue::UiQuest);
		const portfolio::mmo::data::SkillsRow* Row = Net.Data().Skill(Skill);
		ShowNotice(MmoText::Format(&Net, TEXT("notice.skillLearned"), { Row ? MmoText::Get(&Net, Row->name_key()).ToString() : FString() }), EMmoNoticeTone::Reward);
	}
	for (const MmoWorld::FRequestDone& Done : Net.Inventory().TakeDone())
	{
		switch (Done.Kind)
		{
		case portfolio::mmo::Packet::kUseItem:
			if (const portfolio::mmo::data::ItemsRow* Item = Net.Data().Item(Done.ItemId); Cues && Item &&
				(Item->use() == portfolio::mmo::data::ITEM_USE_HEAL_HP || Item->use() == portfolio::mmo::data::ITEM_USE_HEAL_MP))
			{
				if (const APawn* Self = PlayerController() ? PlayerController()->GetPawn() : nullptr)
				{
					Cues->Play(EMmoCue::Drink, 0, static_cast<int32>(Item->use()), Self->GetActorLocation());
				}
			}
			break;
		case portfolio::mmo::Packet::kEquip:
		case portfolio::mmo::Packet::kUnequip:
		case portfolio::mmo::Packet::kStorageDeposit:
		case portfolio::mmo::Packet::kStorageWithdraw:
			Heard.Add(EMmoCue::UiEquip);
			break;
		case portfolio::mmo::Packet::kBuy:
		case portfolio::mmo::Packet::kSell:
			Heard.Add(EMmoCue::UiCoin);
			break;
		case portfolio::mmo::Packet::kQuestAccept:
		case portfolio::mmo::Packet::kQuestComplete:
		{
			Heard.Add(EMmoCue::UiQuest);
			const bool bComplete = Done.Kind == portfolio::mmo::Packet::kQuestComplete;
			// 끝낸 답과 QuestState 가운데 무엇이 먼저 와도 방금 끝낸 퀘스트의 이름을 쓴다.
			const MmoWorld::FQuestState& Quests = Net.Quests();
			const int32 Index = static_cast<int32>(Quests.Completed()) - (bComplete && !Quests.IsAccepted() ? 1 : 0);
			if (Index >= 0 && Index < Net.Data().Quests.rows_size())
			{
				ShowBanner(MmoText::Get(&Net, bComplete ? TEXT("banner.questComplete") : TEXT("banner.questAccepted")),
					MmoText::Get(&Net, Net.Data().Quests.rows(Index).name_key()), EMmoNoticeTone::Reward);
			}
			break;
		}
		default:
			break;
		}
	}
	ON_SCOPE_EXIT
	{
		for (const EMmoCue Cue : Heard)
		{
			if (Cues)
			{
				Cues->PlayUi(Cue);
			}
		}
	};
	bool bPicked = false;
	for (const MmoWorld::FItemGain& Gain : Net.Inventory().TakeGains())
	{
		if (Gain.Reason == portfolio::mmo::GAIN_REASON_PICK_UP && !bPicked && Cues)
		{
			// 한 번에 여럿을 주워도 빛은 한 번이다.
			bPicked = true;
			if (const APawn* Self = PlayerController() ? PlayerController()->GetPawn() : nullptr)
			{
				Cues->Play(EMmoCue::PickUp, 0, 0, Self->GetActorLocation());
			}
		}
		if (Gain.Reason == portfolio::mmo::GAIN_REASON_PICK_UP || Gain.Reason == portfolio::mmo::GAIN_REASON_GATHER)
		{
			Heard.Add(EMmoCue::UiPickUp);
		}
		else if (Gain.Reason == portfolio::mmo::GAIN_REASON_CRAFT)
		{
			Heard.Add(EMmoCue::UiCraft);
		}
		if (Gain.Reason == portfolio::mmo::GAIN_REASON_CRAFT && Ui->IsOpen(EScreen::Craft))
		{
			// 제작 화면은 결과의 띠로 알린다.
			continue;
		}
		const bool bItem = Net.Data().Item(Gain.ItemId) != nullptr;
		ShowGain(bItem ? Gain.ItemId : UMmoItemSlotViewModel::GoldItemId, bItem ? static_cast<int64>(Gain.Count) : static_cast<int64>(Gain.Gold));
	}
}

void UMmoUiFlow::BeginLoading(EScreen Destination, const TCHAR* MessageKey)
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
	Ui->SetCovered(true);
}

void UMmoUiFlow::TickLoading(float DeltaTime)
{
	if (!Transition.Active())
	{
		return;
	}
	const EScreen Destination = Transition.Target();
	const UUserWidget* Widget = Ui->Widget(Destination);
	bool bScreenReady = Ui->IsOpen(Destination) && Widget && Widget->GetParent();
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
			&& PC->GetPawn() == Entities->FindActor(World.SelfId()) && PC->GetViewTarget() == PC->GetPawn()
			&& GetLocalPlayer()->GetWorld()->GetSubsystem<UMmoCueSubsystem>()->Ready();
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
		bFieldStreamed = TexturesStreamed();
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

void UMmoUiFlow::EndLoading()
{
	Transition.End();
	if (Loading && Loading->IsInViewport())
	{
		Loading->RemoveFromParent();
		Ui->SetCovered(false);
	}
}

void UMmoUiFlow::RefreshTexts()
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

void UMmoUiFlow::ShowNotice(const FText& Message, EMmoNoticeTone Tone)
{
	WithNotice([Message, Tone](UMmoNoticeWidget& Widget) { Widget.Show(Message, Tone); });
}

void UMmoUiFlow::ShowGain(uint32 ItemId, int64 Amount)
{
	WithNotice([ItemId, Amount](UMmoNoticeWidget& Widget) { Widget.ShowGain(ItemId, Amount); });
}

void UMmoUiFlow::ShowBanner(const FText& Title, const FText& Detail, EMmoNoticeTone Tone)
{
	WithNotice([Title, Detail, Tone](UMmoNoticeWidget& Widget) { Widget.Announce(Title, Detail, Tone); });
}

void UMmoUiFlow::WithNotice(TFunction<void(UMmoNoticeWidget&)> Use)
{
	if (Notice)
	{
		Use(*Notice);
		return;
	}
	const FSoftClassPath Path = MmoUiPaths::ClassOf(MmoUiPaths::Notice);
	UAssetManager::GetStreamableManager().RequestAsyncLoad(Path, FStreamableDelegate::CreateWeakLambda(this, [this, Path, Use = MoveTemp(Use)]
	{
		if (!Ui->GetRoot())
		{
			return;
		}
		if (!Notice)
		{
			Notice = CreateWidget<UMmoNoticeWidget>(PlayerController(), Path.ResolveClass());
			Ui->GetRoot()->AddAboveScreens(*Notice);
			NameTags->SetNotices(*Notice);
		}
		Use(*Notice);
	}));
}

int32 UMmoUiFlow::Confirm(const FText& Message, TFunction<void()> OnYes, TFunction<void()> OnNo, const TCHAR* YesKey, const TCHAR* NoKey)
{
	return Ui->ViewModel<UMmoConfirmViewModel>()->Ask(Message, MoveTemp(OnYes), MoveTemp(OnNo), YesKey, NoKey);
}

void UMmoUiFlow::UpdateInvite()
{
	MmoWorld::FParty& Party = Session().Party();
	Party.ExpireInvite(Session().World().Clock().Now(FPlatformTime::Seconds()));
	// 답하지 않은 초대가 만료되면 그 물음만 내린다(42). 떠 있든 다른 물음 뒤에 서 있든 같다.
	if (InviteConfirm != 0 && !Party.Invite())
	{
		Ui->ViewModel<UMmoConfirmViewModel>()->Remove(std::exchange(InviteConfirm, 0));
	}
}

void UMmoUiFlow::Quantity(const FText& Title, int32 Max, TFunction<void(int32)> OnChosen, uint32 UnitPrice)
{
	Ui->ViewModel<UMmoQuantityViewModel>()->Ask(Title, Max, MoveTemp(OnChosen), UnitPrice);
}

void UMmoUiFlow::LogOut()
{
	Confirm(MmoText::Get(GetLocalPlayer(), TEXT("settings.logOutQuestion")), [this]
	{
		Session().LogOut();
	});
}

void UMmoUiFlow::ShowGuide()
{
	Ui->Open(EScreen::Guide);
	// 처음 들어온 캐릭터에게 한 번만 스스로 뜬다(94).
	UMmoGameUserSettings& Settings = UMmoGameUserSettings::Get();
	const FString Key = UTF8_TO_TCHAR(MmoWorld::FGuideSeen::Key(TCHAR_TO_UTF8(*Session().ServerAddress()), Session().EnteredCharacterId()).c_str());
	if (!Settings.GuideSeen.Contains(Key))
	{
		Settings.GuideSeen.Add(Key);
		Settings.SaveSettings();
	}
}

void UMmoUiFlow::ConfirmCharacterSelect()
{
	Confirm(MmoText::Get(GetLocalPlayer(), TEXT("settings.characterSelectQuestion")), [this] { ReturnToCharacterSelect(); });
}

bool UMmoUiFlow::TexturesStreamed()
{
	FStreamingManagerCollection& All = IStreamingManager::Get();
	if (!All.IsRenderAssetStreamingEnabled(EStreamableRenderAssetType::None))
	{
		return true;
	}
	FlushRenderingCommands();
	All.UpdateResourceStreaming(0.f, true);
	return All.GetRenderAssetStreamingManager().BlockTillAllRequestsFinished(.005f, true) == 0;
}

void UMmoUiFlow::QuitGame()
{
	Confirm(MmoText::Get(GetLocalPlayer(), TEXT("settings.quitQuestion")), [this]
	{
		// 월드 안이면 로그아웃과 같은 길(Logout을 보내고 서버가 닫기를 기다림)로 나간 뒤 끝낸다(77).
		if (Session().Phase() == MmoWorld::ESessionPhase::InWorld)
		{
			bQuitting = true;
			Session().LogOut();
			return;
		}
		Session().LogOut();
		UKismetSystemLibrary::QuitGame(GetLocalPlayer()->GetWorld(), nullptr, EQuitPreference::Quit, false);
	});
}

void UMmoUiFlow::ReturnToCharacterSelect()
{
	BeginLoading(EScreen::CharacterSelect, TEXT("select.title"));
	Session().LeaveWorld();
	CloseFor(MmoScreen::ELeave::LeftWorld);
	Ui->Open(EScreen::CharacterSelect);
}

void UMmoUiFlow::HandlePacket(const portfolio::mmo::Packet& Packet)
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
	if (Packet.body_case() == portfolio::mmo::Packet::kPartyInvited && Ui->IsOpen(EScreen::Hud))
	{
		const auto Answer = [this](bool bAccept)
		{
			portfolio::mmo::Packet Reply;
			Reply.mutable_party_answer()->set_accept(bAccept);
			Session().Send(Reply);
			Session().Party().ClearInvite();
		};
		// 초대는 하나뿐이라(새 초대가 옛 초대를 바꿈) 옛 초대의 물음이 남아 있으면 먼저 내린다.
		Ui->ViewModel<UMmoConfirmViewModel>()->Remove(InviteConfirm);
		InviteConfirm = Confirm(MmoText::Format(GetLocalPlayer(), TEXT("party.invited"), { UTF8_TO_TCHAR(Packet.party_invited().inviter_name().c_str()) }),
			[Answer] { Answer(true); }, [Answer] { Answer(false); }, TEXT("party.accept"), TEXT("party.decline"));
	}
	// 창고를 열면(StorageOpen의 답) 창고 창을 연다(75).
	if (Packet.body_case() == portfolio::mmo::Packet::kStorage && Ui->IsOpen(EScreen::Hud) && !Ui->IsOpen(EScreen::Death))
	{
		Ui->Close(EScreen::Inventory);
		Ui->Open(EScreen::Storage);
	}
	if (Packet.body_case() == portfolio::mmo::Packet::kLoginResult
		&& Packet.login_result().result() == portfolio::mmo::LOGIN_RESULT_CODE_OK)
	{
		BeginLoading(EScreen::CharacterSelect, TEXT("select.title"));
		Ui->Close(EScreen::Login);
		Ui->Open(EScreen::CharacterSelect);
		if (!MmoDev::Has(TEXT("MmoEnter")))
		{
			ShootFromCommandLine(12.0f);
			// 개발용: -MmoOpen=CharacterCreate면 만들기 화면까지 연다.
			if (FString Screen; MmoDev::Value(TEXT("MmoOpen="), Screen) && Screen == TEXT("CharacterCreate"))
			{
				Ui->Open(EScreen::CharacterCreate);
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
		Ui->Close(EScreen::CharacterCreate);
		Ui->Close(EScreen::CharacterSelect);
		// 끊기기 전의 창을 정리한다. 죽은 채 끊기면 서버가 마을에서 되살려 보내고(Revived는 오지 않음), 아직 죽어 있으면 뒤따르는
		// EntitiesEnter가 사망 화면을 다시 연다. 창고의 내용은 연 연결에만 온다.
		Ui->Close(EScreen::Death);
		Ui->Close(EScreen::Storage);
		Ui->Open(EScreen::Hud);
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
		// 개발용: 화면을 찍을 때(-MmoShot, -MmoTour)는 안내가 찍으려는 창을 가리지 않게 띄우지 않는다.
		FString Shot;
		bGuide = bGuide && !MmoDev::Value(TEXT("MmoShot="), Shot) && !MmoDev::Value(TEXT("MmoTour="), Shot);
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
		Ui->Close(EScreen::Death);
	}
}

void UMmoUiFlow::ShowDeath()
{
	{
		// 내가 죽으면 열린 창을 닫고 사망 화면을 띄운다(대상은 전투 모델이 이미 풀었고, 자동 사냥은 컨트롤러가 끈다. 40).
		CloseFor(MmoScreen::ELeave::Died);
		Ui->Open(EScreen::Death);
	}
}

void UMmoUiFlow::Toggle(EScreen Screen)
{
	if (!Ui->IsOpen(Screen))
	{
		OpenInWorld(Screen);
		return;
	}
	if (Screen == EScreen::Inventory)
	{
		Ui->Close(EScreen::ItemDetail);
	}
	Ui->Close(Screen);
}

void UMmoUiFlow::OpenInWorld(EScreen Screen)
{
	if (Ui->IsOpen(EScreen::Hud) && !Ui->IsOpen(EScreen::Death))
	{
		Ui->Open(Screen);
	}
}

void UMmoUiFlow::FocusChat()
{
	UMmoHudWidget* Hud = Cast<UMmoHudWidget>(Ui->Widget(EScreen::Hud));
	// 죽은 동안에도 채팅한다(서버가 받음. 41).
	if (Hud && Ui->IsOpen(EScreen::Hud) && Hud->Chat())
	{
		Hud->Chat()->Focus();
	}
}

void UMmoUiFlow::ShowItemDetail(uint32 Slot, bool bEquipment)
{
	// 칸에 아이템이 있을 때만 연다. 창은 뷰모델의 값을 바인딩으로 그린다.
	if (Ui->ViewModel<UMmoItemDetailViewModel>()->Show(Session(), Slot, bEquipment))
	{
		Ui->Open(EScreen::ItemDetail);
	}
}

void UMmoUiFlow::ShowEnchant(uint32 ScrollItemId)
{
	Ui->Close(EScreen::ItemDetail);
	Ui->ViewModel<UMmoEnchantViewModel>()->Open(ScrollItemId);
	Ui->Open(EScreen::Enchant);
}

void UMmoUiFlow::HandleClosed(const FString& Reason)
{
	if (std::exchange(bQuitting, false))
	{
		UKismetSystemLibrary::QuitGame(GetLocalPlayer()->GetWorld(), nullptr, EQuitPreference::Quit, false);
		return;
	}
	const bool bWasPlaying = Ui->IsOpen(EScreen::Hud);
	if (Ui->IsOpen(EScreen::Login))
	{
		EndLoading();
	}
	else
	{
		BeginLoading(EScreen::Login, TEXT("login.logIn"));
	}
	CloseFor(MmoScreen::ELeave::Disconnected);
	Ui->Open(EScreen::Login);
	if (bWasPlaying && Reason != UMmoSession::LoggedOutReason)
	{
		ShowNotice(MmoText::Get(GetLocalPlayer(), TEXT("common.disconnected")));
	}
}

void UMmoUiFlow::HandleReconnecting(bool bReconnecting)
{
	// 다시 붙는 동안에는 시도마다 다시 띄워(1–30초 간격) 알림이 사라지지 않게 한다.
	if (Ui->IsOpen(EScreen::Hud) || Ui->IsOpen(EScreen::CharacterSelect))
	{
		ShowNotice(MmoText::Get(GetLocalPlayer(), bReconnecting ? TEXT("connection.reconnecting") : TEXT("connection.reconnected")));
	}
}

APlayerController* UMmoUiFlow::PlayerController() const
{
	return GetLocalPlayer()->GetPlayerController(GetLocalPlayer()->GetWorld());
}

UMmoSession& UMmoUiFlow::Session() const
{
	return *GetLocalPlayer()->GetGameInstance()->GetSubsystem<UMmoSession>();
}
