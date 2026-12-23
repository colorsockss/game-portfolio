#include "Screen/MenuViews.h"

#include <algorithm>
#include <iterator>

namespace MmoScreen
{
	const char* LoginResultKey(portfolio::mmo::LoginResultCode Result)
	{
		switch (Result)
		{
		case portfolio::mmo::LOGIN_RESULT_CODE_OK:
			return "";
		case portfolio::mmo::LOGIN_RESULT_CODE_INVALID_LOGIN_ID:
			return "login.invalidId";
		case portfolio::mmo::LOGIN_RESULT_CODE_VERSION_MISMATCH:
			return "login.versionMismatch";
		case portfolio::mmo::LOGIN_RESULT_CODE_DATA_MISMATCH:
			return "login.dataMismatch";
		case portfolio::mmo::LOGIN_RESULT_CODE_SERVER_FULL:
			return "login.serverFull";
		default:
			return "login.failed";
		}
	}

	const char* KickKey(portfolio::mmo::KickReason Reason)
	{
		switch (Reason)
		{
		case portfolio::mmo::KICK_REASON_DUPLICATE_LOGIN:
			return "kick.duplicateLogin";
		case portfolio::mmo::KICK_REASON_SERVER_SHUTDOWN:
			return "kick.serverShutdown";
		case portfolio::mmo::KICK_REASON_IDLE_TIMEOUT:
			return "kick.idleTimeout";
		case portfolio::mmo::KICK_REASON_MALFORMED_PACKET:
			return "kick.malformedPacket";
		case portfolio::mmo::KICK_REASON_RATE_LIMITED:
			return "kick.rateLimited";
		case portfolio::mmo::KICK_REASON_SERVER_ERROR:
			return "kick.serverError";
		default:
			return "kick.other";
		}
	}

	const char* CreateCharacterResultKey(portfolio::mmo::CreateCharacterResultCode Result)
	{
		switch (Result)
		{
		case portfolio::mmo::CREATE_CHARACTER_RESULT_CODE_OK:
			return "";
		case portfolio::mmo::CREATE_CHARACTER_RESULT_CODE_INVALID_NAME:
			return "create.invalidName";
		case portfolio::mmo::CREATE_CHARACTER_RESULT_CODE_NAME_TAKEN:
			return "create.nameTaken";
		case portfolio::mmo::CREATE_CHARACTER_RESULT_CODE_TOO_MANY:
			return "create.tooMany";
		case portfolio::mmo::CREATE_CHARACTER_RESULT_CODE_DEMO_UNAVAILABLE:
			return "create.demoUnavailable";
		default:
			return "create.failed";
		}
	}

	const char* EnterWorldResultKey(portfolio::mmo::EnterWorldResultCode Result)
	{
		switch (Result)
		{
		case portfolio::mmo::ENTER_WORLD_RESULT_CODE_OK:
			return "";
		case portfolio::mmo::ENTER_WORLD_RESULT_CODE_OTHER_CHARACTER_IN_WORLD:
			// 같은 계정의 다른 캐릭터가 월드에 남아 있다(46).
			return "select.otherInWorld";
		default:
			return "select.enterFailed";
		}
	}

	int SelectAfterList(int Count, int ShownCount, int Selected)
	{
		return (Count > ShownCount || Selected >= Count) ? Count - 1 : Selected;
	}

	int StepOption(int Index, int Count, int Direction)
	{
		return (Index + Direction + Count) % Count;
	}

	int StepResolution(int Percent, int Direction)
	{
		constexpr int Least = 50;
		constexpr int Gap = 5;
		constexpr int Count = (100 - Least) / Gap + 1;
		return Least + StepOption(std::clamp((Percent - Least) / Gap, 0, Count - 1), Count, Direction) * Gap;
	}

	int StepFrameCap(int FrameCap, bool bPc, int Direction)
	{
		constexpr int Caps[] = { 30, 60, 0 };
		const int Index = static_cast<int>(std::find(std::begin(Caps), std::end(Caps), FrameCap) - std::begin(Caps));
		// 표에 없는 값은 30에서 시작한다.
		return Caps[StepOption(Index % 3, bPc ? 3 : 2, Direction)];
	}
}
