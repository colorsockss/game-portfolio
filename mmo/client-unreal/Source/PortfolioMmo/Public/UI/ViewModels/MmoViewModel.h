#pragma once

#include "CoreMinimal.h"
#include <string>

#include "UiViewModel.h"

#include "MmoViewModel.generated.h"

namespace MmoWorld
{
	class FInventory;
}
namespace portfolio::mmo
{
	class Packet;
}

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
};

/**
 * 서버에 요청을 보내고 답을 기다리는 화면의 뷰모델(창고, 상점, 제작, 강화, 퀘스트, 아이템 상세. 118).
 * 요청은 한 번에 하나다. 기다리는 동안은 다시 보내지 않고, 답이 오면 Refresh가 기다림을 푼 뒤 화면의 값을 채운다(RefreshView).
 */
UCLASS(Abstract)
class PORTFOLIOMMO_API UMmoRequestViewModel : public UMmoViewModel
{
	GENERATED_BODY()

public:
	virtual void Refresh(UMmoSession& InSession) override final;

protected:
	/** 화면에 보일 값을 채운다. Refresh가 기다림을 푼 뒤에 부른다. */
	virtual void RefreshView(UMmoSession& InSession) PURE_VIRTUAL(UMmoRequestViewModel::RefreshView, );
	/** 기다림이 풀렸다(답이 왔거나 화면을 다시 열었다). 대기 표시를 지우거나 다시 그리게 할 곳. */
	virtual void OnSettled() {}

	bool IsWaiting() const { return PendingRequest != 0; }
	/** 기다리는 요청이 이 번호인가(답의 패킷을 직접 듣는 화면이 자기 요청의 답인지 볼 때). */
	bool IsWaitingFor(uint32 RequestId) const { return IsWaiting() && PendingRequest == RequestId; }
	/** 요청을 만들어 보내고 답을 기다린다. 이미 기다리는 중이면 만들지도 않고 false다(만들면 가방 모델에 풀리지 않는 기다림이 남는다). */
	bool Request(TFunctionRef<portfolio::mmo::Packet(MmoWorld::FInventory&)> Build);
	/** 기다림을 버린다(화면을 다시 열 때). */
	void ForgetRequest();
	/** 수량을 정해 Send를 부른다. 고를 수 있는 것이 하나면 묻지 않고, 없으면 부르지 않는다. UnitPrice가 있으면 수량에 맞춘 값도 보인다. */
	void AskCount(const FText& Title, uint32 Max, TFunction<void(uint32)> Send, uint32 UnitPrice = 0);

private:
	uint32 PendingRequest = 0;
};
