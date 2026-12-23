#pragma once

#include "CoreMinimal.h"
#include "CommonActivatableWidget.h"
#include "CommonInputBaseTypes.h"
#include "Screen/ScreenStack.h"
#include "MmoScreenWidget.generated.h"

class UMmoBandViewModel;

/**
 * 화면(MmoScreen::EScreen) 위젯의 기반: CommonUI의 활성화 위젯이다. 층에 놓이면 켜지고(bAutoActivate) 떼면 꺼진다.
 * 규칙은 여기 두지 않는다. 입력 설정과 뒤로 가기는 화면 관리자에게 묻고, 관리자는 엔진 없는 화면 규칙 표(FScreenStack)로 답한다.
 * CommonUI는 그 답을 적용하는 일(마우스 잡기, 커서, 게임 입력 막기, 뒤로 가기 키를 맨 위 화면에 주기)을 맡는다.
 */
UCLASS(Abstract)
class PORTFOLIOMMO_API UMmoScreenWidget : public UCommonActivatableWidget
{
	GENERATED_BODY()

public:
	UMmoScreenWidget();

	virtual TOptional<FUIInputConfig> GetDesiredInputConfig() const override;

protected:
	virtual bool NativeOnHandleBackAction() override;

	/** 결과의 띠(생성기의 ResultBand)를 묶는다. */
	void BindBand(UMmoBandViewModel& Model);
};

/**
 * CommonUI가 쓰는 입력 데이터(프로젝트 설정 CommonInputSettings.InputData). 뒤로 가기 액션 하나만 정한다.
 * 컨트롤러가 이 액션에 키 표(MmoKeys)의 키와 Android의 뒤로 버튼을 묶고, CommonUI는 그 키를 맨 위 화면의 뒤로 가기로 넘긴다.
 */
UCLASS()
class PORTFOLIOMMO_API UMmoUiInputData : public UCommonUIInputData
{
	GENERATED_BODY()

public:
	UMmoUiInputData();
};
