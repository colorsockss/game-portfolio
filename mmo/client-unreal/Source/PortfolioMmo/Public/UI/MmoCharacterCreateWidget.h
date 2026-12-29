#pragma once

#include "CoreMinimal.h"
#include "UiScreenWidget.h"
#include "MmoCharacterCreateWidget.generated.h"

class UEditableTextBox;
class UMmoButtonWidget;
class UMmoCharacterCreateViewModel;
class UTextBlock;

/**
 * 캐릭터 만들기(WBP_CharacterCreate의 기반, 캐릭터 선택 위의 팝업). 이름 칸의 글을 UMmoCharacterCreateViewModel의 만들기에 넘긴다.
 * 고른 직업, 체험 캐릭터 버튼, 상태 줄, 버튼의 기다림은 그 뷰모델의 바인딩이 채운다.
 */
UCLASS(Abstract)
class UMmoCharacterCreateWidget : public UUiScreenWidget
{
	GENERATED_BODY()

public:
	/** 뷰모델의 필드를 이 화면의 위젯에 묶는다(UI_BIND: 지금 값을 넣고, 필드가 알릴 때마다 세터가 불림). 다시 부르면 다시 묶는다. */
	void Bind(UMmoCharacterCreateViewModel& Model);

	/** 고른 직업의 특성 바와 스킬 그림을 채운다. */
	void ShowClass(int32 Class);

	static constexpr int32 TraitCount = 4;
	static constexpr int32 SkillCount = 6;

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

private:
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UEditableTextBox> NameBox;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UMmoButtonWidget> KnightButton;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UMmoButtonWidget> MageButton;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UMmoButtonWidget> ArcherButton;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UMmoButtonWidget> CreateButton;

	/** 체험 캐릭터(94. 레벨 20)를 고른다. 서버가 만들 수 있다고 알렸을 때만 보인다. */
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UMmoButtonWidget> DemoButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMmoButtonWidget> CancelButton;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UTextBlock> StatusText;

	UPROPERTY()
	TObjectPtr<UMmoCharacterCreateViewModel> ViewModel;
};
