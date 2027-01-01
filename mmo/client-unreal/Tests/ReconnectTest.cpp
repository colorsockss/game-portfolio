// 다시 연결의 판단(World/ReconnectPolicy, 64)을 UE 없이 본다. run.mjs가 빌드하고 실행한다.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <vector>

#include "World/ReconnectPolicy.h"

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

	portfolio::mmo::Packet Kicked(portfolio::mmo::KickReason Reason)
	{
		portfolio::mmo::Packet Packet;
		Packet.mutable_kicked()->set_reason(Reason);
		return Packet;
	}

	portfolio::mmo::Packet Login(portfolio::mmo::LoginResultCode Code)
	{
		portfolio::mmo::Packet Packet;
		Packet.mutable_login_result()->set_result(Code);
		return Packet;
	}

	/** 간격은 1, 2, 4, 8, 16, 30, 30…초이고, 첫 끊김부터 2분이 지나면 그만둔다(마지막 간격은 한도까지로 줄어듦). */
	void DelaysDoubleToThirtySecondsForTwoMinutes()
	{
		MmoWorld::FReconnectPolicy Policy;
		std::vector<double> Delays;
		double Now = 0.0;
		while (const std::optional<double> Delay = Policy.Closed(false, Now))
		{
			Delays.push_back(*Delay);
			Now += *Delay;
			Expect(Policy.Reconnecting(), "reconnecting while retrying");
		}
		const std::vector<double> Expected{ 1, 2, 4, 8, 16, 30, 30, 29 };
		Expect(Delays == Expected, "1, 2, 4, 8, 16, 30, 30 then the rest of the two minutes");
		Expect(!Policy.Reconnecting(), "gives up after two minutes");
		Expect(Policy.Closed(false, Now + 10) == 1.0, "a later drop starts over from one second");
	}

	/** 간격은 난수로 0.75배에서 1.25배까지 흩어진다(서버가 다시 뜰 때 모두가 같은 때에 붙지 않게). */
	void DelaysAreJittered()
	{
		MmoWorld::FReconnectPolicy Low;
		MmoWorld::FReconnectPolicy High;
		Expect(Low.Closed(false, 0, 0.0) == 0.75 && High.Closed(false, 0, 1.0) == 1.25, "the first delay spreads from 0.75 to 1.25 seconds");
		Expect(Low.Closed(false, 1, 0.0) == 1.5 && High.Closed(false, 1, 1.0) == 2.5, "the doubled delay spreads by the same ratio");
		MmoWorld::FReconnectPolicy Late;
		Late.Closed(false, 0);
		Expect(Late.Closed(false, 119.5, 1.0) == 0.5, "jitter never pushes an attempt past the two minutes");

		MmoWorld::FReconnectPolicy Background;
		Background.Restart(0);
		Expect(!Background.Reconnecting(), "coming to the foreground does not start reconnecting by itself");
		Background.Closed(false, 0);
		Background.Restart(500);
		Expect(Background.Closed(false, 510) == 1.0, "time spent in the background does not use up the two minutes");
	}

	/** 망이 끊긴 것과 무응답·서버 내려감·서버 오류로 끊긴 것은 다시 붙고, 내가 닫은 것과 그 밖의 끊긴 이유, 로그인 거절은 다시 붙지 않는다. */
	void OnlyRecoverableDropsReconnect()
	{
		MmoWorld::FReconnectPolicy Policy;
		Expect(Policy.Closed(false, 0).has_value(), "a dropped network reconnects");
		Policy.Finish();
		Expect(!Policy.Closed(true, 0).has_value(), "logging out or quitting does not reconnect");

		for (const portfolio::mmo::KickReason Reason : { portfolio::mmo::KICK_REASON_IDLE_TIMEOUT, portfolio::mmo::KICK_REASON_SERVER_SHUTDOWN, portfolio::mmo::KICK_REASON_SERVER_ERROR })
		{
			Policy.Note(Kicked(Reason));
			Expect(Policy.Closed(false, 0).has_value(), "idle timeout, shutdown and server errors reconnect");
			Policy.Finish();
		}
		for (const portfolio::mmo::KickReason Reason : { portfolio::mmo::KICK_REASON_DUPLICATE_LOGIN, portfolio::mmo::KICK_REASON_MALFORMED_PACKET, portfolio::mmo::KICK_REASON_RATE_LIMITED })
		{
			Policy.Note(Kicked(Reason));
			Expect(!Policy.Closed(false, 0).has_value(), "duplicate logins, malformed packets and rate limits do not reconnect");
		}
		for (const portfolio::mmo::LoginResultCode Code : { portfolio::mmo::LOGIN_RESULT_CODE_SERVER_FULL, portfolio::mmo::LOGIN_RESULT_CODE_VERSION_MISMATCH, portfolio::mmo::LOGIN_RESULT_CODE_DATA_MISMATCH })
		{
			Policy.Note(Login(Code));
			Expect(!Policy.Closed(false, 0).has_value(), "a rejected login does not reconnect");
		}
		Policy.Note(Login(portfolio::mmo::LOGIN_RESULT_CODE_OK));
		Expect(Policy.Closed(false, 0).has_value(), "an accepted login drops back to reconnecting");
	}

	/** 다시 붙은 뒤 월드에 있었으면 그 캐릭터로 들어가고, 캐릭터 선택에 있었거나 들어가기가 거절됐으면 로그인까지만 한다. 백그라운드는 15초. */
	void ReentersOnlyFromTheWorld()
	{
		MmoWorld::FReconnectPolicy Policy;
		Policy.SetCharacter(42);
		Policy.Closed(false, 0);
		Expect(Policy.LoggedIn() == 42, "re-enters the character it was playing");
		Policy.Finish();
		Policy.SetCharacter(0);
		Policy.Closed(false, 0);
		Expect(Policy.LoggedIn() == 0, "stops at the character list when it dropped there");

		Policy.SetCharacter(7);
		portfolio::mmo::Packet Rejected;
		Rejected.mutable_enter_world_result()->set_result(portfolio::mmo::ENTER_WORLD_RESULT_CODE_NO_SUCH_CHARACTER);
		Policy.Note(Rejected);
		Expect(Policy.LoggedIn() == 0, "a rejected EnterWorld leaves it at the character list");
	}
}

int main()
{
	DelaysDoubleToThirtySecondsForTwoMinutes();
	DelaysAreJittered();
	OnlyRecoverableDropsReconnect();
	ReentersOnlyFromTheWorld();
	if (Failures > 0)
	{
		return EXIT_FAILURE;
	}
	std::printf("Reconnect tests passed\n");
	return EXIT_SUCCESS;
}
