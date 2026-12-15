#pragma once

#include "CoreMinimal.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

/**
 * 개발용 명령줄 옵션(-MmoLogin=, -MmoAttack 등. mmo/MANUAL.md의 명령 표). 개발용 옵션은 FParse를 직접 부르지 않고 여기로만 읽는다.
 * Shipping 빌드에서는 늘 없다고 답하므로(상수) 그 옵션을 쓰는 가지가 컴파일에서 빠지고, 출시한 앱이 명령줄로 자동 조작되지 않는다.
 * 패키지가 쓰는 설정(-MmoServer=)은 개발용이 아니라 여기로 읽지 않는다.
 */
namespace MmoDev
{
	/** -Name이 있는가. */
	inline bool Has(const TCHAR* Name)
	{
#if UE_BUILD_SHIPPING
		return false;
#else
		return FParse::Param(FCommandLine::Get(), Name);
#endif
	}

	/** -Name=값을 읽는다(Match는 "Name="). 없으면 false이고 Out은 그대로다. */
	template <typename T>
	bool Value(const TCHAR* Match, T& Out)
	{
#if UE_BUILD_SHIPPING
		return false;
#else
		return FParse::Value(FCommandLine::Get(), Match, Out);
#endif
	}

	/** 쉼표로 나눈 값(-Name=1,2,3)을 통째로 읽는다. */
	inline bool List(const TCHAR* Match, FString& Out)
	{
#if UE_BUILD_SHIPPING
		return false;
#else
		return FParse::Value(FCommandLine::Get(), Match, Out, false);
#endif
	}
}
