#include "Net/MmoSession.h"

#include "Game/MmoDev.h"
#include <utility>

#include "Game/MmoGameUserSettings.h"

#include "Engine/GameInstance.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Net/MmoConnection.h"
#include "Net/MmoSettings.h"
#include "HAL/IConsoleManager.h"
#include "World/ChatLog.h"
#include "World/DevCommand.h"

void UMmoSession::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UMmoConnection* Net = Collection.InitializeDependency<UMmoConnection>();
	Net->OnConnected.AddUObject(this, &UMmoSession::HandleConnected);
	Net->OnPacket.AddUObject(this, &UMmoSession::HandlePacket);
	Net->OnClosed.AddUObject(this, &UMmoSession::HandleClosed);
	FCoreDelegates::ApplicationHasEnteredForegroundDelegate.AddUObject(this, &UMmoSession::HandleForeground);

	const UMmoSettings* Settings = GetDefault<UMmoSettings>();
	Host = Settings->ServerHost;
	Port = Settings->ServerPort;
	FString Server;
	if (FParse::Value(FCommandLine::Get(), TEXT("MmoServer="), Server))
	{
		FString PortText;
		// 끝의 콜론에서 나눠 [IPv6]:포트도 받는다(예: [::1]:7800).
		if (Server.Split(TEXT(":"), &Host, &PortText, ESearchCase::CaseSensitive, ESearchDir::FromEnd))
		{
			Port = FCString::Atoi(*PortText);
			if (Host.StartsWith(TEXT("[")) && Host.EndsWith(TEXT("]")))
			{
				Host = Host.Mid(1, Host.Len() - 2);
			}
		}
		else
		{
			Host = Server;
		}
	}

	LoadData();
}

void UMmoSession::LoadData()
{
	// 저장소의 생성물을 먼저 본다. 지난 패키징이 남긴 Content/Data가 있어도 개발 중에는 늘 지금 생성물을 읽는다.
	const FString Folders[] = {
		FPaths::ProjectDir() / TEXT("../shared/data/files"),
		FPaths::ProjectContentDir() / TEXT("Data"),
	};
	for (const FString& Folder : Folders)
	{
		if (!FPaths::FileExists(Folder / UTF8_TO_TCHAR(MmoData::HashFile.data())))
		{
			continue;
		}

		const std::optional<MmoData::FGameData> Loaded = MmoData::Load([&Folder](std::string_view Name) -> std::optional<std::string>
		{
			TArray<uint8> Bytes;
			const FString Path = Folder / FString(static_cast<int32>(Name.size()), Name.data());
			if (!FFileHelper::LoadFileToArray(Bytes, *Path, FILEREAD_Silent))
			{
				return std::nullopt;
			}

			return std::string(reinterpret_cast<const char*>(Bytes.GetData()), Bytes.Num());
		});
		if (Loaded)
		{
			GameData = *Loaded;
			StringTable.Load(GameData.Strings);
			// 기기에 남긴 언어(77. 처음에는 기기의 언어)로 시작한다. 개발용 -MmoLanguage=ko|en이 이긴다.
			FString Language = UMmoGameUserSettings::Get().LanguageCode();
			MmoDev::Value(TEXT("MmoLanguage="), Language);
			StringTable.SetLanguage(Language == TEXT("en") ? MmoData::ELanguage::English : MmoData::ELanguage::Korean);
			FieldMap = MmoWorld::FFieldMap::Make(GameData.Constants.field_size(), GameData.Zones.rows(), GameData.Grid);
			if (!FieldMap)
			{
				UE_LOG(LogMmoNet, Error, TEXT("The field size, a zone id or the map grid size in %s is out of range"), *Folder);
			}
			UE_LOG(LogMmoNet, Display, TEXT("Loaded game data %016llx from %s"), GameData.Hash, *Folder);
			return;
		}

		UE_LOG(LogMmoNet, Error, TEXT("Could not read the game data in %s"), *Folder);
		return;
	}

	UE_LOG(LogMmoNet, Error, TEXT("No game data found in %s or %s"), *Folders[0], *Folders[1]);
}

void UMmoSession::Deinitialize()
{
	if (UMmoConnection* Net = GetGameInstance()->GetSubsystem<UMmoConnection>())
	{
		Net->OnConnected.RemoveAll(this);
		Net->OnPacket.RemoveAll(this);
		Net->OnClosed.RemoveAll(this);
	}
	FCoreDelegates::ApplicationHasEnteredForegroundDelegate.RemoveAll(this);
	FTSTicker::GetCoreTicker().RemoveTicker(ReconnectTimer);
	Super::Deinitialize();
}

void UMmoSession::LogIn(const FString& InLoginId)
{
	CurrentLoginId = InLoginId;
	Flow.LogIn();
	State.Reset(true);
	CharacterList.Clear();
	Connection().Connect(Host, Port);
}

void UMmoSession::LogOut()
{
	// 월드 안이면 Logout을 보내고 서버가 저장하고 닫기를 기다린다(77). 닫히면 끊김 알림이 아니라 로그아웃으로 알린다.
	if (Flow.LogOut(Connection().IsConnected()))
	{
		portfolio::mmo::Packet Packet;
		Packet.mutable_logout();
		Connection().Send(Packet);
		return;
	}
	// 직접 닫으면 연결은 OnClosed를 보내지 않으므로 끊김을 여기서 처리한다.
	Connection().Close();
	HandleClosed(LoggedOutReason);
}

/** ID와 이름을 싣는 바이트의 상한. 규칙(16자, 한글 12자)보다 길어 틀린 이름은 틀렸다는 답을 받고, 패킷 상한(256)은 넘지 않는다. */
constexpr size_t LongestName = 64;

void UMmoSession::CreateCharacter(const FString& Name, portfolio::mmo::CharacterClass Class, bool bDemo)
{
	if (Flow.Phase() != MmoWorld::ESessionPhase::Characters)
	{
		return;
	}
	portfolio::mmo::Packet Packet;
	Packet.mutable_create_character()->set_name(MmoWorld::TrimUtf8(TCHAR_TO_UTF8(*Name), LongestName));
	Packet.mutable_create_character()->set_character_class(Class);
	Packet.mutable_create_character()->set_demo(bDemo);
	Connection().Send(Packet);
}

void UMmoSession::EnterWorld(uint64 CharacterId)
{
	// 캐릭터 선택에서만 보낸다(들어가는 중의 두 번째 누름, 다시 붙는 중의 누름은 버림).
	if (Flow.EnterWorld(CharacterId))
	{
		LastCharacterId = CharacterId;
		// 나온 뒤에 도착한 앞 월드의 패킷이 넣은 개체를 비운다.
		State.Reset(false);
		SendEnterWorld(CharacterId);
	}
}

void UMmoSession::SendEnterWorld(uint64 CharacterId)
{
	portfolio::mmo::Packet Packet;
	Packet.mutable_enter_world()->set_character_id(CharacterId);
	Connection().Send(Packet);
}

void UMmoSession::SendLeaveWorld()
{
	portfolio::mmo::Packet Packet;
	Packet.mutable_leave_world();
	Connection().Send(Packet);
}

void UMmoSession::SetLanguage(MmoData::ELanguage Language)
{
	if (StringTable.SetLanguage(Language))
	{
		OnLanguageChanged.Broadcast();
	}
}

#if !UE_BUILD_SHIPPING
namespace
{
	/** 개발 빌드의 콘솔 명령: 언어를 바꾼다(ko, en). 열린 화면의 글이 다시 채워지는지 보는 데 쓴다. */
	FAutoConsoleCommandWithWorldAndArgs GMmoLanguageCommand(
		TEXT("Mmo.Language"),
		TEXT("Switch the screen language: 'Mmo.Language en' or 'Mmo.Language ko'."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic([](const TArray<FString>& Args, UWorld* World)
		{
			if (UMmoSession* Session = World && World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<UMmoSession>() : nullptr)
			{
				Session->SetLanguage(Args.Num() > 0 && Args[0] == TEXT("en") ? MmoData::ELanguage::English : MmoData::ELanguage::Korean);
			}
		}));

	/** 개발 빌드의 콘솔 명령: 글 한 줄을 DevCommand로 보낸다(채팅 입력의 /로 시작하는 줄과 같음. 41). --dev 서버만 실행한다. 예: Mmo.Dev tp 100 -20 */
	FAutoConsoleCommandWithWorldAndArgs GMmoDevCommand(
		TEXT("Mmo.Dev"),
		TEXT("Send a dev command line to a --dev server, e.g. 'Mmo.Dev tp 100 -20' or 'Mmo.Dev spawn 1'."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic([](const TArray<FString>& Args, UWorld* World)
		{
			UMmoSession* Session = World && World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<UMmoSession>() : nullptr;
			if (Session && Session->World().InWorld())
			{
				Session->Send(MmoWorld::DevCommandPacket(TCHAR_TO_UTF8(*FString::Join(Args, TEXT(" ")))));
			}
		}));
}
#endif

void UMmoSession::LeaveWorld()
{
	// 다시 붙는 중이면 보내지 않는다(다시 붙은 뒤 캐릭터 선택에 섬).
	if (Flow.LeaveWorld())
	{
		SendLeaveWorld();
	}
	// 캐릭터 선택으로 가면 서버가 파티에서 뺀다(42). 채팅 기록은 남긴다.
	State.Reset(false);
}

std::optional<MmoWorld::FPoint> UMmoSession::QuestGoal(int32 X, int32 Z) const
{
	const MmoWorld::FEntity* Me = State.World.SelfEntity();
	return State.Quests.Goal(GameData, State.Inventory, Me ? Me->Info.level() : 0, { X, Z });
}

void UMmoSession::Send(const portfolio::mmo::Packet& Packet)
{
	if (Flow.Phase() == MmoWorld::ESessionPhase::InWorld && Connection().IsConnected())
	{
		Connection().Send(Packet);
	}
}

void UMmoSession::HandleConnected()
{
	portfolio::mmo::Packet Packet;
	portfolio::mmo::Login* Login = Packet.mutable_login();
	Login->set_protocol_version(portfolio::mmo::PROTOCOL_VERSION_CURRENT);
	Login->set_login_id(MmoWorld::TrimUtf8(TCHAR_TO_UTF8(*CurrentLoginId), LongestName));
	Login->set_data_hash(GameData.Hash);
	Connection().Send(Packet);
	Flow.Connected();
	OnConnected.Broadcast();
}

void UMmoSession::HandlePacket(const portfolio::mmo::Packet& Packet)
{
	if (Packet.body_case() == portfolio::mmo::Packet::kCharacterList)
	{
		CharacterList = Packet.character_list();
	}
	if (Packet.body_case() == portfolio::mmo::Packet::kLoginResult)
	{
		bDemoAvailable = Packet.login_result().demo_available();
	}
	const double Now = FPlatformTime::Seconds();
	// 단계가 이 패킷으로 세션이 할 일을 정한다(117).
	const MmoWorld::FSessionFlow::FReceived Step = Flow.Received(Packet);
	if (Step.ResetChat)
	{
		// 다시 들어갔으면 끊기기 전의 월드를 비우고 새로 받은 것으로 바꾼다(액터는 나간 큐로 지워지고 새 EntitiesEnter로 다시 생김). 시계는 EnterWorldResult가 다시 맞춘다.
		State.Reset(*Step.ResetChat);
	}
	if (Step.bGaveUp)
	{
		// 다시 들어가기가 거절됐으면 캐릭터 선택에 있으므로 다시 붙는 것을 그만두고 끊김으로 알린다.
		Connection().Close();
		OnClosed.Broadcast(TEXT("Could not re-enter the world"));
		return;
	}
	if (const std::optional<portfolio::mmo::Packet> Stop = State.Apply(Packet, Now, Field(), GameData, StringTable))
	{
		Send(*Stop);
	}
	if (Step.Reenter != 0)
	{
		// 다시 붙어 로그인이 되면 월드에 있던 캐릭터로 다시 들어간다. 이 LoginResult는 화면에 알리지 않는다(캐릭터 선택을 열지 않게).
		SendEnterWorld(Step.Reenter);
		return;
	}
	if (Step.bReconnected)
	{
		UE_LOG(LogMmoNet, Display, TEXT("Reconnected (%s)"), Flow.Phase() == MmoWorld::ESessionPhase::InWorld ? TEXT("re-entered the world") : TEXT("at the character list"));
		OnReconnecting.Broadcast(false);
	}
	if (Step.bLeave)
	{
		SendLeaveWorld();
		State.Reset(false);
		return;
	}
	OnPacket.Broadcast(Packet);
}

void UMmoSession::ScheduleReconnect(double Delay)
{
	FTSTicker::GetCoreTicker().RemoveTicker(ReconnectTimer);
	ReconnectTimer = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this](float)
	{
		UE_LOG(LogMmoNet, Display, TEXT("Reconnecting to %s:%d"), *Host, Port);
		Connection().Connect(Host, Port);
		return false;
	}), static_cast<float>(Delay));
}

void UMmoSession::HandleForeground()
{
	Flow.Foreground(FPlatformTime::Seconds());
	if (!Connection().IsConnected())
	{
		// 뒤로 가기 전부터 다시 붙던 중이면 남은 간격을 기다리지 않고 지금 시도한다.
		if (Flow.Phase() == MmoWorld::ESessionPhase::Reconnecting)
		{
			ScheduleReconnect(0.0);
		}
	}
	else
	{
		// 서버가 이미 끊었으면 쌓인 것을 읽는 대로, 망이 죽었으면 1초 뒤에 연결이 닫힘을 알린다.
		Connection().Resume();
	}
}

void UMmoSession::HandleClosed(const FString& InReason)
{
	// 내가 로그아웃해 서버가 닫은 것은 끊김이 아니다.
	const MmoWorld::FSessionFlow::FClosed Step = Flow.Closed(InReason == LoggedOutReason, FPlatformTime::Seconds(), FMath::FRand());
	const FString Reason = Step.bLoggedOut ? LoggedOutReason : InReason;
	if (const std::optional<double>& Delay = Step.RetrySeconds)
	{
		// 다시 붙는 동안 월드(액터와 HUD)는 그대로 둔다.
		UE_LOG(LogMmoNet, Display, TEXT("Connection lost (%s); reconnecting in %.0f s"), *Reason, *Delay);
		ScheduleReconnect(*Delay);
		OnReconnecting.Broadcast(true);
		return;
	}
	// 다시 붙지 않거나 그만뒀다(OnReconnecting(false)는 다시 붙었을 때만 옴). 보이던 개체(내 캐릭터 포함)가 모두 나간 것으로 큐에 들어가 화면이 지운다.
	// 남은 다시 연결의 예약은 지운다(다시 붙기를 기다리는 중에 로그아웃했을 때 타이머가 다시 로그인하지 않게).
	FTSTicker::GetCoreTicker().RemoveTicker(ReconnectTimer);
	State.Reset(true);
	OnClosed.Broadcast(Reason);
}

UMmoConnection& UMmoSession::Connection() const
{
	return *GetGameInstance()->GetSubsystem<UMmoConnection>();
}
