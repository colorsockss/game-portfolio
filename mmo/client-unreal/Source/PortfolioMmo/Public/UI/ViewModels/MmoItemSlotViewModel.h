#pragma once

#include "CoreMinimal.h"
#include "Components/SlateWrapperTypes.h"
#include "Styling/SlateBrush.h"
#include "UI/ViewModels/MmoViewModel.h"

#include "MmoItemSlotViewModel.generated.h"

/**
 * 아이템 칸 하나의 뷰모델이자 목록 위젯(UTileView)의 항목(32). 어느 칸을 가리키는지(인벤토리·입은 장비·창고의 칸 번호, 또는 수 없이 그리는 아이템)를
 * 가지고, Refresh가 세션의 모델에서 그 칸을 읽어 보일 값으로 옮긴다. 칸 위젯(WBP_ItemSlot)은 바인딩으로 이 값을 그린다.
 * 인벤토리 창과 뒤의 창(상점 37, 제작 48, 강화 35, 창고 75)이 같은 항목을 쓴다.
 */
UCLASS()
class PORTFOLIOMMO_API UMmoItemSlotViewModel : public UMmoViewModel
{
	GENERATED_BODY()

public:
	/** 가리키는 칸의 번호. 만든 쪽이 한 번 정한다. */
	int32 SlotIndex = 0;

	/** 입은 장비의 칸이다(SlotIndex는 장비 칸 번호. 34). */
	bool bEquipment = false;

	/** 골드의 그림을 가진 항목. */
	static constexpr uint32 GoldItemId = 4001;

	/** 창고의 칸이다(SlotIndex는 창고 칸 번호. 75). */
	bool bStorage = false;

	/** 0이 아니면 칸이 아니라 그 아이템을 수 없이 그린다(상점의 사기 목록. 37). */
	uint32 ItemId = 0;

	/** ItemId와 함께 보일 수(퀘스트의 보상). 0이면 수를 쓰지 않는다. */
	uint32 Amount = 0;

	/** 가리키는 칸을 모델에서 다시 읽는다. 아이템, 수, 언어가 그대로면 아무것도 알리지 않는다. */
	virtual void Refresh(UMmoSession& Session) override;

	/** 목록의 칸을 모두 다시 읽는다. 아직 뷰모델이 없는 창(상점, 제작, 창고)이 모델의 판이 바뀌었을 때 부른다. */
	static void RefreshAll(const TArray<TObjectPtr<UMmoItemSlotViewModel>>& Slots, UMmoSession& Session);

	/** 창이 칸 위에 얹는 표시(상점에서 고른 것, 만들 수 없는 제작법, 입고 있는 장비). 칸의 내용과 따로 바뀐다. */
	void SetPicked(bool bPicked);
	void SetDimmed(bool bDimmed);
	void SetTag(const FText& InTag);

	/** 줄 모양(WBP_ItemRow)에서 칸의 오른쪽에 쓰는 이름과 그 아래의 글(제작법의 만들 수 있는 횟수, 재료의 가진 수). */
	void SetRow(const FText& InName, const FText& InNote, const FLinearColor& InNoteColor);

	/** 지금 보이는 아이템. 빈 칸이면 0이다. */
	uint32 ShownItem() const { return ShownItemId; }

	/** 등급의 이름 색(일반 회색, 고급 초록, 희귀 파랑, 영웅 보라). */
	static FLinearColor GradeColor(int32 Grade);

	/** 칸의 바탕에 곱하는 등급의 색. 이름 색보다 짙어 가운데가 밝은 칸 그림에서 등급이 바로 보인다. */
	static FLinearColor GradeFill(int32 Grade);

public:
	/** 칸의 테두리 색: 등급의 색. 일반 등급과 빈 칸은 어두운 회색이다. */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FLinearColor Grade = FLinearColor(0.045f, 0.047f, 0.054f);

	/** 아이콘 표의 그림. 없으면 IconVisibility가 감춘다. */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FSlateBrush Icon;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	ESlateVisibility IconVisibility = ESlateVisibility::Collapsed;

	/** 그림이 없을 때 쓰는 이름의 첫 글자(73의 글자 아이콘). */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText Letter;

	/** 겹친 수. 겹치지 않는 아이템과 수 없이 그리는 칸은 빈 글이다. */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText CountText;

	/** 강화 단계("+9"). 강화하지 않았으면 빈 글이다. */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText EnchantText;

	/** 스킬북이 가르치는 스킬의 그림(책의 그림은 직업마다 하나라 이것으로 가름). */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FSlateBrush Badge;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	ESlateVisibility BadgeVisibility = ESlateVisibility::Collapsed;

	/** 칸 아래의 짧은 글("입음"). */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText Tag;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText Name;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText Note;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FSlateColor NoteColor = FSlateColor(FLinearColor::White);

	/** 고른 칸의 밝은 테두리. */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	ESlateVisibility PickedVisibility = ESlateVisibility::Collapsed;

	/** 지금 쓸 수 없는 것은 흐리게 보인다. */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	float Opacity = 1.0f;

private:

	/** 마지막으로 옮긴 입력. 같으면 다시 만들지 않는다(아이콘을 다시 찾지 않음). */
	uint32 ShownItemId = MAX_uint32;
	uint32 ShownCount = 0;
	uint32 ShownEnchant = 0;
	uint32 ShownLanguage = MAX_uint32;
};
