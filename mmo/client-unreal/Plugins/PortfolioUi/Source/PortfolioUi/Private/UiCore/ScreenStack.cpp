#include "UiCore/ScreenStack.h"

#include <algorithm>

namespace UiCore
{
	void FScreenStack::Open(FScreenId Screen)
	{
		Close(Screen);
		Order.push_back(Screen);
	}

	void FScreenStack::Close(FScreenId Screen)
	{
		Order.erase(std::remove(Order.begin(), Order.end(), Screen), Order.end());
	}

	bool FScreenStack::IsOpen(FScreenId Screen) const
	{
		return std::find(Order.begin(), Order.end(), Screen) != Order.end();
	}

	std::optional<FScreenId> FScreenStack::BackTarget() const
	{
		std::optional<FScreenId> Target;
		for (const FScreenId Screen : Order)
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

	EInputMode FScreenStack::InputMode() const
	{
		EInputMode Mode = EInputMode::Game;
		for (const FScreenId Screen : Order)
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
