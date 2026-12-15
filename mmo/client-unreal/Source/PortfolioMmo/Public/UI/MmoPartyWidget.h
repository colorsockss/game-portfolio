#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"

#include "MmoPartyWidget.generated.h"

class UMmoButtonWidget;

/**
 * 파티 창(WBP_Party의 기반, 42): 파티원 목록(파티장 표시), 파티장에게만 보이는 내보내기 버튼(나 말고), 떠나기와 닫기. 파티가 없으면 "파티가 없습니다"를 보인다.
 * 줄은 생성기가 최대 인원만큼 만들어(Member<n>Row, Member<n>Text, Member<n>Kick) 줄의 뷰모델(UMmoPartyViewModel의 줄)에 묶는다.
 */
UCLASS(Abstract)
class UMmoPartyWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** 파티의 최대 인원(packets.proto의 CONSTANT_MAX_PARTY_SIZE). 생성기가 줄을 이만큼 만든다. */
	static PORTFOLIOMMO_API int32 MaxMembers();

	static FString KickName(int32 Index) { return FString::Printf(TEXT("Member%dKick"), Index); }

protected:
	virtual void NativeOnInitialized() override;

private:
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UMmoButtonWidget> LeaveButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMmoButtonWidget> CloseButton;
};
