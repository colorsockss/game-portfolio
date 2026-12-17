#pragma once

#include "CoreMinimal.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Widget.h"
#include "WidgetBlueprint.h"

/**
 * 위젯 블루프린트 하나를 코드로 만드는 동안의 상태. 디스크의 옛 파일을 지우고 새로 만들어, 위젯을 더한 뒤 컴파일해 저장한다.
 * 모양(색, 글꼴, 버튼)은 모른다: 게임의 생성기가 이것을 상속해 자기 스타일의 위젯을 더하는 함수를 붙인다.
 * 기반 클래스의 BindWidget과 같은 이름으로 위젯을 더하므로, 이름이 어긋나면 Save의 컴파일이 실패한다.
 */
class PORTFOLIOUIEDITOR_API FUiWidgetBlueprintBuilder
{
public:
	FUiWidgetBlueprintBuilder(const TCHAR* InPackageName, UClass* ParentClass);

	/** 위젯을 만든다. bBound면 기반 클래스의 BindWidget에 묶일 변수다. */
	template <typename T>
	T* Add(const TCHAR* Name, bool bBound = false)
	{
		return Add<T>(T::StaticClass(), Name, bBound);
	}

	template <typename T>
	T* Add(UClass* Class, const TCHAR* Name, bool bBound = false)
	{
		T* Widget = Blueprint->WidgetTree->ConstructWidget<T>(Class, Name);
		Widget->bIsVariable = bBound;
		return Widget;
	}

	void SetRoot(UWidget* Root);

	/** 컴파일해 저장한다. BindWidget 이름이 어긋나면 컴파일 오류로 실패한다. */
	bool Save();

private:
	FString PackageName;
	FString Filename;
	UWidgetBlueprint* Blueprint = nullptr;
};
