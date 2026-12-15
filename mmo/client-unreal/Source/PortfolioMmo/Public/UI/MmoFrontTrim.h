#pragma once

#include "CoreMinimal.h"
#include "Components/Widget.h"
#include "MmoFrontTrim.generated.h"

/** 로그인과 캐릭터 선택 화면의 가장자리 음영, 불씨, 구분선. 입력을 받지 않는다. */
UENUM()
enum class EMmoFrontTrim : uint8
{
	Shade,
	Divider,
	Badge,
};

UCLASS()
class PORTFOLIOMMO_API UMmoFrontTrim : public UWidget
{
	GENERATED_BODY()

public:
	UPROPERTY()
	EMmoFrontTrim Kind = EMmoFrontTrim::Shade;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
};
