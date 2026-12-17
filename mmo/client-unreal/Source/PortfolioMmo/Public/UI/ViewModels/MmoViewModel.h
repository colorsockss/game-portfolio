#pragma once

#include "CoreMinimal.h"
#include <string>

#include "UiViewModel.h"

#include "MmoViewModel.generated.h"

class AMmoPlayerController;
enum class EMmoCue : uint8;
class UMmoSession;
class UMmoUiFlow;
class UUiScreenManager;

/**
 * 이 게임의 화면 뷰모델의 기반. 엔진 없는 모델(World/)과 화면의 규칙(Screen/)에서 화면에 보일 값을 만든다(알림과 묶기는 UUiViewModel).
 * 모델은 엔진이 없어 바뀐 것을 스스로 알리지 못한다. 그래서 화면 관리자가 프레임마다 부르는 Update를 세션을 준 Refresh로 넘기고, 뷰모델은 값이 달라진 속성만 알린다.
 * 화면의 명령(쓰기, 입기 등)도 뷰모델의 함수이고, 위젯은 버튼을 그 함수에 잇기만 한다.
 */
UCLASS(Abstract)
class PORTFOLIOMMO_API UMmoViewModel : public UUiViewModel
{
	GENERATED_BODY()

public:
	virtual void Update() override final;

	/** 모델을 다시 읽어 화면에 보일 값을 채운다. 모델의 판(Version)과 언어가 그대로면 하는 일이 없어야 한다. */
	virtual void Refresh(UMmoSession& Session) PURE_VIRTUAL(UMmoViewModel::Refresh, );

protected:
	/** 이 뷰모델을 가진 화면 관리자(관리자가 만든 뷰모델과 그 뷰모델이 만든 칸만 부른다). */
	UUiScreenManager& Ui() const;

	/** 게임의 화면 흐름(확인·수량 팝업, 알림, 화면 전환 덮개). */
	UMmoUiFlow& Flow() const;
	UMmoSession& Session() const;

	/** 내 컨트롤러. 월드에 들어가기 전에는 없다. */
	AMmoPlayerController* Controller() const;

	/** UI의 소리를 튼다(성공·실패의 소리 등). */
	void PlayUi(EMmoCue Cue) const;

	/** 테이블의 이름 키(Strings)를 지금 언어의 글로. */
	static FText Named(const UMmoSession& InSession, const std::string& Key);
};
