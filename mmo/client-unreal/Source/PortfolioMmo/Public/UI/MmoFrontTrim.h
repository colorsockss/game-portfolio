#pragma once

#include "CoreMinimal.h"
#include "Components/Widget.h"
#include "MmoFrontTrim.generated.h"

namespace MmoFront { class SMmoFrontTrim; }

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

	void SetCharacterClass(int32 InClass);
	void SetPicked(bool bInPicked);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	void UpdateBadge();

	int32 CharacterClass = 0;
	bool bPicked = false;
	TWeakPtr<MmoFront::SMmoFrontTrim> Trim;
};
