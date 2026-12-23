// UiCore/의 화면 스택을 이 게임의 화면 표 없이(시험용 화면 넷으로) 확인한다: 프레임워크가 게임의 화면을 몰라도 도는지 본다. run.mjs가 빌드하고 실행한다.
#include <cstdio>

#include "UiCore/ScreenStack.h"

namespace
{
	int Failures = 0;

	void Expect(bool bCondition, const char* What)
	{
		if (!bCondition)
		{
			std::printf("FAIL: %s\n", What);
			++Failures;
		}
	}

	using UiCore::EInputMode;
	using UiCore::ELayer;

	enum class ETestScreen : uint8_t { Title, Play, Menu, Ask };

	const UiCore::FScreenRule& TestRule(UiCore::FScreenId Screen)
	{
		static const UiCore::FScreenRule Rules[] = {
			{ ELayer::Window, false, EInputMode::Ui, "/Test/Title" },
			{ ELayer::Hud, false, EInputMode::Game, "/Test/Play" },
			{ ELayer::Window, true, EInputMode::Window, "/Test/Menu" },
			{ ELayer::Popup, true, EInputMode::Window, "/Test/Ask" },
		};
		return Rules[Screen.Value];
	}
}

int main()
{
	UiCore::FScreenStack Stack(&TestRule);
	Expect(Stack.InputMode() == EInputMode::Game && !Stack.BackTarget(), "an empty stack leaves input to the game and has nothing to close");
	Stack.Open(ETestScreen::Title);
	Expect(Stack.InputMode() == EInputMode::Ui && !Stack.BackTarget(), "a screen that back does not close is never the back target");
	Stack.Close(ETestScreen::Title);
	Stack.Open(ETestScreen::Play);
	Stack.Open(ETestScreen::Ask);
	Stack.Open(ETestScreen::Menu);
	Expect(Stack.InputMode() == EInputMode::Window, "an open window shares input with the game");
	Expect(Stack.BackTarget() == ETestScreen::Ask, "the popup layer wins over a window opened later");
	Stack.Close(ETestScreen::Ask);
	Expect(Stack.BackTarget() == ETestScreen::Menu && Stack.IsOpen(ETestScreen::Play), "then the window is the back target");
	Stack.Open(ETestScreen::Play);
	Expect(Stack.Opened().back() == ETestScreen::Play && Stack.Opened().size() == 2, "opening an open screen moves it to the top without duplicating it");
	Expect(Stack.RuleOf(ETestScreen::Menu).Asset == TestRule(ETestScreen::Menu).Asset && UiCore::FScreenId(ETestScreen::Ask).As<ETestScreen>() == ETestScreen::Ask, "rules and ids come back as the game gave them");
	if (Failures == 0)
	{
		std::printf("UiCore tests passed\n");
	}
	return Failures == 0 ? 0 : 1;
}
