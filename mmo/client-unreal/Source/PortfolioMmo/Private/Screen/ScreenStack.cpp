#include "Screen/ScreenStack.h"

#include <algorithm>

namespace MmoScreen
{
	const FScreenRule& RuleOf(EScreen Screen)
	{
		// EScreen의 차례와 같다.
		static const FScreenRule Rules[] = {
			{ ELayer::Window, false, EInputMode::Ui, EScope::Front }, // Login: 뒤로 가기로 닫으면 갈 곳이 없다.
			{ ELayer::Window, false, EInputMode::Ui, EScope::Front }, // CharacterSelect: 로그인 화면과 같다.
			{ ELayer::Popup, true, EInputMode::Ui, EScope::Front }, // CharacterCreate: 닫으면 캐릭터 선택으로 돌아간다.
			{ ELayer::Hud, false, EInputMode::Game, EScope::World }, // Hud
			{ ELayer::Window, true, EInputMode::Window, EScope::Window }, // Settings
			{ ELayer::Popup, true, EInputMode::Window, EScope::Window }, // Confirm
			{ ELayer::Popup, true, EInputMode::Window, EScope::Window }, // Quantity
			{ ELayer::Window, false, EInputMode::Window, EScope::World }, // Death: 부활로만 닫힌다.
			{ ELayer::Window, true, EInputMode::Window, EScope::Window }, // Character
			{ ELayer::Window, true, EInputMode::Window, EScope::Window }, // Inventory
			{ ELayer::Popup, true, EInputMode::Window, EScope::Window }, // ItemDetail
			{ ELayer::Window, true, EInputMode::Window, EScope::Window }, // Enchant
			{ ELayer::Window, true, EInputMode::Window, EScope::Window }, // Skills
			{ ELayer::Window, true, EInputMode::Window, EScope::Window }, // Shop
			{ ELayer::Window, true, EInputMode::Window, EScope::Window }, // Storage
			{ ELayer::Window, true, EInputMode::Window, EScope::Window }, // Map
			{ ELayer::Window, true, EInputMode::Window, EScope::Window }, // Party
			{ ELayer::Window, true, EInputMode::Window, EScope::Window }, // Craft
			{ ELayer::Window, true, EInputMode::Window, EScope::Window }, // Quest
			{ ELayer::Popup, true, EInputMode::Window, EScope::Window }, // Guide: 설정 창 위에 뜬다.
		};
		return Rules[static_cast<size_t>(Screen)];
	}

	void FScreenStack::Open(EScreen Screen)
	{
		Close(Screen);
		Order.push_back(Screen);
	}

	void FScreenStack::Close(EScreen Screen)
	{
		Order.erase(std::remove(Order.begin(), Order.end(), Screen), Order.end());
	}

	bool FScreenStack::IsOpen(EScreen Screen) const
	{
		return std::find(Order.begin(), Order.end(), Screen) != Order.end();
	}

	std::vector<EScreen> FScreenStack::ClosedBy(ELeave Leave) const
	{
		std::vector<EScreen> Closed;
		for (auto Screen = Order.rbegin(); Screen != Order.rend(); ++Screen)
		{
			const EScope Scope = RuleOf(*Screen).Scope;
			if (Leave == ELeave::Died ? Scope == EScope::Window : Leave == ELeave::LeftWorld ? Scope != EScope::Front : *Screen != EScreen::Login)
			{
				Closed.push_back(*Screen);
			}
		}
		return Closed;
	}

	std::optional<EScreen> FScreenStack::BackTarget() const
	{
		std::optional<EScreen> Target;
		for (const EScreen Screen : Order)
		{
			const FScreenRule& Rule = RuleOf(Screen);
			// 같은 층이면 나중에 연 것이, 다른 층이면 위 층이 이긴다.
			if (Rule.bBackCloses && (!Target || Rule.Layer >= RuleOf(*Target).Layer))
			{
				Target = Screen;
			}
		}
		return Target;
	}

	FScreenStack::EBack FScreenStack::Back(bool bHasTarget) const
	{
		if (BackTarget())
		{
			return EBack::Close;
		}
		if (!IsOpen(EScreen::Hud))
		{
			return EBack::None;
		}
		return bHasTarget ? EBack::ReleaseTarget : EBack::OpenSettings;
	}

	EInputMode FScreenStack::InputMode() const
	{
		EInputMode Mode = EInputMode::Game;
		for (const EScreen Screen : Order)
		{
			const EInputMode Wanted = RuleOf(Screen).Mode;
			if (Wanted == EInputMode::Ui)
			{
				return EInputMode::Ui;
			}
			if (Wanted == EInputMode::Window)
			{
				Mode = EInputMode::Window;
			}
		}
		return Mode;
	}
}
