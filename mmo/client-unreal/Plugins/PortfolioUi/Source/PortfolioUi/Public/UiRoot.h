#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UiCore/ScreenStack.h"

#include "UiRoot.generated.h"

class UOverlay;

/**
 * 모든 화면이 올라가는 뿌리. 아래에서 위로 화면 아래(게임이 월드 위에 그리는 것: 이름표 등), HUD, 창, 팝업, 화면 위(알림 등)의 층이다. 화면 배치가 아니라 구조라서 위젯 블루프린트 없이 C++로 만든다.
 * 층 자체는 입력을 받지 않아(SelfHitTestInvisible) 화면이 없는 곳의 터치와 클릭은 게임으로 간다.
 */
UCLASS()
class PORTFOLIOUI_API UUiRoot : public UUserWidget
{
	GENERATED_BODY()

public:
	/** 화면을 그 층의 맨 위에 놓는다. 이미 어딘가에 있으면 옮긴다. */
	void AddToLayer(UiCore::ELayer Layer, UUserWidget& Widget);

	/** 화면들 위의 층에 놓는다(알림 등). */
	void AddAboveScreens(UUserWidget& Widget);

	/** 그 클래스의 위젯을 만들어 화면들 아래의 층에 놓는다(월드 위에 그리는 것: 이름표 등). */
	UUserWidget* AddBelowScreens(TSubclassOf<UUserWidget> Class);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	UOverlay* AddLayer(UOverlay& Root, const TCHAR* Name);

	UPROPERTY()
	TObjectPtr<UOverlay> Below;

	/** ELayer의 차례. */
	UPROPERTY()
	TArray<TObjectPtr<UOverlay>> Layers;

	UPROPERTY()
	TObjectPtr<UOverlay> Above;
};
