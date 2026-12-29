#pragma once

#include "CoreMinimal.h"
#include "CommonButtonBase.h"
#include "MmoButtonWidget.generated.h"

class UImage;
class USizeBox;
class UTexture2D;
class UTextBlock;

/**
 * 모든 화면이 쓰는 공용 버튼(WBP_Button의 기반). CommonUI의 버튼(UCommonButtonBase)이다: 누르기와 바탕은 그 안의 버튼이 맡고, 여기는 라벨·아이콘·키 표시만 둔다.
 * 모양(색, 글꼴, 높이)은 위젯 생성기의 스타일 표가 정한다. 바탕은 생성기가 만든 버튼 스타일 에셋(UI/Styles/BS_*)이고, 공용 모양이 아닌 버튼만 놓일 때 다른 에셋을 받는다(SetLook).
 *   - 최소 높이: 터치 기기에서는 손가락으로 누를 크기(MinHeightTouch), PC에서는 마우스의 크기(MinHeightPointer).
 *   - 키 표시: PC에서 단축키를 오른쪽 위에 붙일 자리(KeyHint. 비면 감춤. 키는 backlog 89의 키 표가 붙임).
 *   - 기다림: 요청의 답을 기다리는 동안 누를 수 없게 한다(SetWaiting).
 *   - 아이콘(SetIcon): 퀵슬롯처럼 아이콘을 보이는 버튼. 그림이 없으면 이름의 첫 글자를 크게 쓴 글자 아이콘이다(73).
 *     생성기가 Icon을 정해 두면(메뉴 버튼. 100) 라벨 대신 그 그림을 보이고 정사각형이다.
 *   - 터치 기기에서만 보임(bTouchOnly): 공격·상호작용·대상 고르기·강제 공격 버튼처럼 PC에는 키가 있는 버튼.
 * 누른 손가락은 터치 나눔(UiCore::FTouchOwners)에서 버튼의 것이 되어 카메라로 가지 않는다. 눌렸다는 신호는 기반 클래스의 OnClicked()다.
 */
UCLASS(Abstract)
class PORTFOLIOMMO_API UMmoButtonWidget : public UCommonButtonBase
{
	GENERATED_BODY()

public:
	UMmoButtonWidget(const FObjectInitializer& ObjectInitializer);

	void SetLabel(const FText& InLabel);
	void SetKeyHint(const FText& InKeyHint);
	/** 퀵슬롯 번호는 아이템 수량의 맞은편에 표시한다. */
	void SetSlotKey(const FText& Hint);
	/** 정사각형 HUD 칸에서만 아이콘을 테두리까지 넓힌다. */
	void SetHudSlotKey(const FText& Hint, float Inset = 6.f);
	/** 위쪽 메뉴의 단축키는 문장 아래의 명판에 둔다. */
	void SetMenuKey(const FText& Hint);

	/** 왼쪽에 번호 장식이 있는 칸에서 제목과 설명을 위아래로 놓는다. */
	void SetRowLabel(const FText& Title, const FText& Detail);
	/** 제목과 설명을 따로 넣는 칸(캐릭터 선택의 칸). 둘로 SetRowLabel을 부른다. */
	void SetRowTitle(const FText& InTitle) { RowTitle = InTitle; SetRowLabel(RowTitle, RowDetail); }
	void SetRowDetail(const FText& InDetail) { RowDetail = InDetail; SetRowLabel(RowTitle, RowDetail); }

	/** 답을 기다리는 동안 true. 누를 수 없고 흐리게 보인다. */
	void SetWaiting(bool bInWaiting);

	/** 지금 누를 수 있는 일인가(입을 수 없는 장비의 입기 버튼은 false). 기다림과 따로 두어, 둘 다 풀려야 누를 수 있다. */
	void SetAllowed(bool bInAllowed);

	/** 고른 것(캐릭터 칸, 직업, 켜진 자동 사냥)을 스타일의 고른 바탕으로 보인다. 누른다고 스스로 고른 것이 되지는 않는다(뷰모델이 정함). */
	void SetSelected(bool bInSelected);

	/** 아이콘 칸의 그림만 바꾼다(라벨은 건드리지 않음). 뷰모델이 그림과 라벨을 따로 넣을 때 쓴다. 그림이 없으면 라벨을 글자 아이콘의 크기로 쓴다. */
	void SetShownIcon(UTexture2D* Texture);

	/** 글 왼쪽에 그림을 놓는다(스킬 창의 칸). 글은 그 옆에서 왼쪽으로 맞춘다. */
	void SetSideIcon(UTexture2D* Texture);

	/** 옆에 그림이 있는 버튼(SetSideIcon)의 이름 아래에 작은 글을 둔다. */
	void SetSideNote(const FText& Note);

	/** 그림(아이콘 표의 줄)을 보이고, 없으면 Name의 첫 글자를 IconLetterSize로 쓴다. Name이 비면 빈 칸이다. */
	void SetIcon(UTexture2D* Texture, const FText& Name);

	/** 생성기가 이 버튼의 바탕을 정한다(101: 주·위험 버튼, HUD의 원형 행동 버튼, 바탕 없는 메뉴 아이콘). 정하지 않으면 공용 모양(BS_Button)이다. */
	void SetLook(TSubclassOf<UCommonButtonStyle> Look) { Style = Look; }

	UPROPERTY(EditAnywhere)
	FText Label;

	/** 라벨의 Strings 키(74). 있으면 실행 중에 그 문장으로 라벨을 채운다(Label은 디자인 화면에서만 보임). */
	UPROPERTY(EditAnywhere)
	FString LabelKey;

	/** LabelKey의 문장으로 라벨을 다시 채운다(언어가 바뀜). */
	void RefreshText();

	UPROPERTY(EditAnywhere)
	FText KeyHint;

	/** 생성기가 정해 두는 그림(메뉴 버튼. 100). 있으면 라벨(LabelKey의 문장)을 쓰지 않고 이 그림을 보이며, 폭을 높이와 같게 둔다. */
	UPROPERTY(EditAnywhere)
	TObjectPtr<UTexture2D> Icon;

	UPROPERTY(EditAnywhere)
	bool bTouchOnly = false;

	/** 글자 아이콘의 글자 크기(스타일 표). */
	UPROPERTY(EditAnywhere)
	int32 IconLetterSize = 24;

	UPROPERTY(EditAnywhere)
	float MinHeightTouch = 0.0f;

	UPROPERTY(EditAnywhere)
	float MinHeightPointer = 0.0f;

	/** 화면별 큰 제목 버튼만 지정한다. 0은 버튼 원본의 크기를 유지한다. */
	UPROPERTY(EditAnywhere)
	int32 CaptionSize = 0;

	/** 터치 기기이거나 Mac에서 -faketouches로 시험하는 중이다. */
	static bool IsTouchDevice();

protected:
	virtual void NativePreConstruct() override;
	virtual void NativeOnClicked() override;
	virtual FReply NativeOnPreviewMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;

private:
	/** 입력 장치에 맞는 가장 작은 높이. 옆 그림이 버튼의 높이만큼 자리를 쓰므로 글의 왼쪽 여백도 이것으로 정한다. */
	float MinHeight() const;

	bool bWaiting = false;
	bool bAllowed = true;
	FText RowTitle;
	FText RowDetail;

	UPROPERTY()
	TObjectPtr<UTexture2D> ShownIcon;

	/** 뿌리: 최소 크기와 안쪽 여백(내용의 칸)을 가진다. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<USizeBox> Size;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> LabelText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> KeyText;

	/** 아이콘의 그림. SetIcon 전에는 감춰져 있다. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> IconImage;
};
