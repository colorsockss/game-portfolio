#pragma once

#include "CoreMinimal.h"
#include "Input/MmoKeys.h"
#include "UI/MmoScreenWidget.h"
#include "MmoGuideWidget.generated.h"

class UMmoButtonWidget;

/** 조작 안내의 한 칸: 누르는 것과 그것이 하는 일. */
struct FMmoGuideCell
{
	/** 하는 일의 Strings 키. */
	const TCHAR* Label;
	/** PC: 키 표의 조작들. 키 이름을 Joint로 이어 적는다. */
	TArray<EMmoAction> Actions;
	const TCHAR* Joint = TEXT("");
	/** 터치: 화면에 있는 버튼의 그림(에셋 경로). 그림이 없는 손짓과 PC의 마우스는 Gesture(Strings 키)의 글이다. */
	const TCHAR* Picture = nullptr;
	const TCHAR* Gesture = nullptr;
};

/**
 * 조작 안내(WBP_Guide의 기반, 94). 처음 들어온 캐릭터에게 한 번 뜨고 설정 창에서 다시 연다.
 * 생성기가 PC의 칸(키와 하는 일)과 터치의 칸(버튼 그림이나 손짓과 하는 일)을 모두 만들고, 여기서 이 기기의 것만 보인다.
 */
UCLASS(Abstract)
class PORTFOLIOMMO_API UMmoGuideWidget : public UMmoScreenWidget
{
	GENERATED_BODY()

public:
	/** 표의 칸. 앞의 여덟이 왼쪽 단이다. */
	static const TArray<FMmoGuideCell>& PointerCells();
	static const TArray<FMmoGuideCell>& TouchCells();
	static constexpr int32 RowsPerColumn = 8;

protected:
	virtual void NativeOnInitialized() override;

private:
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMmoButtonWidget> CloseButton;
};
