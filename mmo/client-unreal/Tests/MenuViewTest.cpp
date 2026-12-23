// Screen/MenuViews(앞 화면과 설정의 규칙)와 UiCore/PopupQueue(확인 창의 대기열)를 UE 없이 컴파일해 확인한다. run.mjs가 빌드하고 실행한다.
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "Screen/MenuViews.h"
#include "UiCore/PopupQueue.h"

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

	bool Same(const char* Left, const char* Right)
	{
		return std::strcmp(Left, Right) == 0;
	}
}

int main()
{
	using namespace MmoScreen;

	// 확인 창의 대기열: 떠 있는 물음을 뒤에 온 것이 덮지 않는다.
	{
		UiCore::FPopupQueue Queue;
		Expect(Queue.Front() == 0, "an empty queue shows nothing");
		const int Drop = Queue.Push();
		const int Invite = Queue.Push();
		Expect(Drop != 0 && Invite != Drop, "each question gets its own number");
		Expect(Queue.Front() == Drop, "a later question does not replace the one on screen");
		Queue.Pop();
		Expect(Queue.Front() == Invite, "the next question shows after the first is answered");
		Queue.Pop();
		Expect(Queue.Front() == 0, "the queue is empty after every answer");
		Queue.Pop();
		Expect(Queue.Front() == 0, "popping an empty queue does nothing");
	}
	{
		// 뒤에 선 초대가 만료되면 그것만 빠지고, 앞에 선 것이 만료되면 다음이 보인다.
		UiCore::FPopupQueue Queue;
		const int Guide = Queue.Push();
		const int Invite = Queue.Push();
		const int Quit = Queue.Push();
		Queue.Remove(Invite);
		Expect(Queue.Front() == Guide, "removing a waiting question keeps the one on screen");
		Queue.Pop();
		Expect(Queue.Front() == Quit, "the removed question never shows");
		Queue.Remove(Quit);
		Expect(Queue.Front() == 0, "removing the question on screen leaves nothing");
		Queue.Remove(Invite);
		Expect(Queue.Front() == 0, "removing an unknown number does nothing");
		const int Next = Queue.Push();
		Expect(Next != Guide && Next != Invite && Next != Quit, "numbers are not reused");
		Queue.Clear();
		Expect(Queue.Front() == 0, "clearing drops every question");
	}

	// 캐릭터 목록이 다시 왔을 때 고를 칸.
	Expect(SelectAfterList(3, 2, 0) == 2, "a longer list selects the new character at the end");
	Expect(SelectAfterList(2, 2, 1) == 1, "the same list keeps the selection");
	Expect(SelectAfterList(1, 2, 1) == 0, "a shorter list pulls the selection inside");
	Expect(SelectAfterList(0, 1, 0) == -1, "an empty list selects nothing");
	Expect(SelectAfterList(1, 0, -1) == 0, "the first character is selected when it appears");

	// 설정의 값 돌리기.
	Expect(StepOption(0, 3, 1) == 1 && StepOption(2, 3, 1) == 0 && StepOption(0, 3, -1) == 2, "an option steps both ways and wraps");
	Expect(StepResolution(100, -1) == 95 && StepResolution(85, 1) == 90 && StepResolution(100, 1) == 50 && StepResolution(50, -1) == 100, "the resolution steps by 5 between 50 and 100");
	Expect(StepResolution(87, -1) == 80 && StepResolution(0, 1) == 55, "a resolution outside the steps starts from the one below");
	Expect(StepFrameCap(30, true, 1) == 60 && StepFrameCap(60, true, 1) == 0 && StepFrameCap(0, true, 1) == 30, "the frame cap steps 30, 60, unlimited on PC");
	Expect(StepFrameCap(30, true, -1) == 0 && StepFrameCap(60, true, -1) == 30, "the frame cap steps back");
	Expect(StepFrameCap(60, false, 1) == 30 && StepFrameCap(30, false, -1) == 60, "phones have no unlimited frame rate");

	// 거절된 까닭의 키.
	Expect(Same(LoginResultKey(portfolio::mmo::LOGIN_RESULT_CODE_OK), ""), "a successful login has no reason");
	Expect(Same(LoginResultKey(portfolio::mmo::LOGIN_RESULT_CODE_DATA_MISMATCH), "login.dataMismatch"), "a data mismatch has its own text");
	Expect(Same(LoginResultKey(static_cast<portfolio::mmo::LoginResultCode>(999)), "login.failed"), "an unknown login result is a general failure");
	Expect(Same(KickKey(portfolio::mmo::KICK_REASON_DUPLICATE_LOGIN), "kick.duplicateLogin"), "a duplicate login has its own text");
	Expect(Same(KickKey(static_cast<portfolio::mmo::KickReason>(999)), "kick.other"), "an unknown kick reason is a general one");
	Expect(Same(CreateCharacterResultKey(portfolio::mmo::CREATE_CHARACTER_RESULT_CODE_NAME_TAKEN), "create.nameTaken"), "a taken name has its own text");
	Expect(Same(CreateCharacterResultKey(portfolio::mmo::CREATE_CHARACTER_RESULT_CODE_OK), ""), "a created character has no reason");
	Expect(Same(EnterWorldResultKey(portfolio::mmo::ENTER_WORLD_RESULT_CODE_OTHER_CHARACTER_IN_WORLD), "select.otherInWorld"), "another character in the world has its own text");
	Expect(Same(EnterWorldResultKey(static_cast<portfolio::mmo::EnterWorldResultCode>(999)), "select.enterFailed"), "an unknown enter result is a general failure");

	if (Failures == 0)
	{
		std::printf("Menu view tests passed\n");
	}
	return Failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
