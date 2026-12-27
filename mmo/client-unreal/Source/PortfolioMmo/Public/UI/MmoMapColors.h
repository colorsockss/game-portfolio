#pragma once

#include "CoreMinimal.h"

namespace MmoMapDrawing
{
	/** 점의 색. 지도 창의 범례도 같은 값을 쓴다. */
	inline const FLinearColor MemberColor(0.3f, 0.95f, 0.45f);
	inline const FLinearColor BossColor(1.0f, 0.2f, 0.6f);
	inline const FLinearColor GoalColor(1.0f, 0.9f, 0.2f);
	/** 몬스터의 빨강과 헷갈리지 않게 경비병은 은빛이다. */
	inline const FLinearColor GuardColor(0.78f, 0.84f, 0.88f);
	inline const FLinearColor MonsterColor(1.0f, 0.06f, 0.04f);
	inline const FLinearColor NpcColor(0.35f, 0.6f, 1.0f);
}
