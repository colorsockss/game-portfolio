#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "FieldNotificationId.h"

#include "MmoChatWidget.generated.h"

class UBorder;
class UEditableTextBox;
class UMmoButtonWidget;
class UMmoChatViewModel;
class UScrollBox;
class UTextBlock;

/**
 * HUD의 채팅창(WBP_Chat의 기반, 41): 채팅의 줄(종류마다 색), 보낼 채널 고르기와 입력 칸. 채널 버튼의 글, 받는 사람 칸의 보임, 두 칸의 안내 글은
 * 뷰모델(UMmoChatViewModel)에 묶여 있고, 줄은 뷰모델이 알릴 때 글 위젯으로 만든다. 입력 칸은 Constants의 길이에서 더 받지 않는다.
 * PC는 Enter(키 표의 채팅)로 입력 칸에 초점을 주고 보내면 초점을 게임으로 돌린다. 터치 기기는 입력 칸을 눌러 연다.
 */
UCLASS(Abstract)
class UMmoChatWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** 뷰모델의 필드를 이 화면의 위젯에 묶는다(MMO_BIND: 지금 값을 넣고, 필드가 알릴 때마다 세터가 불림). 다시 부르면 다시 묶는다. */
	void Bind(UMmoChatViewModel& Model);

	/** 화면 폭이 좁아도 입력줄이 퀵슬롯에 겹치지 않는 간격. */
	UPROPERTY()
	float ChatPointerInset = 0.f;

	/** 입력 칸에 초점을 준다(PC의 Enter). */
	void Focus();

	/** 채널을 귓속말로, 받는 사람을 Name으로 채우고 입력 칸에 초점을 준다(대상 정보창의 귓속말 버튼). */
	void StartWhisper(const FString& Name);

	/** 종류마다의 글 색(주변, 파티, 전체, 귓속말, 시스템. MmoWorld::EChatKind의 차례). 생성기가 스타일 표의 값으로 채운다. */
	UPROPERTY(EditAnywhere, Category = "Chat")
	TArray<FLinearColor> KindColors;

	/** 줄의 글자 크기. 생성기가 스타일 표의 값으로 채운다. */
	UPROPERTY(EditAnywhere, Category = "Chat")
	int32 LineSize = 14;

protected:
	virtual void NativeOnInitialized() override;

private:
	/** 뷰모델의 줄을 글 위젯에 넣고 맨 아래로 내린다(필요한 만큼 만들고 줄이 줄면 감춤). */
	void ShowLines(UObject* Source, UE::FieldNotification::FFieldId Field);

	/** 입력 칸의 글을 보내고 비운다. */
	void Send();

	UFUNCTION()
	void HandleCommitted(const FText& Text, ETextCommit::Type CommitMethod);

	UFUNCTION()
	void HandleChanged(const FText& Text);

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UBorder> Back;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UScrollBox> LinesBox;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UMmoButtonWidget> ChannelButton;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UEditableTextBox> ToBox;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UEditableTextBox> InputBox;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMmoButtonWidget> SendButton;

	UPROPERTY()
	TObjectPtr<UMmoChatViewModel> Chat;

	UPROPERTY()
	TArray<TObjectPtr<UTextBlock>> LineTexts;
};
