#pragma once

#include "CoreMinimal.h"
#include "Components/SlateWrapperTypes.h"
#include "Styling/SlateColor.h"
#include "UI/ViewModels/MmoViewModel.h"

#include "MmoItemDetailViewModel.generated.h"

class UMmoUiManager;

/**
 * 아이템 상세 창(32)의 뷰모델. 인벤토리 칸(또는 입은 장비의 칸. 34) 하나를 가리키고, 무엇을 보일지는 MmoScreen::ItemDetail이 정한다:
 * 이름(등급의 색), 등급·필요 레벨·직업·파는 값, 설명, 장비의 능력치 줄(입은 것과의 비교)과 입을 수 없는 까닭, 아이템에 맞는 버튼.
 * 쓰기·떨어뜨리기(33)·입기와 벗기(34)는 답(RequestResult)이 올 때까지 그 버튼을 기다림으로 둔다. 떨어뜨리기는 확인 팝업을 띄우고 겹친 아이템이면
 * 수량 입력을 거친다. 칸이 비거나 다른 아이템이 되면 창을 닫는다.
 */
UCLASS()
class PORTFOLIOMMO_API UMmoItemDetailViewModel : public UMmoViewModel
{
	GENERATED_BODY()

public:
	/** 그 칸을 가리킨다. 칸에 아이템이 없으면 false이고 창을 열지 않는다. */
	bool Show(UMmoSession& Session, uint32 InSlotIndex, bool bInEquipment);

	virtual void Refresh(UMmoSession& Session) override;

	/** 쓰기. 펫이 있는 채로 다른 펫의 아이템이면 먼저 묻는다(96). */
	void Use();

	/** 떨어뜨리기(33): 확인 팝업, 겹친 아이템이면 수량 입력. */
	void Drop();

	/** 입기, 입은 것이면 벗기(34). */
	void Equip();

	/** 이 강화 주문서로 강화 창을 연다(35). */
	void OpenEnchant();

	/** 퀵슬롯의 그 자리에 이 물약을 올린다(36). 퀵슬롯은 서버의 Quickslots가 오면 바뀐다. */
	void SetQuickslot(int32 Index);

	void Close();

private:
	/** 답을 기다리는 요청의 종류. */
	enum class EPending : uint8
	{
		None,
		Use,
		Drop,
		Equip,
	};

	void SendDrop(uint32 Count);
	void Wait(EPending Kind);

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	FText Name;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	FSlateColor NameColor;

	/** 등급, 필요 레벨, 직업, 파는 값의 줄. */
	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	FText Info;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	FText Description;

	/** 장비의 능력치 줄(입지 않은 것은 입은 것과의 비교). */
	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	FText Stats;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	ESlateVisibility StatsVisibility = ESlateVisibility::Collapsed;

	/** 입을 수 없는 까닭(붉은 글). */
	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	FText Warning;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	ESlateVisibility WarningVisibility = ESlateVisibility::Collapsed;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	ESlateVisibility UseVisibility = ESlateVisibility::Collapsed;

	/** 물약을 올릴 퀵슬롯의 자리를 고르는 줄과 그 제목(36). */
	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	ESlateVisibility QuickslotVisibility = ESlateVisibility::Collapsed;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	ESlateVisibility DropVisibility = ESlateVisibility::Collapsed;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	ESlateVisibility EnchantVisibility = ESlateVisibility::Collapsed;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	ESlateVisibility EquipVisibility = ESlateVisibility::Collapsed;

	/** 입기 또는 벗기. */
	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	FText EquipLabel;

	/** 입을 수 있다(입은 것이면 늘 참). 거짓이면 버튼을 누를 수 없다. */
	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	bool bEquipAllowed = true;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	bool bUseWaiting = false;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	bool bDropWaiting = false;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	bool bEquipWaiting = false;

	/** 가리키는 칸이 있다(창이 열려 있음). */
	bool bShown = false;
	uint32 SlotIndex = 0;
	bool bEquipment = false;
	uint32 ItemId = 0;

	/** 답을 기다리는 요청의 번호. 0이면 없음. */
	uint32 PendingRequest = 0;

	/** 펫을 바꾸는 확인 팝업에서 예를 눌러 쓰는 중이다(96). */
	bool bConfirmedPet = false;

	/** 마지막으로 옮긴 인벤토리의 판, 언어, 내 레벨(입을 수 있는지가 달라짐). */
	uint32 ShownVersion = MAX_uint32;
	uint32 ShownLanguage = MAX_uint32;
	uint32 ShownLevel = MAX_uint32;
};
