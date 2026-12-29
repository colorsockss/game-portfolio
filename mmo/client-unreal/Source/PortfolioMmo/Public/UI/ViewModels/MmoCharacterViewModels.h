#pragma once

#include "CoreMinimal.h"
#include "Components/SlateWrapperTypes.h"
#include "UI/ViewModels/MmoViewModel.h"

#include "MmoCharacterViewModels.generated.h"

/** 캐릭터 창(31): 레벨, 경험치, 능력치와 성향(44), 가진 펫과 부르기·넣기 버튼(96). */
UCLASS()
class PORTFOLIOMMO_API UMmoCharacterViewModel : public UMmoViewModel
{
	GENERATED_BODY()

public:
	virtual void Refresh(UMmoSession& InSession) override;

	/** 펫을 부르거나 넣는다. */
	void TogglePet();

public:
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText Level;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText Exp;

	/** 경험치 바의 0–1. */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	float ExpRatio = 0.f;

	/** 능력치의 이름과 값. 줄마다 짝이고, 창이 양쪽 끝에 맞춰 놓는다. */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText StatNames;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText StatValues;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText Pet;

	/** 펫이 없으면 버튼을 감춘다. */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	ESlateVisibility PetVisibility = ESlateVisibility::Collapsed;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText PetLabel;

private:

	/** 마지막으로 채운 값. 같으면 다시 채우지 않는다. */
	TArray<uint32> Shown;
};

/** 스킬 창의 스킬 버튼 하나: 이름, 보임(직업의 스킬이 버튼보다 적으면 감춤), 고른 것인지. 값은 UMmoSkillsViewModel이 넣는다. */
UCLASS()
class PORTFOLIOMMO_API UMmoSkillCellViewModel : public UMmoViewModel
{
	GENERATED_BODY()

public:
	void Show(const FText& InLabel, const FText& InNote, UTexture2D* InIcon, bool bInSelected, bool bLearned);
	void Hide();

public:
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText Label;

	/** 이름 아래의 글: 배우는 레벨. */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText Note;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	TObjectPtr<UTexture2D> Icon;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	ESlateVisibility Visibility = ESlateVisibility::Collapsed;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	bool bSelected = false;

	/** 배우지 않은 스킬은 흐리다. */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	float Opacity = 1.0f;
};

/**
 * 스킬 창(36): 직업의 스킬 버튼(배운 것과 아직 배우지 않은 것 모두), 고른 스킬의 설명과 안내 글.
 * 배운 스킬을 고른 채 퀵슬롯의 자리를 고르면 SetQuickslot을 보내고, 비우기를 누른 뒤 고르면 그 자리를 비운다. 퀵슬롯의 줄은 HUD와 같은 칸(UMmoQuickslotsViewModel)이다.
 */
UCLASS()
class PORTFOLIOMMO_API UMmoSkillsViewModel : public UMmoViewModel
{
	GENERATED_BODY()

public:
	/** 스킬 버튼의 수(생성기가 이만큼 만든다). 직업의 스킬이 이보다 많으면 뒤의 것은 보이지 않는다. */
	static constexpr int32 CellCount = 8;

	virtual void Refresh(UMmoSession& InSession) override;

	const TArray<TObjectPtr<UMmoSkillCellViewModel>>& GetCells() const { return Cells; }

	/** 창을 열 때: 첫 스킬을 고르고 비우기를 끈다. */
	void Open();
	void Pick(int32 Index);
	void ToggleClear();

	/** 퀵슬롯의 자리를 골랐다. 배우지 않은 스킬은 보내지 않는다(안내 글이 이미 "배우지 않은 스킬"이다). */
	void PickSlot(int32 Slot);

public:
	/** 고른 스킬의 이름. */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText Name;

	/** 고른 스킬의 큰 그림과 이름 아래의 마나·쿨다운. */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	TObjectPtr<UTexture2D> Picture;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText Cost;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText Detail;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText Hint;

private:

	UPROPERTY()
	TArray<TObjectPtr<UMmoSkillCellViewModel>> Cells;

	/** 버튼마다의 스킬(직업의 스킬, 번호 차례). */
	TArray<uint32> SkillIds;
	int32 Selected = 0;

	/** 비우기를 누른 뒤 자리를 고르는 중이다. */
	bool bClearing = false;

	/** 마지막으로 채운 값(직업, 레벨, 배운 스킬의 판, 언어, 고른 것, 비우는 중). */
	TArray<uint32> Shown;
};
