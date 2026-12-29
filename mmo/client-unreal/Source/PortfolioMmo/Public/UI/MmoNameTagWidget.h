#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Screen/OverheadVitals.h"

#include "MmoNameTagWidget.generated.h"

class UImage;
class UProgressBar;
class UTextBlock;
class USpacer;
class USizeBox;
class UTexture2D;

/**
 * 개체 머리 위의 이름표 하나(WBP_NameTag의 기반): 상태 이상의 글자 아이콘(기절, 감속), 이름(몬스터는 이름과 레벨), 그 아래 작은 체력 바
 * (플레이어와 몬스터만)와 진행 바(시전 등. 진행 중일 때만), 그 위의 말풍선(주변 채팅. 41).
 * UMmoNameTagLayer가 풀로 돌려쓴다. 길드 등은 그 항목이 더한다. 스스로 하는 일이 없어 위젯의 틱을 끈다(60. 200개면 틱만 0.3 ms).
 */
UCLASS(Abstract, meta = (DisableNativeTick))
class UMmoNameTagWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** 이름과 그 색을 넣는다. 바뀌었을 때만 고친다. */
	void SetName(const FString& Name, const FLinearColor& Color);

	/** 이름 위의 표식(NPC의 역할, 퀘스트). 그림이 없으면 감춘다. 바뀌었을 때만 고친다. */
	void SetMark(UTexture2D* Picture, const FLinearColor& Color);

	/** 이름 아래에 바를 그릴 자리를 남긴다. 모든 바는 이름표 층에서 모아서 그린다. */
	void SetVitals(float Hp, float Mp, bool bSelf, bool bTarget, float DeltaTime);
	const MmoScreen::FOverheadVitals& Vitals() const { return Bars; }
	void ResetVitals() { Bars = {}; }

	/** 걸린 상태 이상의 아이콘. 그림이 없는 것은 감춘다. 바뀌었을 때만 고친다. */
	void SetStatus(UTexture2D* Stun, UTexture2D* Slow);

	/** 진행 중인 일의 지난 비율(0–1)을 보이거나, 음수면 진행 바를 감춘다. */
	void SetProgress(float Ratio);

	/** 머리 위의 말풍선(주변 채팅. 41). 비면 감춘다. 바뀌었을 때만 고친다. */
	void SetBubble(const FString& Text);

protected:
	virtual void NativeOnInitialized() override;

private:
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> NameText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<USpacer> VitalsSpace;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> StunImage;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> SlowImage;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UProgressBar> ProgressBar;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<USizeBox> ProgressBarSize;

	/** 말풍선의 틀과 글(41). */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> Bubble;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> BubbleText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> Mark;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> MarkImage;

	TWeakObjectPtr<UTexture2D> ShownMark;

	FString ShownBubble = TEXT("-");

	float ShownProgress = -2.0f;

	FString ShownName;
	FLinearColor ShownColor = FLinearColor::Transparent;
	MmoScreen::FOverheadVitals Bars;
};
