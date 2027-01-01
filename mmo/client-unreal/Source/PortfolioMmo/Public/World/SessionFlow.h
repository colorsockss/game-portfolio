#pragma once

// 세션의 단계(엔진 없는 코드, 117): 로그인부터 월드, 로그아웃, 다시 붙기까지 지금 어느 단계인지를 한 값으로 두고, 일어난 일(연결됨, 받은 패킷,
// 닫힘)마다 다음 단계와 세션이 할 일을 정한다. UMmoSession은 그 답대로 연결·모델·알림만 다룬다
// (전에는 연결됨, 로그아웃 중, 다시 붙는 중, 월드 안이 변수 넷에 흩어져 있었고 월드의 요청을 보낼지를 곳마다 따로 판단했음).

#include <cstdint>
#include <optional>

#include "Protocol/MmoPackets.h"
#include "World/ReconnectPolicy.h"

namespace MmoWorld
{
	enum class ESessionPhase : uint8_t
	{
		/** 연결이 없다(시작, 로그아웃함, 끊겨서 다시 붙지 않음). */
		Offline,
		/** 연결하는 중(LogIn부터 연결될 때까지). */
		Connecting,
		/** Login을 보내고 답을 기다린다. */
		LoggingIn,
		/** 캐릭터 선택. */
		Characters,
		/** EnterWorld를 보내고 답을 기다린다. */
		Entering,
		/** 월드 안. 월드의 요청(Move, 공격, 아이템 등)은 이 단계에서만 보낸다(서버는 월드 밖의 요청을 잘못된 패킷으로 끊음). */
		InWorld,
		/** Logout을 보내고 서버가 닫기를 기다린다. */
		LoggingOut,
		/** 뜻하지 않게 끊겨 다시 붙는 중(64. 첫 끊김부터 다시 들어가거나 캐릭터 선택에 설 때까지. 그동안의 연결·로그인·입장도 이 단계). */
		Reconnecting,
	};

	class FSessionFlow
	{
	public:
		/** 다시 붙는 중인지는 다시 연결의 정책(FReconnectPolicy) 하나가 알고, 여기서는 그 위에 덮어 답한다(두 벌로 두지 않음). */
		ESessionPhase Phase() const { return Policy.Reconnecting() ? ESessionPhase::Reconnecting : Current; }

		/** 로그인하러 연결을 시작한다. */
		void LogIn();

		/** 연결됐다(세션이 Login을 보냄). */
		void Connected();

		/** 이 캐릭터로 들어가려 한다. 캐릭터 선택에서만 true(EnterWorld를 보냄)다. */
		bool EnterWorld(uint64_t CharacterId);

		/** 캐릭터 선택으로 나간다. 월드 안이었으면 true(LeaveWorld를 보냄)이고, 다시 붙는 중이면 보내지 않고 다시 붙은 뒤 캐릭터 선택에 선다. */
		bool LeaveWorld();

		/** 로그아웃한다. 월드 안이고 연결되어 있으면 true(Logout을 보내고 서버가 닫기를 기다림), 아니면 false(세션이 바로 닫고 Closed를 부름)다. */
		bool LogOut(bool bConnected);

		/** 받은 패킷으로 세션이 할 일. */
		struct FReceived
		{
			/** 패킷을 반영하기 전에 모델을 비운다(다시 들어간 때. 값은 채팅도 비울지). */
			std::optional<bool> ResetChat;
			/** 다시 들어가지 못했다: 패킷을 반영하지 않고 연결을 닫은 뒤 끊김으로 알린다. */
			bool bGaveUp = false;
			/** 다시 붙어 로그인이 됐다: 패킷을 반영한 뒤 이 캐릭터로 EnterWorld를 보내고, 이 패킷은 화면에 알리지 않는다. */
			uint64_t Reenter = 0;
			/** 다시 붙기가 끝났다(다시 들어갔거나 캐릭터 선택에 섬). 화면에 알린다. */
			bool bReconnected = false;
			/** 다시 들어간 월드에서 바로 나온다(답을 기다리는 사이에 캐릭터 선택으로 나갔음): LeaveWorld를 보내고, 이 패킷은 화면에 알리지 않는다. */
			bool bLeave = false;
		};
		FReceived Received(const portfolio::mmo::Packet& Packet);

		/** 연결이 닫힌 뒤 세션이 할 일. */
		struct FClosed
		{
			/** 다시 붙는다: 이만큼 뒤에 연결한다. 비었으면 다시 붙지 않는다(모델을 비우고 끊김으로 알림). */
			std::optional<double> RetrySeconds;
			/** 내가 로그아웃해 닫힌 것이다(끊김이 아님). */
			bool bLoggedOut = false;
		};

		/**
		 * 연결이 닫혔다. bMine이면 내가 닫은 것(로그아웃, 게임 종료)이다. 로그인이 받아들여지기 전(연결 중, 로그인 중)에 닫힌 것은 다시 붙지 않는다
		 * (로그인 화면이 바로 실패를 보임). Roll은 FReconnectPolicy::Closed의 것이다.
		 */
		FClosed Closed(bool bMine, double NowSeconds, double Roll = 0.5);

		/** 앱이 앞으로 돌아왔다(FReconnectPolicy::Restart). */
		void Foreground(double NowSeconds) { Policy.Restart(NowSeconds); }

	private:
		/** 다시 붙는 중이 아닐 때의 단계. 다시 붙는 동안에는 끊기기 전의 값이 남아 있다. */
		ESessionPhase Current = ESessionPhase::Offline;
		FReconnectPolicy Policy;
	};
}
