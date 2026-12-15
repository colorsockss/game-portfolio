#pragma once

#include "CoreMinimal.h"
#include "Components/Widget.h"
#include "MmoHudTrim.generated.h"

UENUM()
enum class EMmoTrim : uint8
{
	Vitals,
	Compass,
	Slot,
};

/** HUD의 금속 장식. 아래쪽 위젯의 크기에 맞춰 그리며 입력은 받지 않는다. */
UCLASS()
class PORTFOLIOMMO_API UMmoHudTrim : public UWidget
{
	GENERATED_BODY()

public:
	UPROPERTY()
	EMmoTrim Kind = EMmoTrim::Slot;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
};
