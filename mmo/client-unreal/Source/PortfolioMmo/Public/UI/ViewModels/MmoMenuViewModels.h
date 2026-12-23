#pragma once

#include "CoreMinimal.h"
#include "Components/SlateWrapperTypes.h"
#include "UiCore/PopupQueue.h"
#include "UI/ViewModels/MmoViewModel.h"
#include "MmoMenuViewModels.generated.h"

namespace portfolio::mmo
{
	class Packet;
}

/**
 * 예·아니요를 묻는 팝업. 확인 창은 하나라서, 떠 있는 동안 온 물음(파티 초대, 조작 안내)은 대기열(UiCore::FPopupQueue)에 서고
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

public:
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText Message;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText YesLabel;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText NoLabel;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	ESlateVisibility NoVisibility = ESlateVisibility::Visible;

private:

	UiCore::FPopupQueue Queue;
	TMap<int32, FRequest> Requests;
};

/** 1부터 받은 최대까지의 수를 고르는 팝업. 떨어뜨리기(33), 상점(37), 창고(75)가 쓴다. */
UCLASS()
class PORTFOLIOMMO_API UMmoQuantityViewModel : public UMmoViewModel
{
	GENERATED_BODY()

public:
	virtual void Refresh(UMmoSession& InSession) override {}

	/** 제목, 최대(1 이상), 확인을 눌렀을 때 할 일로 창을 연다. 수는 1에서 시작한다. 하나의 값(골드)이 있으면 합계를 보인다. */
	void Ask(const FText& InTitle, int32 InMax, TFunction<void(int32)> InOnChosen, uint32 InUnitPrice = 0);

	void Change(int32 Delta);

	/** 칸에 직접 쓴 글. 최대를 넘으면 최대로 고치고, 비었거나 0이면 칸을 떠날 때(Settle) 1로 고친다. */
	void Type(const FText& Typed);
	void Settle();

	/** 창을 닫은 뒤에 고른 수를 넘긴다. */
	void Ok();
	void Cancel();

	int32 Maximum() const { return Max; }

private:
	void Show();

public:
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText Title;

	/** 고른 수. 직접 고쳐 쓰는 칸의 글이다. */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText Value;

	/** "/ 최대". */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText MaxText;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText Total;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	ESlateVisibility TotalVisibility = ESlateVisibility::Collapsed;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	bool bCanDecrease = false;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	bool bCanIncrease = false;

private:

	int32 Current = 1;
	int32 Max = 1;
	uint32 UnitPrice = 0;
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

public:
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText Penalty;

	/** 무법자는 마을 밖에서 부활하므로 글이 다르다(44). */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText ReviveLabel;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	bool bReviveWaiting = false;
};

/** 설정 창: 기기에 남기는 설정(77)의 줄과 시연 표시(30)의 줄. 음량은 밀고, 나머지는 좌우로 넘기거나 켜고 끈다. 바로 적용해 기기에 남긴다. */
UCLASS()
class PORTFOLIOMMO_API UMmoSettingsViewModel : public UMmoViewModel
{
	GENERATED_BODY()

public:
	virtual void Refresh(UMmoSession& InSession) override;

	/** 음량(0–1)을 바로 적용한다. 미는 동안 기기에 쓰지 않고, 손을 떼면 Save가 쓴다. */
	void SetEffectVolume(float Volume);
	void SetMusicVolume(float Volume);
	void Save();

	/** 좌우 화살표: Direction(±1) 쪽 다음 값. */
	void StepQuality(int32 Direction);
	void StepResolution(int32 Direction);
	void StepFrameCap(int32 Direction);
	void ToggleLanguage();
	void ToggleShake();
	void ToggleStats();

private:
	/** 설정을 바꾼 뒤: 바로 적용하고 기기에 남기고 글을 고친다. */
	void Changed();
	void Show(const UMmoSession& InSession);

public:
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	float EffectVolume = 0.0f;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText EffectVolumeText;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	float MusicVolume = 0.0f;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText MusicVolumeText;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText QualityText;

	/** 3D 장면의 해상도 배율. 품질을 고르면 그 단계의 값이 된다. */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText ResolutionText;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText FrameText;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText LanguageText;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	bool bShake = false;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText ShakeText;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	bool bStats = false;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText StatsText;

private:

	/** 마지막으로 채운 언어의 판과 시연 표시. 같으면 다시 채우지 않는다(설정의 값은 이 뷰모델의 명령만 바꾼다). */
	uint32 ShownLanguage = MAX_uint32;
	bool bShownStats = false;
};
