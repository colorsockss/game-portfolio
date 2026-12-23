#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Containers/Ticker.h"
#include "Protocol/MmoPackets.h"
#include "Data/GameData.h"
#include "Data/Strings.h"
#include "World/ClientState.h"
#include "World/FieldMap.h"
#include "World/SessionFlow.h"

#include "MmoSession.generated.h"

class UMmoConnection;

/**
 * 로그인한 세션 하나: 서버 주소, 로그인 ID, 다시 연결, 서버가 알려 준 것으로 채우는 모델(FClientState). 게임 인스턴스와 수명이 같아 화면이 바뀌어도 남는다.
 * 모델에 패킷을 반영하는 차례와 비우는 목록은 엔진 없는 FClientState에 있고, 세션은 연결과 로그인의 흐름만 맡는다.
 * 패킷은 늘 월드에 먼저 반영한 뒤 알리므로, 화면은 연결(UMmoConnection)이 아니라 이 세션의 델리게이트를 듣는다.
 */
UCLASS()
class UMmoSession : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	DECLARE_MULTICAST_DELEGATE(FOnConnected);
	DECLARE_MULTICAST_DELEGATE_OneParam(FOnPacket, const portfolio::mmo::Packet&);
	DECLARE_MULTICAST_DELEGATE_OneParam(FOnClosed, const FString& /* Reason */);
	DECLARE_MULTICAST_DELEGATE(FOnLanguageChanged);
	DECLARE_MULTICAST_DELEGATE_OneParam(FOnReconnecting, bool /* bReconnecting */);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** 서버에 연결해 LoginId로 로그인한다. 결과는 OnPacket의 LoginResult로, 실패는 OnClosed로도 온다. */
	void LogIn(const FString& InLoginId);

	/** 로그아웃한다(77): 월드 안이면 Logout을 보내고 서버가 닫기를 기다리며, 아니면 연결을 닫는다. 어느 쪽이든 OnClosed가 LoggedOutReason으로 온다. */
	void LogOut();

	/** 지금의 단계(117. 엔진 없는 MmoWorld::FSessionFlow가 정함). 월드의 요청은 InWorld에서만 나간다. */
	MmoWorld::ESessionPhase Phase() const { return Flow.Phase(); }

	/** 캐릭터를 만든다(캐릭터 선택 중). 결과는 OnPacket의 CreateCharacterResult와 바뀐 CharacterList로 온다. */
	void CreateCharacter(const FString& Name, portfolio::mmo::CharacterClass Class, bool bDemo = false);

	/** 이 캐릭터로 월드에 들어간다(캐릭터 선택 중). 결과는 OnPacket의 EnterWorldResult로 온다. */
	void EnterWorld(uint64 CharacterId);

	/** 로그인한 서버가 체험 캐릭터(94)를 만들 수 있다(LoginResult). */
	bool IsDemoAvailable() const { return bDemoAvailable; }

	/** 마지막으로 들어간 캐릭터 번호와 서버 주소(조작 안내를 본 캐릭터의 키. 94). */
	uint64 EnteredCharacterId() const { return LastCharacterId; }
	FString ServerAddress() const { return FString::Printf(TEXT("%s:%d"), *Host, Port); }

	/** 캐릭터 선택으로 돌아간다. 월드를 바로 비우고(액터가 지워짐), 서버는 CharacterList로 답한다. */
	void LeaveWorld();

	/** 이 계정의 캐릭터들. 마지막으로 받은 CharacterList다. */
	const portfolio::mmo::CharacterList& Characters() const { return CharacterList; }

	/** 스스로 로그아웃해 닫혔을 때 OnClosed의 까닭. */
	static inline const FString LoggedOutReason = TEXT("Logged out");

	const FString& LoginId() const { return CurrentLoginId; }
	const MmoWorld::FWorldState& World() const { return State.World; }
	/** 들어오고 나간 개체의 큐를 꺼내는 화면(UMmoEntitySubsystem)만 쓴다. */
	MmoWorld::FWorldState& World() { return State.World; }

	/** 내 대상과 기본 공격, 전투 사건. 서버의 패킷은 월드에 반영한 뒤 여기에 넘기고, 대상이 죽거나 나가 생긴 AttackStop은 세션이 보낸다. */
	MmoWorld::FCombatState& Combat() { return State.Combat; }

	/** 내 인벤토리(32). 요청 번호가 있는 요청(UseItem)은 여기서 패킷을 만들어 Send로 보낸다. */
	MmoWorld::FInventory& Inventory() { return State.Inventory; }

	/** 내 창고(75). StorageOpen의 답(Storage)부터 채워진다. 맡기기와 찾기의 요청은 Inventory()가 만든다. */
	const MmoWorld::FInventory& Storage() const { return State.Storage; }

	/** 채팅 기록(41). ChatReceived를 받으면 줄이 들고, 시스템 줄은 알림 패킷을 받은 쪽이 넣는다. 로그아웃하거나 끊기면 비운다. */
	MmoWorld::FChatLog& Chat() { return State.Chat; }

	/** 예고된 범위와 나와 있는 보스(43). AreaWarning과 FieldNotice가 오면 바뀌고, 등장과 죽음은 채팅의 시스템 줄로 쌓는다. 로그아웃하거나 끊기면 비운다. */
	MmoWorld::FBossWatch& Bosses() { return State.Bosses; }

	/** 내 파티와 받은 초대(42). 파티의 요청(PartyInvite 등)은 화면이 만들어 Send로 보낸다. 로그아웃하거나 끊기면 비운다(서버도 파티에서 뺌). */
	const MmoWorld::FParty& Party() const { return State.Party; }
	MmoWorld::FParty& Party() { return State.Party; }

	/** 퀘스트의 상태(50). QuestState가 오면 바뀌고, 받기와 끝내기는 인벤토리의 요청 번호로 보낸다(FInventory::QuestAccept). 로그아웃하거나 끊기면 비운다. */
	const MmoWorld::FQuestState& Quests() const { return State.Quests; }

	/** 퀘스트의 목표 자리(50. 내 레벨과 인벤토리로 (X, Z)에서 가장 가까운 것). 없으면 nullopt. HUD, 지도, 퀘스트 창, 목표까지 걷기가 함께 쓴다. */
	std::optional<MmoWorld::FPoint> QuestGoal(int32 X, int32 Z) const;

	/** 배운 스킬과 퀵슬롯(36). 퀵슬롯을 바꾸는 SetQuickslot은 여기서 만들어 Send로 보내고, 서버의 Quickslots가 오면 바뀐다. */
	const MmoWorld::FSkillBook& Skills() const { return State.Skills; }
	MmoWorld::FSkillBook& Skills() { return State.Skills; }

	/** 월드 안의 요청(AttackStart 등)을 보낸다. 월드 안(Phase가 InWorld)이 아니면 버린다: 다시 붙어 들어가기 전의 요청은 서버가 잘못된 패킷으로 끊는다. */
	void Send(const portfolio::mmo::Packet& Packet);

	/** 시작할 때 읽은 기획 데이터. */
	const MmoData::FGameData& Data() const { return GameData; }

	/** 화면의 글(Strings 테이블과 고른 언어). 글은 MmoText로 꺼낸다. */
	const MmoData::FStrings& Strings() const { return StringTable; }

	/** 언어를 바꾼다. 바뀌면 OnLanguageChanged로 알린다(열린 화면이 글을 다시 채움). 설정 창의 줄과 기기에 남기는 것은 77이다. */
	void SetLanguage(MmoData::ELanguage Language);

	FOnLanguageChanged OnLanguageChanged;

	/** 기획 데이터로 편 필드의 격자. 데이터를 읽지 못했으면 nullptr. */
	const MmoWorld::FFieldMap* Field() const { return FieldMap ? &*FieldMap : nullptr; }

	/** 연결되어 Login을 보냈다. */
	FOnConnected OnConnected;
	/** 서버가 보낸 패킷. 월드에는 이미 반영되어 있다. */
	FOnPacket OnPacket;
	/** 연결하지 못했거나 끊겼다. 다시 붙는 동안(64)에는 오지 않고, 다시 붙지 않거나 2분 동안 붙지 못했을 때 온다. */
	FOnClosed OnClosed;

	/**
	 * 다시 연결(64): 뜻하지 않게 끊겨 다시 붙는 시도를 할 때마다 true로, 다시 들어갔거나 로그인까지 됐을 때 false로 온다(그만두면 false 없이 OnClosed).
	 * 그동안 월드 모델과 액터는 그대로 두고, 다시 들어가면(EnterWorldResult) 모델을 새로 받은 것으로 바꾼다.
	 */
	FOnReconnecting OnReconnecting;


	/** 앱이 백그라운드에서 돌아왔다: 마지막으로 받은 때부터 15초가 지났으면 기다리지 않고 닫은 뒤 다시 붙는다(64). */
	void HandleForeground();

private:
	void HandleConnected();
	void HandlePacket(const portfolio::mmo::Packet& Packet);
	/** 기획 데이터를 읽는다. 개발 중(에디터, -game)에는 저장소의 생성물을, 패키지에서는 package.mjs가 실은 Content/Data를 읽는다. */
	void LoadData();
	void HandleClosed(const FString& Reason);
	UMmoConnection& Connection() const;


	/** EnterWorld를 보낸다(캐릭터 선택에서 누른 것과 다시 붙은 뒤의 것). */
	void SendEnterWorld(uint64 CharacterId);
	/** Delay초 뒤에 같은 서버로 다시 연결한다(64). */
	void ScheduleReconnect(double Delay);

	/** 세션의 단계와 다시 붙을지(117, 64). */
	MmoWorld::FSessionFlow Flow;
	FTSTicker::FDelegateHandle ReconnectTimer;

	/** 마지막으로 패킷을 받은 때(초. 백그라운드에서 돌아올 때 봄). */
	double LastReceived = 0.0;

	/** 연결할 서버. UMmoSettings의 값이고, 명령줄의 -MmoServer=호스트:포트가 이긴다. */
	FString Host;
	int32 Port = 0;
	bool bDemoAvailable = false;
	uint64 LastCharacterId = 0;
	FString CurrentLoginId;
	/** 서버가 알려 준 것으로 채우는 모델 전부. */
	MmoWorld::FClientState State;
	portfolio::mmo::CharacterList CharacterList;
	/** 시작할 때 한 번 읽은 기획 데이터. 읽지 못하면 해시가 0이라 서버가 DATA_MISMATCH로 거절한다. */
	MmoData::FGameData GameData;
	MmoData::FStrings StringTable;
	std::optional<MmoWorld::FFieldMap> FieldMap;
};
