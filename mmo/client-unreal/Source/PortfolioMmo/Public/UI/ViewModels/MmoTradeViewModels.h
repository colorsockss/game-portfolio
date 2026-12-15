#pragma once

#include "CoreMinimal.h"
#include "Components/SlateWrapperTypes.h"
#include "Styling/SlateColor.h"
#include "UI/ViewModels/MmoViewModel.h"

#include "MmoTradeViewModels.generated.h"

class UMmoItemSlotViewModel;

/** 글 한 줄: 글, 색, 보임. 줄마다 보이거나 감추고 색을 바꾸는 창(제작의 재료 줄)이 번호를 붙여 여럿 쓴다. */
UCLASS()
class PORTFOLIOMMO_API UMmoLineViewModel : public UMmoViewModel
{
	GENERATED_BODY()

public:
	/** 줄을 보인다. bGood이 거짓이면 모자람의 색이다. */
	void Show(const FText& InText, bool bGood = true);
	void Hide();

private:
	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	FText Text;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	FSlateColor Color = FSlateColor(FLinearColor::White);

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	ESlateVisibility Visibility = ESlateVisibility::Collapsed;
};

/**
 * 창고 창(75): 창고의 칸. 내 가방의 칸은 가방 창과 같은 뷰모델(UMmoInventoryViewModel의 칸)을 쓴다.
 * 칸을 누르면 찾거나 맡긴다. 겹친 것은 수량 입력을 거치고, 답을 기다리는 동안에는 보내지 않는다.
 */
UCLASS()
class PORTFOLIOMMO_API UMmoStorageViewModel : public UMmoViewModel
{
	GENERATED_BODY()

public:
	virtual void Refresh(UMmoSession& InSession) override;

	const TArray<TObjectPtr<UMmoItemSlotViewModel>>& GetSlots() const { return Slots; }

	/** 창을 열 때: 기다리던 요청을 잊는다. */
	void Open();

	/** 창고 칸을 찾거나(bWithdraw) 가방 칸을 맡긴다. 빈 칸이면 하는 일이 없다. */
	void Move(bool bWithdraw, uint32 Slot);

private:
	UPROPERTY()
	TArray<TObjectPtr<UMmoItemSlotViewModel>> Slots;

	uint32 PendingRequest = 0;
	uint32 ShownVersion = MAX_uint32;
};

/**
 * 상점 창(37): 사기 목록(Shops 테이블의 차례)과 고른 것의 이름·값, 내 골드, 사기·팔기 버튼. 팔 칸은 가방 창과 같은 뷰모델을 쓴다.
 * 고른 것으로 무엇을 할 수 있는지는 MmoScreen::ShopBuy·ShopSell이 정한다.
 */
UCLASS()
class PORTFOLIOMMO_API UMmoShopViewModel : public UMmoViewModel
{
	GENERATED_BODY()

public:
	virtual void Refresh(UMmoSession& InSession) override;

	const TArray<TObjectPtr<UMmoItemSlotViewModel>>& GetBuyEntries() const { return BuyEntries; }

	/** 창을 열 때: 이전에 고른 팔 칸을 잊고 첫 상품을 고른다. */
	void Open();

	void PickBuy(uint32 ItemId);
	void PickSell(uint32 Slot);

	/** 고른 것을 사거나 판다. 여럿을 고를 수 있으면 수량 입력을 거친다. */
	void Act();

private:
	void Send(uint32 Count);

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	FText Info;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	FText Gold;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	FText ActLabel;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	bool bActAllowed = false;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	bool bActWaiting = false;

	UPROPERTY()
	TArray<TObjectPtr<UMmoItemSlotViewModel>> BuyEntries;

	/** 고른 것: 사기 목록의 아이템 번호(bBuying), 또는 팔 인벤토리 칸. 고르지 않았으면 Selected가 음수다. */
	bool bBuying = true;
	int64 Selected = -1;
	uint32 PendingRequest = 0;
	uint32 ShownVersion = MAX_uint32;
	uint32 ShownLanguage = MAX_uint32;
};

/**
 * 제작 창(48): 제작법 목록(Recipes의 차례. 장비는 그 종의 일반 등급의 칸)과 고른 제작법의 결과, 줄 일곱(필요 레벨, 재료 셋, 골드, 등급의 확률, 자리 없음).
 * 만들 수 없으면 버튼을 끄고 모자란 줄을 붉게 보인다(서버와 같은 판단 MmoWorld::CheckCraft). 답과 내 제작을 기다리는 동안 누를 수 없다.
 */
UCLASS()
class PORTFOLIOMMO_API UMmoCraftViewModel : public UMmoViewModel
{
	GENERATED_BODY()

public:
	/** 줄의 차례(생성기가 이 차례로 글 위젯에 묶는다). */
	enum ELine { Level, Material0, Material1, Material2, GoldLine, Grades, Room, LineCount };

	virtual void Refresh(UMmoSession& InSession) override;

	/** 칸 항목의 SlotIndex가 제작법의 차례다. */
	const TArray<TObjectPtr<UMmoItemSlotViewModel>>& GetEntries() const { return Entries; }
	const TArray<TObjectPtr<UMmoLineViewModel>>& GetLines() const { return Lines; }

	/** 창을 열 때: 고른 제작법을 잊는다. */
	void Open();
	void Pick(int32 Index);
	void Act();

private:
	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	FText Result;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	bool bActAllowed = false;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	bool bActWaiting = false;

	UPROPERTY()
	TArray<TObjectPtr<UMmoItemSlotViewModel>> Entries;

	UPROPERTY()
	TArray<TObjectPtr<UMmoLineViewModel>> Lines;

	/** 고른 제작법의 차례. 고르지 않았으면 음수다. */
	int32 Selected = -1;
	uint32 PendingRequest = 0;

	/** 마지막으로 채운 것(인벤토리의 판, 언어, 내 레벨, 제작 중인지). 고른 것이 바뀌면 비운다. */
	TArray<uint32> Shown;
};

/**
 * 강화 창(35): 대상 목록(가방과 입은 장비의 장비들), 고른 대상의 다음 단계와 확률, 결과. 깨질 수 있는 단계면 확인 팝업을 거쳐 Enchant를 보낸다.
 * 고른 대상으로 무엇을 할 수 있는지는 MmoScreen::EnchantChoice가 정한다. 결과(EnchantResult)는 창이 닫혀 있어도 받는 대로 꺼내 소리를 튼다.
 */
UCLASS()
class PORTFOLIOMMO_API UMmoEnchantViewModel : public UMmoViewModel
{
	GENERATED_BODY()

public:
	virtual void Refresh(UMmoSession& InSession) override;

	/** 주문서의 아이템 번호로 창을 연다: 고른 대상과 옛 결과를 잊는다. */
	void Open(uint32 InScrollItemId);
	void Pick(const UMmoItemSlotViewModel& Entry);
	void Go();

private:
	void Send();

	/** 대상 목록의 항목(UMmoItemSlotViewModel). 목록 위젯의 SetListItems에 묶여, 대상의 구성이 바뀔 때만 알린다. */
	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	TArray<TObjectPtr<UObject>> Targets;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	FText Info;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	FText Result;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	bool bGoAllowed = false;

	/** 항목을 다시 쓴다(인벤토리가 바뀔 때마다 새로 만들지 않게). Targets는 이 가운데 앞의 몇 개다. */
	UPROPERTY()
	TArray<TObjectPtr<UMmoItemSlotViewModel>> Pool;

	uint32 ScrollItemId = 0;

	/** 고른 대상(없으면 SelectedIndex < 0). */
	int32 SelectedIndex = -1;
	bool bSelectedWorn = false;
	uint32 PendingRequest = 0;
	uint32 ShownVersion = MAX_uint32;
	uint32 ShownLanguage = MAX_uint32;
};
