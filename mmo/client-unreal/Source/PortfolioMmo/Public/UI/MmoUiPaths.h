#pragma once

#include "CoreMinimal.h"
#include "Screen/MmoScreens.h"
#include "UiScreenManager.h"
#include "UObject/SoftObjectPath.h"

/**
 * 위젯 블루프린트의 패키지 경로. 에디터 모듈의 생성기(UMmoCreateWidgetsCommandlet)가 여기에 만들고, 게임은 여기서 불러온다.
 * 화면(EScreen)의 경로는 화면 표(MmoScreen::Screens)에 있고, 여기에는 화면이 아닌 위젯(화면 안에 놓는 것, 알림, 이름표)만 적는다.
 * /Game/UI는 코드만 참조하므로 DefaultGame.ini에서 늘 쿠킹한다.
 */
namespace MmoUiPaths
{
	inline const TCHAR* const Joystick = TEXT("/Game/UI/WBP_Joystick");
	inline const TCHAR* const ItemSlot = TEXT("/Game/UI/WBP_ItemSlot");
	inline const TCHAR* const ItemRow = TEXT("/Game/UI/WBP_ItemRow");
	inline const TCHAR* const QuickslotBar = TEXT("/Game/UI/WBP_QuickslotBar");
	inline const TCHAR* const Button = TEXT("/Game/UI/WBP_Button");
	inline const TCHAR* const Notice = TEXT("/Game/UI/WBP_Notice");
	inline const TCHAR* const NameTag = TEXT("/Game/UI/WBP_NameTag");
	inline const TCHAR* const Chat = TEXT("/Game/UI/WBP_Chat");

	/** 화면의 패키지 경로(화면 표의 에셋). */
	inline FString Screen(MmoScreen::EScreen Screen)
	{
		return UTF8_TO_TCHAR(MmoScreen::ScreenOf(Screen).Rule.Asset);
	}

	/** 패키지 경로 → 그 위젯 블루프린트가 만든 클래스(…/WBP_X.WBP_X_C). */
	inline FSoftClassPath ClassOf(const TCHAR* Package)
	{
		return UUiScreenManager::ClassOf(Package);
	}
}
