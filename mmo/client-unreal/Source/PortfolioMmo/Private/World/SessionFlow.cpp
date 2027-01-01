#include "World/SessionFlow.h"

namespace MmoWorld
{
	void FSessionFlow::LogIn()
	{
		Policy.SetCharacter(0);
		Current = ESessionPhase::Connecting;
	}

	void FSessionFlow::Connected()
	{
		if (Current == ESessionPhase::Connecting)
		{
			Current = ESessionPhase::LoggingIn;
		}
	}

	bool FSessionFlow::EnterWorld(uint64_t CharacterId)
	{
		if (Phase() != ESessionPhase::Characters)
		{
			return false;
		}
		Policy.SetCharacter(CharacterId);
		Current = ESessionPhase::Entering;
		return true;
	}

	bool FSessionFlow::LeaveWorld()
	{
		const bool bSend = Phase() == ESessionPhase::InWorld;
		Policy.SetCharacter(0);
		if (Current == ESessionPhase::InWorld || Current == ESessionPhase::Entering)
		{
			Current = ESessionPhase::Characters;
		}
		return bSend;
	}

	bool FSessionFlow::LogOut(bool bConnected)
	{
		if (Phase() != ESessionPhase::InWorld || !bConnected)
		{
			return false;
		}
		Current = ESessionPhase::LoggingOut;
		return true;
	}

	FSessionFlow::FReceived FSessionFlow::Received(const portfolio::mmo::Packet& Packet)
	{
		const bool bWasReconnecting = Policy.Reconnecting();
		Policy.Note(Packet);
		FReceived Step;
		switch (Packet.body_case())
		{
		case portfolio::mmo::Packet::kLoginResult:
			if (Packet.login_result().result() != portfolio::mmo::LOGIN_RESULT_CODE_OK)
			{
				// 거절되면 서버가 닫는다(Closed가 Offline으로).
				break;
			}
			if (!bWasReconnecting)
			{
				if (Current == ESessionPhase::LoggingIn)
				{
					Current = ESessionPhase::Characters;
				}
			}
			else if (const uint64_t Character = Policy.LoggedIn())
			{
				// 월드에 있던 캐릭터로 다시 들어간다(답을 기다리던 요청은 다시 보내지 않음). 답이 올 때까지 다시 붙는 중이다.
				Step.Reenter = Character;
			}
			else
			{
				// 캐릭터 선택에 있었으면 거기서 그친다.
				Policy.Finish();
				Current = ESessionPhase::Characters;
				Step.bReconnected = true;
			}
			break;
		case portfolio::mmo::Packet::kEnterWorldResult:
		{
			const bool bEntered = Packet.enter_world_result().result() == portfolio::mmo::ENTER_WORLD_RESULT_CODE_OK;
			if (!bWasReconnecting)
			{
				if (Current == ESessionPhase::Entering)
				{
					Current = bEntered ? ESessionPhase::InWorld : ESessionPhase::Characters;
				}
				break;
			}
			if (bEntered && Policy.LoggedIn() == 0)
			{
				Policy.Finish();
				Current = ESessionPhase::Characters;
				Step.bReconnected = true;
				Step.bLeave = true;
				break;
			}
			// 다시 들어갔으면 끊기기 전의 월드를 비우고 새로 받은 것으로 바꾼다. 거절됐으면 다시 붙는 것을 그만두고 끊김으로 알린다.
			Policy.Finish();
			Step.ResetChat = !bEntered;
			Step.bReconnected = bEntered;
			Step.bGaveUp = !bEntered;
			Current = bEntered ? ESessionPhase::InWorld : ESessionPhase::Offline;
			break;
		}
		default:
			break;
		}
		return Step;
	}

	FSessionFlow::FClosed FSessionFlow::Closed(bool bMine, double NowSeconds, double Roll)
	{
		FClosed Step;
		Step.bLoggedOut = bMine || Current == ESessionPhase::LoggingOut;
		// 로그인이 받아들여지기 전의 끊김(서버에 닿지 못함 포함)은 다시 붙지 않는다. 다시 붙는 중의 실패한 시도는 이어 간다.
		const bool bBeforeLogin = !Policy.Reconnecting() && (Current == ESessionPhase::Offline || Current == ESessionPhase::Connecting || Current == ESessionPhase::LoggingIn);
		Step.RetrySeconds = Policy.Closed(Step.bLoggedOut || bBeforeLogin, NowSeconds, Roll);
		if (!Step.RetrySeconds)
		{
			Current = ESessionPhase::Offline;
		}
		return Step;
	}
}
