#include "UI/ViewModels/MmoFrontViewModels.h"

#include "Game/MmoDev.h"
#include "Game/MmoGameUserSettings.h"
#include "Misc/CommandLine.h"
#include "Net/MmoConnection.h"
#include "Net/MmoSession.h"
#include "Net/MmoSettings.h"
#include "Screen/MenuViews.h"
#include "UI/MmoText.h"
#include "UI/MmoUiManager.h"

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
		MMO_SET_TEXT(LoginId, FText::FromString(UMmoGameUserSettings::Get().LastLoginId));
	}
}

void UMmoLoginViewModel::LogIn(const FString& Id)
{
	UMmoSession& Net = Session();
	bExplained = false;
	MMO_SET_TEXT(LoginId, FText::FromString(Id));
	UE_MVVM_SET_PROPERTY_VALUE(bLogInWaiting, true);
	MMO_SET_TEXT(Status, MmoText::Get(&Net, TEXT("login.connecting")));
	Ui().BeginLoading(MmoScreen::EScreen::CharacterSelect, TEXT("login.connecting"));
	Net.LogIn(Id);
}

void UMmoLoginViewModel::HandleConnected()
{
	MMO_SET_TEXT(Status, MmoText::Get(&Session(), TEXT("login.loggingIn")));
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
			MMO_SET_TEXT(Status, MmoText::Format(&Net, TEXT("login.loggedIn"), { Net.LoginId() }));
			return;
		}
		// 버전(패킷)이나 데이터(테이블, 맵)가 서버와 다르면 다시 붙어도 같으므로 새 빌드를 받는 곳을 보인다(다른 까닭의 글에는 넣을 자리가 없다).
		MMO_SET_TEXT(Status, MmoText::Format(&Net, UTF8_TO_TCHAR(MmoScreen::LoginResultKey(Result)), { GetDefault<UMmoSettings>()->ReleasesUrl }));
		// 서버가 이어서 연결을 끊으므로 끊김 메시지로 덮지 않는다.
		bExplained = true;
	}
	else if (Packet.body_case() == portfolio::mmo::Packet::kKicked)
	{
		const portfolio::mmo::KickReason Reason = Packet.kicked().reason();
		UE_LOG(LogMmoNet, Display, TEXT("Kicked %s"), UTF8_TO_TCHAR(portfolio::mmo::KickReason_Name(Reason).c_str()));
		MMO_SET_TEXT(Status, MmoText::Get(&Net, UTF8_TO_TCHAR(MmoScreen::KickKey(Reason))));
		bExplained = true;
	}
}

void UMmoLoginViewModel::HandleClosed(const FString& Reason)
{
	if (Reason == UMmoSession::LoggedOutReason)
	{
		MMO_SET_TEXT(Status, MmoText::Get(&Session(), TEXT("login.loggedOut")));
	}
	else if (!bExplained)
	{
		MMO_SET_TEXT(Status, MmoText::Get(&Session(), TEXT("common.disconnected")));
	}
	UE_MVVM_SET_PROPERTY_VALUE(bLogInWaiting, false);
}

void UMmoCharacterSlotViewModel::Set(const FText& InTitle, const FText& InDetail, bool bInAllowed, bool bInSelected)
{
	MMO_SET_TEXT(Title, InTitle);
	MMO_SET_TEXT(Detail, InDetail);
	UE_MVVM_SET_PROPERTY_VALUE(bAllowed, bInAllowed);
	UE_MVVM_SET_PROPERTY_VALUE(bSelected, bInSelected);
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
	MMO_SET_TEXT(Status, FText::GetEmpty());
	Selected = Session().Characters().characters_size() > 0 ? 0 : INDEX_NONE;
	Show();
	EnterFromCommandLine();
}

void UMmoCharacterSelectViewModel::Select(int32 Index)
{
	Selected = Index;
	Show();
}

void UMmoCharacterSelectViewModel::Enter()
{
	UMmoSession& Net = Session();
	if (bEntering || Selected == INDEX_NONE || Selected >= Net.Characters().characters_size())
	{
		return;
	}
	bEntering = true;
	Ui().BeginLoading(MmoScreen::EScreen::Hud, TEXT("select.entering"));
	MMO_SET_TEXT(Status, MmoText::Get(&Net, TEXT("select.entering")));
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
		MMO_SET_TEXT(Status, MmoText::Get(&Session(), UTF8_TO_TCHAR(MmoScreen::EnterWorldResultKey(Packet.enter_world_result().result()))));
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
				!bEntering, Index == Selected);
		}
		else
		{
			Slots[Index]->Set(MmoText::Get(&Net, TEXT("select.emptySlot")), FText::GetEmpty(), false, Index == Selected);
		}
	}
	UE_MVVM_SET_PROPERTY_VALUE(bEnterAllowed, Selected != INDEX_NONE && !bEntering);
	UE_MVVM_SET_PROPERTY_VALUE(bCreateAllowed, List.characters_size() < portfolio::mmo::CONSTANT_MAX_CHARACTERS && !bEntering);
	const bool bPicked = Selected != INDEX_NONE && Selected < List.characters_size();
	UE_MVVM_SET_PROPERTY_VALUE(PreviewClass, bPicked ? static_cast<int32>(List.characters(Selected).character_class()) : 0);
	UE_MVVM_SET_PROPERTY_VALUE(PreviewWeapon, bPicked ? static_cast<int32>(List.characters(Selected).weapon_item_id()) : 0);
}

void UMmoCharacterCreateViewModel::Start()
{
	Session().OnPacket.AddUObject(this, &UMmoCharacterCreateViewModel::HandlePacket);
}

void UMmoCharacterCreateViewModel::Open()
{
	UMmoSession& Net = Session();
	MMO_SET_TEXT(NameHint, MmoText::Get(&Net, TEXT("create.nameHint")));
	MMO_SET_TEXT(Status, FText::GetEmpty());
	UE_MVVM_SET_PROPERTY_VALUE(bCreateWaiting, false);
	PickClass(portfolio::mmo::CHARACTER_CLASS_KNIGHT);
	UE_MVVM_SET_PROPERTY_VALUE(bDemoSelected, false);
	UE_MVVM_SET_PROPERTY_VALUE(DemoVisibility, Net.IsDemoAvailable() ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
}

void UMmoCharacterCreateViewModel::PickClass(portfolio::mmo::CharacterClass Class)
{
	UE_MVVM_SET_PROPERTY_VALUE(bKnightSelected, Class == portfolio::mmo::CHARACTER_CLASS_KNIGHT);
	UE_MVVM_SET_PROPERTY_VALUE(bMageSelected, Class == portfolio::mmo::CHARACTER_CLASS_MAGE);
	UE_MVVM_SET_PROPERTY_VALUE(bArcherSelected, Class == portfolio::mmo::CHARACTER_CLASS_ARCHER);
}

void UMmoCharacterCreateViewModel::ToggleDemo()
{
	UE_MVVM_SET_PROPERTY_VALUE(bDemoSelected, !bDemoSelected);
}

void UMmoCharacterCreateViewModel::Create(const FString& Name)
{
	UMmoSession& Net = Session();
	UE_MVVM_SET_PROPERTY_VALUE(bCreateWaiting, true);
	MMO_SET_TEXT(Status, MmoText::Get(&Net, TEXT("create.creating")));
	const auto Class = bArcherSelected ? portfolio::mmo::CHARACTER_CLASS_ARCHER
		: bMageSelected ? portfolio::mmo::CHARACTER_CLASS_MAGE : portfolio::mmo::CHARACTER_CLASS_KNIGHT;
	Net.CreateCharacter(Name, Class, bDemoSelected && Net.IsDemoAvailable());
}

void UMmoCharacterCreateViewModel::HandlePacket(const portfolio::mmo::Packet& Packet)
{
	if (!bCreateWaiting || Packet.body_case() != portfolio::mmo::Packet::kCreateCharacterResult)
	{
		return;
	}
	UE_MVVM_SET_PROPERTY_VALUE(bCreateWaiting, false);
	const portfolio::mmo::CreateCharacterResultCode Result = Packet.create_character_result().result();
	if (Result == portfolio::mmo::CREATE_CHARACTER_RESULT_CODE_OK)
	{
		Ui().Close(MmoScreen::EScreen::CharacterCreate);
		return;
	}
	MMO_SET_TEXT(Status, MmoText::Get(&Session(), UTF8_TO_TCHAR(MmoScreen::CreateCharacterResultKey(Result))));
}
