#pragma once

#include "CoreMinimal.h"
#include "Components/SlateWrapperTypes.h"
#include "Screen/PopupQueue.h"
#include "UI/ViewModels/MmoViewModel.h"
#include "MmoMenuViewModels.generated.h"

namespace portfolio::mmo
{
	class Packet;
}

/**
 * 예·아니요를 묻는 팝업. 확인 창은 하나라서, 떠 있는 동안 온 물음(파티 초대, 조작 안내)은 대기열(MmoScreen::FPopupQueue)에 서고
 * 앞의 것에 답한 뒤에 보인다. 뒤에 온 물음이 떠 있는 물음의 글과 할 일을 덮지 않는다.
 */
UCLASS()
class PORTFOLIOMMO_API UMmoConfirmViewModel : public UMmoViewModel
{
	GENERATED_BODY()

public:
	virtual void Refresh(UMmoSession& InSession) override {}

	/** 물음을 세우고 번호를 준다. 떠 있는 물음이 없으면 바로 보인다. NoKey가 없으면 버튼 하나의 알림 창이다(조작 안내 94). */
	int32 Ask(const FText& InMessage, TFunction<void()> OnYes, TFunction<void()> OnNo, const TCHAR* YesKey, const TCHAR* NoKey);

	/** 떠 있는 물음에 답한다. 다음 물음을 보이거나 창을 닫은 뒤에 할 일을 부른다(할 일이 다른 화면을 여닫아도 이 팝업이 그 위에 남지 않게). */
	void Answer(bool bYes);

	/** 답 없이 떠 있는 물음을 내린다(뒤로 가기). */
	void Dismiss();

	/** 그 번호의 물음을 어디에 서 있든 뺀다(만료된 초대). */
	void Remove(int32 Id);

	/** 창이 밖에서 닫혔다(사망, 로그아웃): 남은 물음을 모두 버린다. */
	void Clear();

private:
	struct FRequest
	{
		FText Message;
		TFunction<void()> OnYes;
		TFunction<void()> OnNo;
		FString YesKey;
		FString NoKey;
	};

	/** 맨 앞의 물음을 보인다. 없으면 창을 닫는다. */
	void Show();

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	FText Message;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	FText YesLabel;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	FText NoLabel;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	ESlateVisibility NoVisibility = ESlateVisibility::Visible;

	MmoScreen::FPopupQueue Queue;
	TMap<int32, FRequest> Requests;
};

/** 1부터 받은 최대까지의 수를 고르는 팝업. 떨어뜨리기(33), 상점(37), 창고(75)가 쓴다. */
UCLASS()
class PORTFOLIOMMO_API UMmoQuantityViewModel : public UMmoViewModel
{
	GENERATED_BODY()

public:
	virtual void Refresh(UMmoSession& InSession) override {}

	/** 제목, 최대(1 이상), 확인을 눌렀을 때 할 일로 창을 연다. 수는 1에서 시작한다. */
	void Ask(const FText& InTitle, int32 InMax, TFunction<void(int32)> InOnChosen);

	void Change(int32 Delta);

	/** 창을 닫은 뒤에 고른 수를 넘긴다. */
	void Ok();
	void Cancel();

	int32 Maximum() const { return Max; }

private:
	void Show();

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	FText Title;

	/** "고른 수 / 최대". */
	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	FText Value;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	bool bCanDecrease = false;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	bool bCanIncrease = false;

	int32 Current = 1;
	int32 Max = 1;
	TFunction<void(int32)> OnChosen;
};

/**
 * 사망 화면: 사망 페널티(45)로 잃은 경험치와 떨어뜨린 아이템(이름, 수량, 강화 수치), 부활 버튼.
 * 부활은 Revive를 보내고 답이 올 때까지 누를 수 없다(부활의 ActionFailed가 오면 다시 누를 수 있음).
 */
UCLASS()
class PORTFOLIOMMO_API UMmoDeathViewModel : public UMmoViewModel
{
	GENERATED_BODY()

public:
	virtual void Start() override;
	virtual void Refresh(UMmoSession& InSession) override {}

	/** 화면이 뜰 때: 부활 버튼을 풀고 잃은 것을 채운다. */
	void Open();
	void Revive();

private:
	void HandlePacket(const portfolio::mmo::Packet& Packet);
	void ShowPenalty();

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	FText Penalty;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	bool bReviveWaiting = false;
};

/** 설정 창: 기기에 남기는 설정(77)의 줄과 시연 표시(30)의 줄. 버튼을 누를 때마다 다음 값으로 돌리고, 바로 적용해 기기에 남긴다. */
UCLASS()
class PORTFOLIOMMO_API UMmoSettingsViewModel : public UMmoViewModel
{
	GENERATED_BODY()

public:
	virtual void Refresh(UMmoSession& InSession) override;

	void NextEffectVolume();
	void NextMusicVolume();
	void NextQuality();
	void NextFrameCap();
	void ToggleLanguage();
	void ToggleShake();
	void ToggleStats();

private:
	/** 설정을 바꾼 뒤: 바로 적용하고 기기에 남기고 글을 고친다. */
	void Changed();
	void Show(const UMmoSession& InSession);

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	FText EffectVolumeLabel;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	FText MusicVolumeLabel;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	FText QualityLabel;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	FText FrameLabel;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	FText LanguageLabel;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	FText ShakeLabel;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	FText StatsLabel;

	/** 마지막으로 채운 언어의 판과 시연 표시. 같으면 다시 채우지 않는다(설정의 값은 이 뷰모델의 명령만 바꾼다). */
	uint32 ShownLanguage = MAX_uint32;
	bool bShownStats = false;
};
