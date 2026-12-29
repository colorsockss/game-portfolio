#pragma once

#include "CoreMinimal.h"
#include "Components/Widget.h"
#include "MmoHudTrim.generated.h"

UENUM()
enum class EMmoTrim : uint8
{
	/** 그리지 않는다(제작처럼 그림 위에 바로 놓는 화면). */
	None,
	/** 지도에서 내 위치와 방향. */
	Bearing,
	/** 가운데 창의 판과 그림자. */
	Window,
	/** 메뉴 줄 아래 오른쪽 끝에 붙은 창(가방, 캐릭터, 스킬). */
	Side,
	/** 화면의 왼쪽·오른쪽 끝에 위아래로 가득 붙어 안쪽이 월드로 녹는 판(강화). */
	Left,
	Right,
	/** 대상과 시전의 막대, 보스의 막대. */
	Bar,
	Boss,
	/** 글 뒤의 양 끝이 녹는 띠(보스 이름, 제작과 강화의 결과). */
	Band,
	/** 만들거나 강화할 것을 올려 두는 원진(가운데가 달아오른 가는 고리들). */
	Circle,
	Notice,
	Belt,
	/** HUD의 글과 바 뒤에서 화면 안쪽으로 녹는 그늘(왼쪽 끝, 오른쪽 끝). */
	Soft,
	SoftRight,
	/** 화면 가운데 위의 큰 글 뒤: 가장자리가 녹는 그늘과 위아래의 금빛 선. */
	Banner,
	/** 원진에 올린 것 위에서 터지는 빛: 성공은 빛살과 불티, 실패는 조각난 장비. SetBurst가 지난 시간을 준다. */
	Burst,
	/** 퀵슬롯의 재사용 대기: 어둠이 열두 시부터 시계 방향으로 걷히고, 다 걷히면 한 번 번쩍인다. SetCharge가 남은 비율을 준다. */
	Dial,
};

/** 판의 바탕, 그림자, 가는 선. 아래쪽 위젯의 크기에 맞춰 그리며 입력은 받지 않는다. */
UCLASS()
class PORTFOLIOMMO_API UMmoHudTrim : public UWidget
{
	GENERATED_BODY()

public:
	UPROPERTY()
	EMmoTrim Kind = EMmoTrim::Window;

	/** Burst의 지난 시간(초)과 색. Broken에 그림이 있으면 그 그림이 조각나 흩어진다(강화 실패). */
	void SetBurst(float Age, const FLinearColor& Color, const FSlateBrush& Broken);

	/** Burst: 만드는 동안 원진이 차오르는 비율(0이면 그리지 않는다). 터지는 빛이 나오면 그것이 앞선다. Dial: 남은 대기의 비율. */
	void SetCharge(float Ratio);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;

private:
	TSharedPtr<SWidget> Painted;
};
