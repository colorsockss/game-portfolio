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
};

/** 판의 바탕, 그림자, 가는 선. 아래쪽 위젯의 크기에 맞춰 그리며 입력은 받지 않는다. */
UCLASS()
class PORTFOLIOMMO_API UMmoHudTrim : public UWidget
{
	GENERATED_BODY()

public:
	UPROPERTY()
	EMmoTrim Kind = EMmoTrim::Window;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
};
