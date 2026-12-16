#pragma once

#include "CoreMinimal.h"
#include "UI/MmoScreenWidget.h"

#include "MmoPartyWidget.generated.h"

class UMmoPartyRowViewModel;
class UMmoPartyViewModel;

class UMmoButtonWidget;

/**
 * 파티 창(WBP_Party의 기반, 42): 파티원 목록(파티장 표시), 파티장에게만 보이는 내보내기 버튼(나 말고), 떠나기와 닫기. 파티가 없으면 "파티가 없습니다"를 보인다.
 * 줄은 생성기가 최대 인원만큼 만들어(Member<n>Row, Member<n>Text, Member<n>Kick) 줄의 뷰모델(UMmoPartyViewModel의 줄)에 묶는다.
 */
UCLASS(Abstract)
class UMmoPartyWidget : public UMmoScreenWidget
{
	GENERATED_BODY()

public:
	/** 뷰모델의 필드를 이 화면의 위젯에 묶는다(MMO_BIND: 지금 값을 넣고, 필드가 알릴 때마다 세터가 불림). 다시 부르면 다시 묶는다. */
	void Bind(UMmoPartyViewModel& Model);
	void Bind(UMmoPartyRowViewModel& Model, int32 Index);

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
