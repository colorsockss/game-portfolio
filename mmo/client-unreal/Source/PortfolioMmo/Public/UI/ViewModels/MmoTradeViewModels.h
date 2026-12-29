#pragma once

#include "CoreMinimal.h"
#include "Components/SlateWrapperTypes.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateColor.h"
#include "UI/ViewModels/MmoViewModel.h"

#include "MmoTradeViewModels.generated.h"

class UMmoItemSlotViewModel;

namespace MmoScreen
{
	struct FEnchantChoice;
}

namespace portfolio::mmo
{
	class Packet;
}

/** 제작과 강화의 결과를 원진 아래의 띠로 잠깐 보인다: 크게 나타나 제 크기로 줄고, 잠시 뒤 사라진다. */
UCLASS()
class PORTFOLIOMMO_API UMmoBandViewModel : public UMmoViewModel
{
	GENERATED_BODY()

public:
	void Show(const FText& InText, const FLinearColor& InColor, const FSlateBrush& InBroken = FSlateNoResource());
	void Hide();
	virtual void Refresh(UMmoSession& InSession) override;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText Text;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FSlateColor Color = FSlateColor(FLinearColor::White);

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	float Opacity = 0.0f;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	float Scale = 1.0f;

	/** 결과가 나온 뒤 지난 시간(초). 원진 위에서 터지는 빛이 쓴다. 다 지나면 멈춘다. */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	float Age = 100.0f;

	/** 실패해 부서진 장비의 그림. 부서지지 않았으면 비어 있다. */
	UPROPERTY()
	FSlateBrush Broken;

private:
	double ShownAt = -100.0;
};

/**
 * 창고 창(75): 창고의 칸. 내 가방의 칸은 가방 창과 같은 뷰모델(UMmoInventoryViewModel의 칸)을 쓴다.
 * 칸을 누르면 찾거나 맡긴다. 겹친 것은 수량 입력을 거치고, 답을 기다리는 동안에는 보내지 않는다.
 */
UCLASS()
class PORTFOLIOMMO_API UMmoStorageViewModel : public UMmoRequestViewModel
{
	GENERATED_BODY()

protected:
	virtual void RefreshView(UMmoSession& InSession) override;

public:
	const TArray<TObjectPtr<UMmoItemSlotViewModel>>& GetSlots() const { return Slots; }

	/** 창을 열 때: 기다리던 요청을 잊는다. */
	void Open();

	/** 창고 칸을 찾거나(bWithdraw) 가방 칸을 맡긴다. 빈 칸이면 하는 일이 없다. */
	void Move(bool bWithdraw, uint32 Slot);

private:
	UPROPERTY()
	TArray<TObjectPtr<UMmoItemSlotViewModel>> Slots;

	uint32 ShownVersion = MAX_uint32;
	uint32 ShownLanguage = MAX_uint32;
};

/**
 * 상점 창(37): 사기 목록(내 직업이 쓸 것 먼저, 다른 직업의 것은 뒤에 어둡게)과 팔 가방 칸, 고른 것의 설명과 값, 내 골드, 사기·팔기 버튼.
 * 목록의 차례와 고른 것으로 할 수 있는 일은 MmoScreen::ShopGoods·ShopBuy·ShopSell이 정한다. 파는 칸은 고른 표시가 가방 창에 남지 않게 따로 만든다.
 */
UCLASS()
class PORTFOLIOMMO_API UMmoShopViewModel : public UMmoRequestViewModel
{
	GENERATED_BODY()

protected:
	virtual void RefreshView(UMmoSession& InSession) override;

public:
	UMmoShopViewModel();

	/** 고른 것의 큰 칸. */
	UMmoItemSlotViewModel& GetPicture() const { return *Picture; }

	const TArray<TObjectPtr<UMmoItemSlotViewModel>>& GetBuyEntries() const { return BuyEntries; }
	const TArray<TObjectPtr<UMmoItemSlotViewModel>>& GetSellEntries() const { return SellEntries; }

	/** 창을 열 때: 이전에 고른 팔 칸을 잊고, 내 직업에 맞춰 상품을 늘어놓고 첫 상품을 고른다. */
	void Open();

	void PickBuy(uint32 ItemId);
	void PickSell(uint32 Slot);

	/** 고른 것을 사거나 판다. 여럿을 고를 수 있으면 수량 입력을, 되살 수 없는 것을 팔면 확인 팝업을 거친다. */
	void Act();

public:
	/** 고른 것의 이름(등급의 색). 고르지 않았으면 고르라는 글이다. */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText Name;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FSlateColor NameColor;

	/** 등급·필요 레벨·직업, 능력치와 입은 것과의 차이, 설명, 값. */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText Info;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText Gold;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText ActLabel;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	bool bActAllowed = false;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	bool bActWaiting = false;

private:
	void Send(uint32 Count);

	UPROPERTY()
	TArray<TObjectPtr<UMmoItemSlotViewModel>> BuyEntries;

	UPROPERTY()
	TArray<TObjectPtr<UMmoItemSlotViewModel>> SellEntries;

	/** 고른 것: 사기 목록의 아이템 번호(bBuying), 또는 팔 인벤토리 칸. 고르지 않았으면 Selected가 음수다. */
	bool bBuying = true;
	int64 Selected = -1;
	uint32 ShownVersion = MAX_uint32;
	uint32 ShownLanguage = MAX_uint32;

	UPROPERTY()
	TObjectPtr<UMmoItemSlotViewModel> Picture;
};

/**
 * 제작 화면(48): 갈래와 조건으로 거른 제작법 목록, 고른 제작법의 결과(능력치, 등급의 확률), 재료와 얻는 곳, 만들 수량.
 * 여러 개를 만들면 하나가 끝날 때마다 다음 Craft를 보낸다. 서버는 한 번에 하나씩 만들고, 창을 닫아도 이어진다.
 */
UCLASS()
class PORTFOLIOMMO_API UMmoCraftViewModel : public UMmoRequestViewModel
{
	GENERATED_BODY()

public:
	virtual void Start() override;

	/** 창을 열 때: 만드는 중이면 그것을, 아니면 지금 만들 수 있는 첫 제작법을 고른다. */
	void Open();
	void Pick(int32 Index);

	/** 목록의 갈래(MmoScreen::ERecipeTab의 차례)와 조건. */
	void PickTab(int32 InTab);
	void ToggleReady();
	void ToggleMine();

	/** 만들 수량. 만들 수 있는 횟수를 넘지 않는다. */
	void AddCount(int32 By);
	void MaxCount();

	/** 정한 수량을 만든다. 만드는 중이면 지금 것까지만 만든다. */
	void Act();

	UMmoBandViewModel& GetBand() const { return *Band; }

	UMmoCraftViewModel();

protected:
	virtual void RefreshView(UMmoSession& InSession) override;

private:
	void HandlePacket(const portfolio::mmo::Packet& Packet);
	void Send();
	/** 고른 제작법을 만들 수 있는 횟수. */
	int32 Times() const;

public:
	/** 거른 제작법(UMmoItemSlotViewModel. SlotIndex가 제작법의 차례). 구성이 바뀔 때만 알린다. */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	TArray<TObjectPtr<UObject>> Recipes;

	/** 고른 제작법의 재료(UMmoItemSlotViewModel). */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	TArray<TObjectPtr<UObject>> Materials;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	int32 Tab = 0;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	bool bReadyOnly = false;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	bool bMineOnly = false;

	/** 조건에 맞는 제작법이 없을 때의 글. */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText Empty;

	/** 내 골드. */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText Gold;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText Result;

	/** 결과의 필요 레벨·직업. */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText Detail;

	/** 능력치(장비는 일반 등급의 것)와 입은 것과의 차이, 또는 물약의 설명. */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText Stats;

	/** 일반·고급·희귀·영웅의 확률. 등급이 정해진 것(물약)이면 비어 있다. */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	TArray<FText> Grades;

	/** 고른 제작법으로 만드는 것의 그림. 고르지 않았으면 그리지 않는 브러시다. */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FSlateBrush Picture;

	/** 만들 수 없는 까닭. */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText Notice;

	/** 정한 수량에 드는 골드와 시간. */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText Cost;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FSlateColor CostColor = FSlateColor(FLinearColor::White);

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText Time;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	int32 Count = 1;

	/** 내 제작의 진행. HUD의 진행 막대는 창에 가려 이 창 안에서도 보인다. */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	ESlateVisibility WorkVisibility = ESlateVisibility::Hidden;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	float WorkPercent = 0.0f;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText ActLabel;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	bool bActAllowed = false;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	bool bActWaiting = false;

private:
	/** 끊긴 뒤 다시 들어왔을 때 남은 개수를 버리는지 본다. */
	friend class FMmoTradeViewModelTest;

	/** 제작법마다 하나. Recipes는 이 가운데 거르고 남은 것이다. */
	UPROPERTY()
	TArray<TObjectPtr<UMmoItemSlotViewModel>> Entries;

	UPROPERTY()
	TArray<TObjectPtr<UMmoItemSlotViewModel>> MaterialPool;

	UPROPERTY()
	TObjectPtr<UMmoBandViewModel> Band;

	/** 고른 제작법의 차례. 고르지 않았으면 음수다. */
	int32 Selected = -1;
	/** 창을 연 뒤 아직 고르지 않았다. 목록의 첫 것을 고르게 한다. */
	bool bPickFirst = false;

	/** 아직 만들 횟수(지금 만드는 것 포함)와 그 제작법. 지금 것이 끝나면 bNextDue가 다음을 보내게 한다. */
	int32 Remaining = 0;
	int32 Making = -1;
	bool bNextDue = false;

	/** 마지막으로 채운 것(인벤토리의 판, 언어, 내 레벨, 제작 중인지). 고른 것이 바뀌면 비운다. */
	TArray<uint32> Shown;
};

/**
 * 강화 화면(35): 대상 목록(가방과 입은 장비의 장비들), 고른 대상의 다음 단계와 확률, 목표 단계.
 * 목표까지 성공할 때마다 다음 Enchant를 보내고, 실패하거나 주문서가 떨어지거나 화면을 닫으면 멈춘다. 깨질 수 있으면 시작할 때 한 번 묻는다.
 * 고른 대상으로 무엇을 할 수 있는지는 MmoScreen::EnchantChoice가 정한다. 결과(EnchantResult)는 창이 닫혀 있어도 받는 대로 꺼내 소리를 튼다.
 */
UCLASS()
class PORTFOLIOMMO_API UMmoEnchantViewModel : public UMmoRequestViewModel
{
	GENERATED_BODY()

public:
	UMmoEnchantViewModel();

protected:
	virtual void RefreshView(UMmoSession& InSession) override;
	virtual void OnSettled() override;

public:
	/** 주문서의 아이템 번호로 창을 연다: 고른 대상과 옛 결과를 잊는다. */
	void Open(uint32 InScrollItemId);
	void Pick(const UMmoItemSlotViewModel& Entry);
	void AddGoal(int32 By);

	/** 목표까지 강화한다. 강화하는 중이면 다음을 보내지 않는다. */
	void Go();
	void Stop();

	UMmoBandViewModel& GetBand() const { return *Band; }

private:
	void Send();
	MmoScreen::FEnchantChoice Choose(UMmoSession& Net) const;

public:
	/** 대상 목록의 항목(UMmoItemSlotViewModel). 목록 위젯의 SetListItems에 묶여, 대상의 구성이 바뀔 때만 알린다. */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	TArray<TObjectPtr<UObject>> Targets;

	/** 고른 장비의 그림. 고르지 않았으면 그리지 않는다. */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FSlateBrush Picture;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FSlateBrush ScrollPicture;

	/** 가진 주문서의 수. */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText Scrolls;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FSlateColor ScrollsColor = FSlateColor(FLinearColor::White);

	/** 고른 장비의 이름. 고르지 않았으면 무엇을 할지의 안내다. */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText Name;

	/** "+5 › +6". */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText Step;

	/** 지금 단계(막대의 찬 칸). 고르지 않았으면 0이다. */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	int32 Level = 0;

	/** 능력치의 이름, 지금 값, 다음 단계의 값(줄마다 하나). */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText StatNames;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText StatsNow;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText StatsNext;

	/** 다음 단계의 성공 확률, 목표까지의 확률. */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText Chance;

	/** 실패하면 사라진다는 경고. */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText Risk;

	/** 목표 단계("+7"). */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText GoalText;

	/** 고른 것이 있어 능력치와 목표를 보인다. */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	ESlateVisibility ChoiceVisibility = ESlateVisibility::Hidden;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText GoLabel;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	bool bGoAllowed = false;

private:

	/** 항목을 다시 쓴다(인벤토리가 바뀔 때마다 새로 만들지 않게). Targets는 이 가운데 앞의 몇 개다. */
	UPROPERTY()
	TArray<TObjectPtr<UMmoItemSlotViewModel>> Pool;

	UPROPERTY()
	TObjectPtr<UMmoBandViewModel> Band;

	uint32 ScrollItemId = 0;

	/** 고른 대상(없으면 SelectedIndex < 0). */
	int32 SelectedIndex = -1;
	bool bSelectedWorn = false;

	/** 막 열어 아직 고르지 않았다. */
	bool bPickFirst = false;

	/** 목표 단계. 지금 단계보다 낮으면 다음 단계로 본다. */
	uint32 Goal = 0;

	/** 목표까지 이어서 강화하는 중인 장비와 그 단계. 그 자리의 것이 이것과 달라지면 멈춘다. */
	bool bRunning = false;
	uint32 RunningItem = 0;
	uint32 RunningEnchant = 0;
	/** 다음 강화를 보낼 때. 0이면 답을 기다리는 중이다. */
	double NextAt = 0.0;
	uint32 ShownVersion = MAX_uint32;
	uint32 ShownLanguage = MAX_uint32;
};
