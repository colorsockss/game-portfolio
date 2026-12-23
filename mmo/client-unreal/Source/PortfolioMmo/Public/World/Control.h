#pragma once

// 손 조작을 받을지(엔진 없는 코드, 117): 조작마다 무엇이 막는지를 표 하나로 둔다. 컨트롤러는 입력마다 이 표에 묻는다
// (전에는 입력 함수 여덟 곳이 조건을 따로 적어, 다시 붙는 중을 보는 곳과 보지 않는 곳이 갈렸음).

#include <cstdint>

namespace MmoWorld
{
	/** 손 조작의 종류. */
	enum class EControl : uint8_t
	{
		/** 조이스틱·키로 걷기. */
		Move,
		/** 땅을 눌러 걷기. */
		WalkTo,
		/** 퀘스트 창에서 목표까지 걷기와 지도의 순간이동(창이 열린 채 누름). */
		Path,
		/** 대상 고르기와 풀기(개체를 누르는 것 포함). */
		Target,
		/** 공격 버튼. */
		Attack,
		/** 상호작용 버튼. */
		Interact,
		/** 퀵슬롯(스킬과 물약). 죽음과 기절은 막지 않고 보내, 그 이유를 알림으로 보인다. */
		Quickslot,
		/** 자동 사냥을 켜고 끄기(HUD의 버튼이라 창이 막지 않음). */
		AutoHunt,
	};

	/** 조작을 막을 수 있는 내 상태. */
	struct FControlState
	{
		/** 월드에 들어가 있고 내 캐릭터가 있다(다시 붙는 중과 들어가는 중은 아님: 서버가 모르는 조작이 됨). */
		bool bInWorld = false;
		bool bDead = false;
		bool bStunned = false;
		/** 창이 열려 손 조작을 막는다(UUiScreenWidget의 입력 설정). */
		bool bWindowOpen = false;
	};

	/** 그 조작을 지금 받는가. 월드 밖이면 어느 것도 받지 않는다. */
	constexpr bool MayControl(EControl Control, const FControlState& State)
	{
		struct FBlockedBy
		{
			bool bDead;
			bool bStunned;
			bool bWindowOpen;
		};
		// EControl의 차례다.
		constexpr FBlockedBy Rules[] = {
			/* Move      */ { true, true, true },
			/* WalkTo    */ { true, true, true },
			/* Path      */ { true, true, false },
			/* Target    */ { true, false, true },
			/* Attack    */ { true, false, true },
			/* Interact  */ { true, true, true },
			/* Quickslot */ { false, false, true },
			/* AutoHunt  */ { true, false, false },
		};
		const FBlockedBy& Rule = Rules[static_cast<uint8_t>(Control)];
		return State.bInWorld && !(Rule.bDead && State.bDead) && !(Rule.bStunned && State.bStunned) && !(Rule.bWindowOpen && State.bWindowOpen);
	}
}
