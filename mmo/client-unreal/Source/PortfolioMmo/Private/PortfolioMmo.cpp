#include "Modules/ModuleManager.h"

#if PLATFORM_MAC
#include "Framework/Application/SlateApplication.h"
#include "Mac/MacApplication.h"
#endif

/** 게임 모듈. */
class FPortfolioMmoModule : public FDefaultGameModuleImpl
{
	virtual void StartupModule() override
	{
#if PLATFORM_MAC
		// 엔진은 Mac에서 Ctrl+왼쪽 클릭을 오른쪽 클릭으로 바꾼다. Ctrl이 강제 공격 키(MmoKeys)라 게임에서는 끈다. 에디터는 그대로 둔다.
		if (!GIsEditor && FSlateApplication::IsInitialized() && MacApplication)
		{
			MacApplication->SetIsRightClickEmulationEnabled(false);
		}
#endif
	}
};

IMPLEMENT_PRIMARY_GAME_MODULE(FPortfolioMmoModule, PortfolioMmo, "PortfolioMmo");
