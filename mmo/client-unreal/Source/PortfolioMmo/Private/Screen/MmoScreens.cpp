#include "Screen/MmoScreens.h"

namespace MmoScreen
{
	const UiCore::FScreenRule& RuleOf(UiCore::FScreenId Screen)
	{
		return Screens[Screen.Value].Rule;
	}

	std::vector<EScreen> ClosedBy(const UiCore::FScreenStack& Stack, ELeave Leave)
	{
		std::vector<EScreen> Closed;
		const std::vector<UiCore::FScreenId>& Order = Stack.Opened();
		for (auto Opened = Order.rbegin(); Opened != Order.rend(); ++Opened)
		{
			const EScreen Screen = Opened->As<EScreen>();
			const EScope Scope = ScreenOf(Screen).Scope;
			if (Leave == ELeave::Died ? Scope == EScope::Window : Leave == ELeave::LeftWorld ? Scope != EScope::Front : Screen != EScreen::Login)
			{
				Closed.push_back(Screen);
			}
		}
		return Closed;
	}

	EBack BackOf(const UiCore::FScreenStack& Stack, bool bHasTarget)
	{
		if (Stack.BackTarget())
		{
			return EBack::Close;
		}
		if (!Stack.IsOpen(EScreen::Hud))
		{
			return EBack::None;
		}
		return bHasTarget ? EBack::ReleaseTarget : EBack::OpenSettings;
	}
}
