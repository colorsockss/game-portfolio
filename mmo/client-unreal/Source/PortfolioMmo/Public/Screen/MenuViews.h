#pragma once

#include "Protocol/MmoPackets.h"

/** 앞 화면(로그인, 캐릭터 선택·만들기)과 설정의 규칙. 뷰모델(UI/ViewModels)은 이 결과를 글과 보임으로 옮기기만 한다. */
namespace MmoScreen
{
	/** 로그인이 거절된 까닭의 Strings 키. 성공이면 빈 키다. */
	const char* LoginResultKey(portfolio::mmo::LoginResultCode Result);

	/** 서버가 내보낸 까닭의 Strings 키. */
	const char* KickKey(portfolio::mmo::KickReason Reason);

	/** 캐릭터 만들기가 거절된 까닭의 Strings 키. 성공이면 빈 키다. */
	const char* CreateCharacterResultKey(portfolio::mmo::CreateCharacterResultCode Result);

	/** 월드 입장이 거절된 까닭의 Strings 키. 성공이면 빈 키다. */
	const char* EnterWorldResultKey(portfolio::mmo::EnterWorldResultCode Result);

	/**
	 * 캐릭터 목록이 다시 왔을 때 고를 칸: 목록이 늘었으면 새로 만든 캐릭터(목록의 끝), 아니면 고른 칸을 목록 안에 둔다.
	 * 고른 칸이 없으면 -1이고, 빈 목록의 답도 -1이다.
	 */
	int SelectAfterList(int Count, int ShownCount, int Selected);

	/** 설정의 값을 좌우 화살표로 넘긴다: Count개 가운데 Direction(±1) 쪽 다음 것이고 끝에서 이어진다. */
	int StepOption(int Index, int Count, int Direction);

	/** 3D 장면의 해상도 배율(%)을 넘긴다: 50–100을 5씩. 그 사이에 없는 값은 바로 아래 값에서 넘긴다. */
	int StepResolution(int Percent, int Direction);

	/** 프레임 상한을 넘긴다: 30, 60, 제한 없음(0. PC만). */
	int StepFrameCap(int FrameCap, bool bPc, int Direction);
}
