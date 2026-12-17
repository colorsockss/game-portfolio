#pragma once

#include "CoreMinimal.h"
#include "UiScreenWidget.h"
#include "MmoSettingsWidget.generated.h"

class UMmoSettingsViewModel;

class UMmoButtonWidget;

/**
 * 설정 창(WBP_Settings의 기반). 게임 중에 Esc나 Android 뒤로 버튼으로 연다. 기기에 남기는 설정(77)과 시연 표시(30)의 줄은
 * UMmoSettingsViewModel의 바인딩이 글(지금 값)을 채우고 누르면 그 뷰모델의 명령을 부른다. 나머지 버튼은 화면 흐름(UMmoUiFlow)의 일(캐릭터 선택, 로그아웃, 조작 안내, 끝내기)이다.
 */
UCLASS(Abstract)
class UMmoSettingsWidget : public UUiScreenWidget
{
	GENERATED_BODY()

public:
	/** 뷰모델의 필드를 이 화면의 위젯에 묶는다(UI_BIND: 지금 값을 넣고, 필드가 알릴 때마다 세터가 불림). 다시 부르면 다시 묶는다. */
	void Bind(UMmoSettingsViewModel& Model);

protected:
	virtual void NativeOnInitialized() override;

private:
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UMmoButtonWidget> EffectVolumeButton;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UMmoButtonWidget> MusicVolumeButton;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UMmoButtonWidget> QualityButton;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UMmoButtonWidget> FrameButton;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UMmoButtonWidget> LanguageButton;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UMmoButtonWidget> ShakeButton;

	/** 시연 표시(프레임, 보이는 캐릭터 수, 지연)를 켜고 끄는 줄. Shipping 빌드에서도 있다. */
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UMmoButtonWidget> StatsButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMmoButtonWidget> QuitButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMmoButtonWidget> CharacterSelectButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMmoButtonWidget> LogOutButton;

	/** 조작 안내 다시 보기(94). */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMmoButtonWidget> GuideButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMmoButtonWidget> CloseButton;
};
