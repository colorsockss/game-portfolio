// 세션의 단계(World/SessionFlow, 117)와 손 조작의 표(World/Control)를 UE 없이 본다. run.mjs가 빌드하고 실행한다.
#include <cstdio>
#include <cstdlib>

#include "World/Control.h"
#include "World/SessionFlow.h"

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

	using MmoWorld::ESessionPhase;
	using MmoWorld::FSessionFlow;

	portfolio::mmo::Packet Login(bool bOk)
	{
		portfolio::mmo::Packet Packet;
		Packet.mutable_login_result()->set_result(bOk ? portfolio::mmo::LOGIN_RESULT_CODE_OK : portfolio::mmo::LOGIN_RESULT_CODE_DATA_MISMATCH);
		return Packet;
	}

	portfolio::mmo::Packet Entered(bool bOk)
	{
		portfolio::mmo::Packet Packet;
		Packet.mutable_enter_world_result()->set_result(bOk ? portfolio::mmo::ENTER_WORLD_RESULT_CODE_OK : portfolio::mmo::ENTER_WORLD_RESULT_CODE_NO_SUCH_CHARACTER);
		return Packet;
	}

	portfolio::mmo::Packet Kicked(portfolio::mmo::KickReason Reason)
	{
		portfolio::mmo::Packet Packet;
		Packet.mutable_kicked()->set_reason(Reason);
		return Packet;
	}

	/** 월드에 들어가 있는 세션(캐릭터 42). */
	FSessionFlow InWorld()
	{
		FSessionFlow Flow;
		Flow.LogIn();
		Flow.Connected();
		Flow.Received(Login(true));
		Flow.EnterWorld(42);
		Flow.Received(Entered(true));
		return Flow;
	}

	void LoginWalksThroughThePhases()
	{
		FSessionFlow Flow;
		Expect(Flow.Phase() == ESessionPhase::Offline && !Flow.EnterWorld(1), "it starts offline and cannot enter");
		Flow.LogIn();
		Expect(Flow.Phase() == ESessionPhase::Connecting, "LogIn connects");
		Flow.Connected();
		Expect(Flow.Phase() == ESessionPhase::LoggingIn, "connected waits for the login result");
		Flow.Received(Login(true));
		Expect(Flow.Phase() == ESessionPhase::Characters && !Flow.LeaveWorld(), "an accepted login stands at the character list");
		Expect(Flow.EnterWorld(42) && Flow.Phase() == ESessionPhase::Entering && !Flow.EnterWorld(42), "EnterWorld is sent once from the character list");
		Flow.Received(Entered(false));
		Expect(Flow.Phase() == ESessionPhase::Characters, "a rejected EnterWorld returns to the character list");
		Flow.EnterWorld(42);
		const FSessionFlow::FReceived Step = Flow.Received(Entered(true));
		Expect(Flow.Phase() == ESessionPhase::InWorld && !Step.ResetChat && !Step.bReconnected && Step.Reenter == 0, "an accepted EnterWorld is in the world with nothing else to do");
		Expect(Flow.LeaveWorld() && Flow.Phase() == ESessionPhase::Characters, "LeaveWorld is sent from the world and returns to the character list");
	}

	void DropsBeforeLoginDoNotReconnect()
	{
		FSessionFlow Unreachable;
		Unreachable.LogIn();
		Expect(!Unreachable.Closed(false, 0).RetrySeconds && Unreachable.Phase() == ESessionPhase::Offline, "a server that cannot be reached fails at once");

		FSessionFlow Rejected;
		Rejected.LogIn();
		Rejected.Connected();
		Rejected.Received(Login(false));
		Expect(Rejected.Phase() == ESessionPhase::LoggingIn && !Rejected.Closed(false, 0).RetrySeconds && Rejected.Phase() == ESessionPhase::Offline, "a rejected login goes offline when the server closes");

		FSessionFlow Waiting;
		Waiting.LogIn();
		Waiting.Connected();
		Expect(!Waiting.Closed(false, 0).RetrySeconds, "a drop while waiting for the login result does not reconnect");
	}

	void LogoutIsNotADrop()
	{
		FSessionFlow Flow = InWorld();
		Expect(!Flow.LogOut(false) && Flow.Phase() == ESessionPhase::InWorld, "without a connection the session closes itself");
		Expect(Flow.LogOut(true) && Flow.Phase() == ESessionPhase::LoggingOut, "Logout is sent from the world");
		const FSessionFlow::FClosed Closed = Flow.Closed(false, 0);
		Expect(Closed.bLoggedOut && !Closed.RetrySeconds && Flow.Phase() == ESessionPhase::Offline, "the server closing after Logout is a logout, not a drop");

		FSessionFlow AtList;
		AtList.LogIn();
		AtList.Connected();
		AtList.Received(Login(true));
		Expect(!AtList.LogOut(true), "at the character list the session just closes");
		Expect(AtList.Closed(true, 0).bLoggedOut && AtList.Phase() == ESessionPhase::Offline, "closing it myself is a logout");
	}

	void ADropInTheWorldReenters()
	{
		FSessionFlow Flow = InWorld();
		const FSessionFlow::FClosed Lost = Flow.Closed(false, 100);
		Expect(Lost.RetrySeconds && !Lost.bLoggedOut && Flow.Phase() == ESessionPhase::Reconnecting, "a drop in the world reconnects");
		Expect(!Flow.EnterWorld(7) && !Flow.LogOut(true), "no EnterWorld or Logout is sent while reconnecting");
		Expect(Flow.Closed(false, 101).RetrySeconds && Flow.Phase() == ESessionPhase::Reconnecting, "a failed attempt keeps reconnecting");
		Flow.Connected();
		Expect(Flow.Phase() == ESessionPhase::Reconnecting, "connecting again is still reconnecting");
		const FSessionFlow::FReceived LoggedIn = Flow.Received(Login(true));
		Expect(LoggedIn.Reenter == 42 && !LoggedIn.bReconnected && Flow.Phase() == ESessionPhase::Reconnecting, "after the login it re-enters its character and world requests still wait");
		const FSessionFlow::FReceived Back = Flow.Received(Entered(true));
		Expect(Back.ResetChat && !*Back.ResetChat && Back.bReconnected && !Back.bGaveUp && Flow.Phase() == ESessionPhase::InWorld, "re-entering replaces the world, keeps the chat and is in the world again");

		FSessionFlow Refused = InWorld();
		Refused.Closed(false, 0);
		Refused.Received(Login(true));
		const FSessionFlow::FReceived Step = Refused.Received(Entered(false));
		Expect(Step.bGaveUp && Step.ResetChat && *Step.ResetChat && !Step.bReconnected && Refused.Phase() == ESessionPhase::Offline, "a refused re-entry gives up and clears everything");

		FSessionFlow Quit = InWorld();
		Quit.Closed(false, 0);
		const FSessionFlow::FClosed Mine = Quit.Closed(true, 1);
		Expect(Mine.bLoggedOut && !Mine.RetrySeconds && Quit.Phase() == ESessionPhase::Offline, "logging out while reconnecting stops reconnecting");

		FSessionFlow Kick = InWorld();
		Kick.Received(Kicked(portfolio::mmo::KICK_REASON_DUPLICATE_LOGIN));
		Expect(!Kick.Closed(false, 0).RetrySeconds && Kick.Phase() == ESessionPhase::Offline, "a duplicate login does not reconnect");

		FSessionFlow Late = InWorld();
		Late.Closed(false, 0);
		Expect(!Late.Closed(false, 121).RetrySeconds && Late.Phase() == ESessionPhase::Offline, "two minutes without success gives up");
	}

	void ADropAtTheCharacterListStopsThere()
	{
		FSessionFlow Flow;
		Flow.LogIn();
		Flow.Connected();
		Flow.Received(Login(true));
		Expect(Flow.Closed(false, 0).RetrySeconds && Flow.Phase() == ESessionPhase::Reconnecting, "a drop at the character list reconnects");
		const FSessionFlow::FReceived Step = Flow.Received(Login(true));
		Expect(Step.Reenter == 0 && Step.bReconnected && Flow.Phase() == ESessionPhase::Characters, "it stops at the character list");

		// 다시 붙는 중에 캐릭터 선택으로 나가면 LeaveWorld는 보내지 않고, 다시 붙은 뒤 캐릭터 선택에 선다.
		FSessionFlow Left = InWorld();
		Left.Closed(false, 0);
		Expect(!Left.LeaveWorld() && Left.Phase() == ESessionPhase::Reconnecting, "leaving while reconnecting sends nothing");
		const FSessionFlow::FReceived Back = Left.Received(Login(true));
		Expect(Back.Reenter == 0 && Back.bReconnected && Left.Phase() == ESessionPhase::Characters, "and it comes back at the character list");

		// 다시 들어가는 답을 기다리는 사이에 나가면, 답이 온 월드에서 바로 나온다.
		FSessionFlow Late = InWorld();
		Late.Closed(false, 0);
		Expect(Late.Received(Login(true)).Reenter != 0 && !Late.LeaveWorld(), "leaving while re-entering sends nothing yet");
		const FSessionFlow::FReceived Again = Late.Received(Entered(true));
		Expect(Again.bLeave && Again.bReconnected && Late.Phase() == ESessionPhase::Characters, "and it leaves the world it re-entered");
	}

	void ControlsFollowOneTable()
	{
		using MmoWorld::EControl;
		using MmoWorld::MayControl;
		const EControl All[] = { EControl::Move, EControl::WalkTo, EControl::Path, EControl::Target, EControl::Attack, EControl::Interact, EControl::Quickslot, EControl::AutoHunt };
		for (const EControl Control : All)
		{
			Expect(MayControl(Control, { true, false, false, false }), "everything is allowed in the world");
			Expect(!MayControl(Control, { false, false, false, false }), "nothing is allowed outside the world or while reconnecting");
		}
		const MmoWorld::FControlState Dead{ true, true, false, false };
		Expect(!MayControl(EControl::Move, Dead) && !MayControl(EControl::Attack, Dead) && !MayControl(EControl::AutoHunt, Dead) && MayControl(EControl::Quickslot, Dead),
			"death blocks everything but the quickslot, which answers with the reason");
		const MmoWorld::FControlState Stunned{ true, false, true, false };
		Expect(!MayControl(EControl::Move, Stunned) && !MayControl(EControl::WalkTo, Stunned) && !MayControl(EControl::Path, Stunned) && !MayControl(EControl::Interact, Stunned),
			"a stun blocks walking and interacting");
		Expect(MayControl(EControl::Target, Stunned) && MayControl(EControl::Attack, Stunned) && MayControl(EControl::Quickslot, Stunned) && MayControl(EControl::AutoHunt, Stunned),
			"a stun leaves targeting, the attack button, quickslots and the auto hunt toggle");
		const MmoWorld::FControlState Window{ true, false, false, true };
		Expect(!MayControl(EControl::Move, Window) && !MayControl(EControl::Target, Window) && !MayControl(EControl::Quickslot, Window) && !MayControl(EControl::Interact, Window),
			"an open window blocks the manual controls");
		Expect(MayControl(EControl::Path, Window) && MayControl(EControl::AutoHunt, Window), "walking to a quest goal and the auto hunt toggle work with a window open");
	}
}

int main()
{
	LoginWalksThroughThePhases();
	DropsBeforeLoginDoNotReconnect();
	LogoutIsNotADrop();
	ADropInTheWorldReenters();
	ADropAtTheCharacterListStopsThere();
	ControlsFollowOneTable();
	if (Failures > 0)
	{
		return EXIT_FAILURE;
	}
	std::printf("Session flow tests passed\n");
	return EXIT_SUCCESS;
}
