#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "MmoLoginWidget.generated.h"

class UEditableTextBox;
class UMmoButtonWidget;
class UMmoLoginViewModel;
class UTextBlock;

/**
 * 로그인 화면(WBP_Login의 기반). 아이디 칸의 글을 UMmoLoginViewModel의 로그인에 넘긴다. 상태 줄, 버튼의 기다림, 아이디 칸에 넣을 글은
 * 그 뷰모델의 바인딩이 채운다.
 */
UCLASS(Abstract)
class UMmoLoginWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;

private:
	UFUNCTION()
	void HandleLoginIdCommitted(const FText& Text, ETextCommit::Type CommitMethod);

	void LogIn();

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UEditableTextBox> LoginIdBox;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UMmoButtonWidget> LogInButton;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UTextBlock> StatusText;

	UPROPERTY()
	TObjectPtr<UMmoLoginViewModel> ViewModel;
};
