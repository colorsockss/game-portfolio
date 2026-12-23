#pragma once
// 이 게임의 화면 표. UE 타입 없이 표준 C++만 쓴다(World/와 같다). 화면을 더할 때는 EScreen의 항목과 Screens의 한 줄을 쓴다:
// 층, 뒤로 가기, 입력, 위젯 에셋, 있는 곳이 그 한 줄로 정해지고, 화면 관리자와 위젯 생성기가 이 표를 읽는다.
// 열린 화면을 다루는 규칙(FScreenStack)은 게임을 모르는 UiCore에 있고, 이 게임에서만 맞는 판단(한꺼번에 닫기, 닫을 창이 없을 때의 뒤로 가기)은 여기 있다.

#include <cstddef>
#include <iterator>

#include "UiCore/ScreenStack.h"

namespace MmoScreen
{
	/** 스택에 오르는 화면. 알림과 이름표는 스택 밖의 층이다. */
	enum class EScreen : uint8_t
	{
		Login,
		CharacterSelect,
		CharacterCreate,
		Hud,
		Settings,
		Confirm,
		Quantity,
		/** 사망 화면(부활 버튼). 뒤로 가기로 닫히지 않고 손 조작을 막는다. */
		Death,
		/** 캐릭터 창(31). */
		Character,
		/** 인벤토리 창(32). */
		Inventory,
		/** 아이템 상세 창(32). */
		ItemDetail,
		/** 강화 창(35). */
		Enchant,
		/** 스킬 창(36). */
		Skills,
		/** 상점 창(37). */
		Shop,
		/** 창고 창(75). */
		Storage,
		/** 전체 지도(76). */
		Map,
		/** 파티 창(42). */
		Party,
		/** 제작 창(48). */
		Craft,
		/** 퀘스트 창(50). */
		Quest,
		/** 조작 안내(94). */
		Guide,
	};

	/** 화면이 있는 곳. 열린 화면을 한꺼번에 닫을 때(ELeave) 무엇이 닫히는지를 정한다. */
	enum class EScope : uint8_t
	{
		/** 월드 밖의 앞 화면(로그인, 캐릭터 선택과 만들기). */
		Front,
		/** 월드에 있는 동안 떠 있는 화면(HUD, 사망 화면). */
		World,
		/** 월드 안에서 열고 닫는 창과 팝업. 내가 죽으면 닫힌다. */
		Window,
	};

	/** 열린 화면을 한꺼번에 닫는 때. */
	enum class ELeave : uint8_t
	{
		/** 내가 죽었다: 창과 팝업을 닫는다(HUD는 남고 사망 화면이 뜬다). */
		Died,
		/** 캐릭터 선택으로 간다: 월드의 화면을 모두 닫는다. */
		LeftWorld,
		/** 끊겼거나 로그아웃했다: 로그인 말고 모두 닫는다. */
		Disconnected,
	};

	/** 화면 하나의 등록. */
	struct FScreen
	{
		EScreen Screen;
		UiCore::FScreenRule Rule;
		EScope Scope;
	};

	/** 화면마다 정해진 층, 뒤로 가기, 입력, 위젯 에셋, 있는 곳. EScreen의 차례로 적는다(아래에서 컴파일 때 확인). */
	inline constexpr FScreen Screens[] = {
		{ EScreen::Login, { UiCore::ELayer::Window, false, UiCore::EInputMode::Ui, "/Game/UI/WBP_Login" }, EScope::Front }, // 뒤로 가기로 닫으면 갈 곳이 없다.
		{ EScreen::CharacterSelect, { UiCore::ELayer::Window, false, UiCore::EInputMode::Ui, "/Game/UI/WBP_CharacterSelect" }, EScope::Front }, // 로그인 화면과 같다.
		{ EScreen::CharacterCreate, { UiCore::ELayer::Popup, true, UiCore::EInputMode::Ui, "/Game/UI/WBP_CharacterCreate" }, EScope::Front }, // 닫으면 캐릭터 선택으로 돌아간다.
		{ EScreen::Hud, { UiCore::ELayer::Hud, false, UiCore::EInputMode::Game, "/Game/UI/WBP_Hud" }, EScope::World },
		{ EScreen::Settings, { UiCore::ELayer::Window, true, UiCore::EInputMode::Window, "/Game/UI/WBP_Settings" }, EScope::Window },
		{ EScreen::Confirm, { UiCore::ELayer::Popup, true, UiCore::EInputMode::Window, "/Game/UI/WBP_Confirm" }, EScope::Window },
		{ EScreen::Quantity, { UiCore::ELayer::Popup, true, UiCore::EInputMode::Window, "/Game/UI/WBP_Quantity" }, EScope::Window },
		{ EScreen::Death, { UiCore::ELayer::Window, false, UiCore::EInputMode::Window, "/Game/UI/WBP_Death" }, EScope::World }, // 부활로만 닫힌다.
		{ EScreen::Character, { UiCore::ELayer::Window, true, UiCore::EInputMode::Window, "/Game/UI/WBP_Character" }, EScope::Window },
		{ EScreen::Inventory, { UiCore::ELayer::Window, true, UiCore::EInputMode::Window, "/Game/UI/WBP_Inventory" }, EScope::Window },
		{ EScreen::ItemDetail, { UiCore::ELayer::Popup, true, UiCore::EInputMode::Window, "/Game/UI/WBP_ItemDetail" }, EScope::Window },
		{ EScreen::Enchant, { UiCore::ELayer::Window, true, UiCore::EInputMode::Window, "/Game/UI/WBP_Enchant" }, EScope::Window },
		{ EScreen::Skills, { UiCore::ELayer::Window, true, UiCore::EInputMode::Window, "/Game/UI/WBP_Skills" }, EScope::Window },
		{ EScreen::Shop, { UiCore::ELayer::Window, true, UiCore::EInputMode::Window, "/Game/UI/WBP_Shop" }, EScope::Window },
		{ EScreen::Storage, { UiCore::ELayer::Window, true, UiCore::EInputMode::Window, "/Game/UI/WBP_Storage" }, EScope::Window },
		{ EScreen::Map, { UiCore::ELayer::Window, true, UiCore::EInputMode::Window, "/Game/UI/WBP_Map" }, EScope::Window },
		{ EScreen::Party, { UiCore::ELayer::Window, true, UiCore::EInputMode::Window, "/Game/UI/WBP_Party" }, EScope::Window },
		{ EScreen::Craft, { UiCore::ELayer::Window, true, UiCore::EInputMode::Window, "/Game/UI/WBP_Craft" }, EScope::Window },
		{ EScreen::Quest, { UiCore::ELayer::Window, true, UiCore::EInputMode::Window, "/Game/UI/WBP_Quest" }, EScope::Window },
		{ EScreen::Guide, { UiCore::ELayer::Popup, true, UiCore::EInputMode::Window, "/Game/UI/WBP_Guide" }, EScope::Window }, // 설정 창 위에 뜬다.
	};

	constexpr bool ScreensInEnumOrder()
	{
		for (size_t Index = 0; Index < std::size(Screens); ++Index)
		{
			if (static_cast<size_t>(Screens[Index].Screen) != Index)
			{
				return false;
			}
		}
		return true;
	}
	static_assert(std::size(Screens) == static_cast<size_t>(EScreen::Guide) + 1 && ScreensInEnumOrder(), "Screens must list every EScreen in enum order");

	inline const FScreen& ScreenOf(EScreen Screen) { return Screens[static_cast<size_t>(Screen)]; }

	/** 화면의 규칙(FScreenStack과 화면 관리자에 주는 함수). */
	const UiCore::FScreenRule& RuleOf(UiCore::FScreenId Screen);

	/** 그때 닫을 화면: 열려 있는 것만, 나중에 연 것부터. 닫는 목록은 여기 한 곳이다. */
	std::vector<EScreen> ClosedBy(const UiCore::FScreenStack& Stack, ELeave Leave);

	/** 뒤로 가기(Esc, Android의 뒤로 버튼)가 할 일. */
	enum class EBack : uint8_t
	{
		/** 스택의 BackTarget을 닫는다. */
		Close,
		/** 내 대상을 푼다. */
		ReleaseTarget,
		/** 설정 창을 연다. */
		OpenSettings,
		/** 아무것도 하지 않는다(로그인, 캐릭터 선택). */
		None,
	};

	/** 열린 창이 있으면 맨 위 창을 닫고, 없으면(HUD에서) 대상을 풀고, 대상도 없으면 설정 창을 연다. */
	EBack BackOf(const UiCore::FScreenStack& Stack, bool bHasTarget);
}
