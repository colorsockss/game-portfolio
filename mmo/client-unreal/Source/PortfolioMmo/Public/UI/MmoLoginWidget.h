#pragma once

#include "CoreMinimal.h"
#include "UI/MmoScreenWidget.h"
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
class UMmoLoginWidget : public UMmoScreenWidget
{
	GENERATED_BODY()

public:
	/** 뷰모델의 필드를 이 화면의 위젯에 묶는다(MMO_BIND: 지금 값을 넣고, 필드가 알릴 때마다 세터가 불림). 다시 부르면 다시 묶는다. */
	void Bind(UMmoLoginViewModel& Model);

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
