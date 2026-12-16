#pragma once

#include "CoreMinimal.h"
#include "UI/MmoScreenWidget.h"

#include "MmoItemDetailWidget.generated.h"

class UMmoButtonWidget;
class UMmoItemDetailViewModel;
class UMmoQuickslotBarWidget;

/**
 * 아이템 상세 창(WBP_ItemDetail의 기반, 32). 인벤토리 칸을 누르면 연다. 보이는 것(이름, 등급·필요 레벨·직업·파는 값, 설명, 장비의 능력치 줄과
 * 입을 수 없는 까닭, 아이템에 맞는 버튼, 답을 기다리는 버튼)은 모두 뷰모델(UMmoItemDetailViewModel)의 값이고 바인딩이 넣는다.
 * 여기서는 버튼을 뷰모델의 명령(쓰기, 떨어뜨리기 33, 입기·벗기 34, 강화 35, 퀵슬롯 36)에 잇기만 한다.
 */
UCLASS(Abstract)
class UMmoItemDetailWidget : public UMmoScreenWidget
{
	GENERATED_BODY()

public:
	/** 뷰모델의 필드를 이 화면의 위젯에 묶는다(MMO_BIND: 지금 값을 넣고, 필드가 알릴 때마다 세터가 불림). 다시 부르면 다시 묶는다. */
	void Bind(UMmoItemDetailViewModel& Model);

protected:
	virtual void NativeOnInitialized() override;

private:
	// 바인딩이 값을 넣는 위젯은 블루프린트가 읽을 수 있어야 한다(BlueprintReadOnly). 아니면 위젯 블루프린트의 컴파일이 실패한다.
	UFUNCTION()
	void HandleUseClicked();

	UFUNCTION()
	void HandleDropClicked();

	UFUNCTION()
	void HandleEquipClicked();

	UFUNCTION()
	void HandleEnchantClicked();

	UFUNCTION()
	void HandleCloseClicked();

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UMmoButtonWidget> UseButton;

	/** 물약을 올릴 퀵슬롯의 자리를 고르는 줄(36). */
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UMmoQuickslotBarWidget> SlotBar;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UMmoButtonWidget> DropButton;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UMmoButtonWidget> EquipButton;

	/** 강화 주문서의 강화 버튼(35). */
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UMmoButtonWidget> EnchantButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMmoButtonWidget> CloseButton;

	UPROPERTY()
	TObjectPtr<UMmoItemDetailViewModel> Detail;
};
