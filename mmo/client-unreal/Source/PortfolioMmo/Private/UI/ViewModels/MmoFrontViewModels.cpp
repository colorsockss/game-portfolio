#include "UI/ViewModels/MmoFrontViewModels.h"
#include "Screen/MmoScreens.h"

#include "Game/MmoDev.h"
#include "Game/MmoGameUserSettings.h"
#include "Misc/CommandLine.h"
#include "Net/MmoConnection.h"
#include "Net/MmoSession.h"
#include "Net/MmoSettings.h"
#include "Screen/MenuViews.h"
#include "UI/MmoIcons.h"
#include "UI/MmoText.h"
#include "UI/MmoUiFlow.h"
#include "UiScreenManager.h"

void UMmoLoginViewModel::Start()
{
	UMmoSession& Net = Session();
	Net.OnConnected.AddUObject(this, &UMmoLoginViewModel::HandleConnected);
	Net.OnPacket.AddUObject(this, &UMmoLoginViewModel::HandlePacket);
	Net.OnClosed.AddUObject(this, &UMmoLoginViewModel::HandleClosed);
	// 명령줄의 -MmoLogin=아이디는 처음 한 번만 쓴다(로그아웃 뒤에 다시 로그인하지 않게).
	static bool bUsedCommandLine = false;
	FString Id;
	if (!bUsedCommandLine && MmoDev::Value(TEXT("MmoLogin="), Id))
	{
		bUsedCommandLine = true;
		LogIn(Id);
	}
}

void UMmoLoginViewModel::Open()
{
	if (LoginId.IsEmpty())
	{
		UI_SET_TEXT(LoginId, FText::FromString(UMmoGameUserSettings::Get().LastLoginId));
	}
}

void UMmoLoginViewModel::LogIn(const FString& Id)
{
	UMmoSession& Net = Session();
	bExplained = false;
	UI_SET_TEXT(LoginId, FText::FromString(Id));
	UI_SET(bLogInWaiting, true);
	UI_SET_TEXT(Status, MmoText::Get(&Net, TEXT("login.connecting")));
	Flow().BeginLoading(MmoScreen::EScreen::CharacterSelect, TEXT("login.connecting"));
	Net.LogIn(Id);
}

void UMmoLoginViewModel::HandleConnected()
{
	// 서버가 내려가며 알린 까닭은 다시 붙으면 끝난 일이다. 남겨 두면 다음 끊김을 설명하지 않는다.
	bExplained = false;
	UI_SET_TEXT(Status, MmoText::Get(&Session(), TEXT("login.loggingIn")));
}

void UMmoLoginViewModel::HandlePacket(const portfolio::mmo::Packet& Packet)
{
	UMmoSession& Net = Session();
	if (Packet.body_case() == portfolio::mmo::Packet::kLoginResult)
	{
		const portfolio::mmo::LoginResultCode Result = Packet.login_result().result();
		UE_LOG(LogMmoNet, Display, TEXT("LoginResult %s"), UTF8_TO_TCHAR(portfolio::mmo::LoginResultCode_Name(Result).c_str()));
		if (Result == portfolio::mmo::LOGIN_RESULT_CODE_OK)
		{
			UI_SET_TEXT(Status, MmoText::Format(&Net, TEXT("login.loggedIn"), { Net.LoginId() }));
			return;
		}
		// 버전(패킷)이나 데이터(테이블, 맵)가 서버와 다르면 다시 붙어도 같으므로 새 빌드를 받는 곳을 보인다(다른 까닭의 글에는 넣을 자리가 없다).
		UI_SET_TEXT(Status, MmoText::Format(&Net, UTF8_TO_TCHAR(MmoScreen::LoginResultKey(Result)), { GetDefault<UMmoSettings>()->ReleasesUrl }));
		// 서버가 이어서 연결을 끊으므로 끊김 메시지로 덮지 않는다.
		bExplained = true;
	}
	else if (Packet.body_case() == portfolio::mmo::Packet::kKicked)
	{
		const portfolio::mmo::KickReason Reason = Packet.kicked().reason();
		UE_LOG(LogMmoNet, Display, TEXT("Kicked %s"), UTF8_TO_TCHAR(portfolio::mmo::KickReason_Name(Reason).c_str()));
		UI_SET_TEXT(Status, MmoText::Get(&Net, UTF8_TO_TCHAR(MmoScreen::KickKey(Reason))));
		bExplained = true;
	}
}

void UMmoLoginViewModel::HandleClosed(const FString& Reason)
{
	if (Reason == UMmoSession::LoggedOutReason)
	{
		UI_SET_TEXT(Status, MmoText::Get(&Session(), TEXT("login.loggedOut")));
	}
	else if (!bExplained)
	{
		UI_SET_TEXT(Status, MmoText::Get(&Session(), TEXT("common.disconnected")));
	}
	UI_SET(bLogInWaiting, false);
}

void UMmoCharacterSlotViewModel::Set(const FText& InTitle, const FText& InDetail, bool bInAllowed, bool bInSelected, int32 InCharacterClass)
{
	UI_SET_TEXT(Title, InTitle);
	UI_SET_TEXT(Detail, InDetail);
	UI_SET(CharacterClass, InCharacterClass);
	UI_SET(bAllowed, bInAllowed);
	UI_SET(bSelected, bInSelected);
}

void UMmoCharacterSelectViewModel::Start()
{
	for (int32 Index = 0; Index < SlotCount; ++Index)
	{
		Slots.Add(NewObject<UMmoCharacterSlotViewModel>(this));
	}
	// 닫혀 있는 동안에도 목록이 바뀌면(만들기 화면에서 만듦) 다시 채운다.
	Session().OnPacket.AddUObject(this, &UMmoCharacterSelectViewModel::HandlePacket);
}

void UMmoCharacterSelectViewModel::Refresh(UMmoSession& InSession)
{
	// 언어가 바뀌면 칸의 글(직업과 레벨)을 다시 채운다.
	if (InSession.Strings().Version() != ShownLanguage)
	{
		Show();
	}
}

void UMmoCharacterSelectViewModel::Open()
{
	bEntering = false;
	UI_SET_TEXT(Status, FText::GetEmpty());
	Selected = Session().Characters().characters_size() > 0 ? 0 : INDEX_NONE;
	Show();
	EnterFromCommandLine();
}

void UMmoCharacterSelectViewModel::Select(int32 Index)
{
	Selected = Index;
	Show();
}

void UMmoCharacterSelectViewModel::TryClass(uint32 Class)
{
	TriedClass = Class;
	Show();
}

void UMmoCharacterSelectViewModel::Enter()
{
	UMmoSession& Net = Session();
	if (bEntering || Selected == INDEX_NONE || Selected >= Net.Characters().characters_size())
	{
		return;
	}
	if (Net.Phase() != MmoWorld::ESessionPhase::Characters)
	{
		// 다시 붙는 중의 요청은 보내지지 않는다. 들어가는 중으로 두면 답 없이 잠긴다.
		UI_SET_TEXT(Status, MmoText::Get(&Net, TEXT("connection.reconnecting")));
		return;
	}
	bEntering = true;
	Flow().BeginLoading(MmoScreen::EScreen::Hud, TEXT("select.entering"));
	UI_SET_TEXT(Status, MmoText::Get(&Net, TEXT("select.entering")));
	Net.EnterWorld(Net.Characters().characters(Selected).id());
	Show();
}

void UMmoCharacterSelectViewModel::EnterFromCommandLine()
{
	static bool bUsedCommandLine = false;
	if (!bUsedCommandLine && Session().Characters().characters_size() > 0 && MmoDev::Has(TEXT("MmoEnter")))
	{
		bUsedCommandLine = true;
		Selected = 0;
		Enter();
	}
}

void UMmoCharacterSelectViewModel::HandlePacket(const portfolio::mmo::Packet& Packet)
{
	if (Packet.body_case() == portfolio::mmo::Packet::kCharacterList)
	{
		Selected = MmoScreen::SelectAfterList(Packet.character_list().characters_size(), ShownCount, Selected);
		Show();
		EnterFromCommandLine();
	}
	else if (Packet.body_case() == portfolio::mmo::Packet::kEnterWorldResult
		&& Packet.enter_world_result().result() != portfolio::mmo::ENTER_WORLD_RESULT_CODE_OK)
	{
		bEntering = false;
		UI_SET_TEXT(Status, MmoText::Get(&Session(), UTF8_TO_TCHAR(MmoScreen::EnterWorldResultKey(Packet.enter_world_result().result()))));
		Show();
	}
}

void UMmoCharacterSelectViewModel::Show()
{
	UMmoSession& Net = Session();
	ShownLanguage = Net.Strings().Version();
	const portfolio::mmo::CharacterList& List = Net.Characters();
	ShownCount = List.characters_size();
	for (int32 Index = 0; Index < Slots.Num(); ++Index)
	{
		const bool bFilled = Index < List.characters_size();
		if (bFilled)
		{
			const auto& Character = List.characters(Index);
			const TCHAR* ClassKey = MmoText::ClassKey(Character.character_class());
			Slots[Index]->Set(FText::FromString(UTF8_TO_TCHAR(Character.name().c_str())),
				MmoText::Format(&Net, TEXT("hud.level"), { MmoText::Get(&Net, ClassKey).ToString(), FString::FromInt(Character.level()) }),
				!bEntering, Index == Selected, Character.character_class());
		}
		else
		{
			Slots[Index]->Set(MmoText::Get(&Net, TEXT("select.emptySlot")), FText::GetEmpty(), false, Index == Selected, 0);
		}
	}
	UI_SET(bEnterAllowed, Selected != INDEX_NONE && !bEntering);
	UI_SET(bCreateAllowed, List.characters_size() < portfolio::mmo::CONSTANT_MAX_CHARACTERS && !bEntering);
	const bool bPicked = Selected != INDEX_NONE && Selected < List.characters_size();
	const portfolio::mmo::data::ClassesRow* Tried = TriedClass ? Net.Data().Class(TriedClass) : nullptr;
	UI_SET(ListVisibility, Tried ? ESlateVisibility::Hidden : ESlateVisibility::SelfHitTestInvisible);
	UI_SET(PreviewClass, Tried ? static_cast<int32>(TriedClass) : bPicked ? static_cast<int32>(List.characters(Selected).character_class()) : 0);
	UI_SET(PreviewWeapon, Tried ? static_cast<int32>(Tried->start_weapon()) : bPicked ? static_cast<int32>(List.characters(Selected).weapon_item_id()) : 0);
}

void UMmoCharacterCreateViewModel::Start()
{
	Session().OnPacket.AddUObject(this, &UMmoCharacterCreateViewModel::HandlePacket);
}

void UMmoCharacterCreateViewModel::Open()
{
	UMmoSession& Net = Session();
	UI_SET_TEXT(NameHint, MmoText::Get(&Net, TEXT("create.nameHint")));
	UI_SET_TEXT(Status, FText::GetEmpty());
	UI_SET(bCreateWaiting, false);
	PickClass(portfolio::mmo::CHARACTER_CLASS_KNIGHT);
	UI_SET(bDemoSelected, false);
	UI_SET(DemoVisibility, Net.IsDemoAvailable() ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
}

void UMmoCharacterCreateViewModel::PickClass(portfolio::mmo::CharacterClass Class)
{
	UI_SET(bKnightSelected, Class == portfolio::mmo::CHARACTER_CLASS_KNIGHT);
	UI_SET(bMageSelected, Class == portfolio::mmo::CHARACTER_CLASS_MAGE);
	UI_SET(bArcherSelected, Class == portfolio::mmo::CHARACTER_CLASS_ARCHER);
	UI_SET_TEXT(Description, MmoText::Get(&Session(), Class == portfolio::mmo::CHARACTER_CLASS_ARCHER ? TEXT("class.desc.archer")
		: Class == portfolio::mmo::CHARACTER_CLASS_MAGE ? TEXT("class.desc.mage") : TEXT("class.desc.knight")));

	const MmoData::FGameData& Data = Session().Data();
	const auto TraitsOf = [&Data](uint32 Id)
	{
		uint32 Level = 1;
		while (Data.Level(Id, Level + 1)) { ++Level; }
		const portfolio::mmo::data::LevelsRow* Row = Data.Level(Id, Level);
		const portfolio::mmo::data::ClassesRow* Basic = Data.Class(Id);
		return Row && Basic ? TArray<float>{ static_cast<float>(Row->max_hp()), static_cast<float>(Row->attack()), static_cast<float>(Row->defense()), static_cast<float>(Basic->attack_range()) }
			: TArray<float>{ 0.f, 0.f, 0.f, 0.f };
	};
	Traits = TraitsOf(Class);
	TArray<float> Most = Traits;
	for (const uint32 Other : { portfolio::mmo::CHARACTER_CLASS_KNIGHT, portfolio::mmo::CHARACTER_CLASS_MAGE, portfolio::mmo::CHARACTER_CLASS_ARCHER })
	{
		const TArray<float> Theirs = TraitsOf(Other);
		for (int32 Index = 0; Index < Most.Num(); ++Index) { Most[Index] = FMath::Max(Most[Index], Theirs[Index]); }
	}
	for (int32 Index = 0; Index < Traits.Num(); ++Index) { Traits[Index] /= FMath::Max(Most[Index], 1.f); }
	const UMmoIcons* Icons = LoadObject<UMmoIcons>(nullptr, UMmoIcons::Path);
	SkillIcons.Reset();
	SkillNames.Reset();
	// 스킬의 번호는 직업 × 100 + 차례다(Skills 표).
	for (uint32 Id = Class * 100 + 1; const portfolio::mmo::data::SkillsRow* Row = Data.Skill(Id); ++Id)
	{
		SkillIcons.Add(Icons ? Icons->Load(EMmoIconKind::Skill, static_cast<int32>(Id)) : nullptr);
		SkillNames.Add(MmoText::Get(&Session(), Row->name_key()));
	}
	UI_SET(PickedClass, static_cast<int32>(Class));
	Ui().ViewModel<UMmoCharacterSelectViewModel>()->TryClass(Class);
}

void UMmoCharacterCreateViewModel::Close()
{
	Ui().ViewModel<UMmoCharacterSelectViewModel>()->TryClass(0);
}

void UMmoCharacterCreateViewModel::ToggleDemo()
{
	UI_SET(bDemoSelected, !bDemoSelected);
}

void UMmoCharacterCreateViewModel::Create(const FString& Name)
{
	UMmoSession& Net = Session();
	if (Net.Phase() != MmoWorld::ESessionPhase::Characters)
	{
		UI_SET_TEXT(Status, MmoText::Get(&Net, TEXT("connection.reconnecting")));
		return;
	}
	UI_SET(bCreateWaiting, true);
	UI_SET_TEXT(Status, MmoText::Get(&Net, TEXT("create.creating")));
	const auto Class = bArcherSelected ? portfolio::mmo::CHARACTER_CLASS_ARCHER
		: bMageSelected ? portfolio::mmo::CHARACTER_CLASS_MAGE : portfolio::mmo::CHARACTER_CLASS_KNIGHT;
	Net.CreateCharacter(Name, Class, bDemoSelected && Net.IsDemoAvailable());
}

void UMmoCharacterCreateViewModel::HandlePacket(const portfolio::mmo::Packet& Packet)
{
	if (Packet.body_case() == portfolio::mmo::Packet::kLoginResult)
	{
		// 끊긴 동안의 요청은 답이 오지 않는다. 다시 붙으면 다시 누를 수 있게 한다.
		UI_SET(bCreateWaiting, false);
		UI_SET_TEXT(Status, FText::GetEmpty());
		return;
	}
	if (!bCreateWaiting || Packet.body_case() != portfolio::mmo::Packet::kCreateCharacterResult)
	{
		return;
	}
	UI_SET(bCreateWaiting, false);
	const portfolio::mmo::CreateCharacterResultCode Result = Packet.create_character_result().result();
	if (Result == portfolio::mmo::CREATE_CHARACTER_RESULT_CODE_OK)
	{
		Ui().Close(MmoScreen::EScreen::CharacterCreate);
		return;
	}
	UI_SET_TEXT(Status, MmoText::Get(&Session(), UTF8_TO_TCHAR(MmoScreen::CreateCharacterResultKey(Result))));
}
