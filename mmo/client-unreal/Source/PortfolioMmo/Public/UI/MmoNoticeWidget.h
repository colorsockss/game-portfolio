#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"

#include "MmoNoticeWidget.generated.h"

class UMmoItemSlotViewModel;
class UTextBlock;
class UWidget;
enum class EMmoNoticeTone : uint8;

/**
 * 알림 층에 잠깐 뜨는 글(WBP_Notice의 기반). 이어 오면 줄을 쌓아(새 줄이 아래) 보이고, 줄마다 3초 뒤에 사라진다. 줄이 넘치면 가장
 * 오래된 줄을 뺀다. 입력은 받지 않는다. 줄의 모양은 생성기가 만든 Line0–3이 정한다.
 */
UCLASS(Abstract)
class UMmoNoticeWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** 줄 하나를 더한다. */
	void Show(const FText& Message, EMmoNoticeTone Tone);

	/** 얻은 것 한 줄. 아이템과 골드는 그림을 앞에 놓고, 보이는 동안 같은 것을 또 얻으면 그 줄의 수에 더한다. ItemId가 0이면 경험치다. */
	void ShowGain(uint32 ItemId, int64 Amount);

	/**
	 * 화면 가운데 위의 큰 글(레벨 업, 퀘스트, 보스의 출현, 지역에 들어섬)을 차례로 보인다. 창이나 사망 화면이 열려 있으면 겹치지 않게 닫힐 때까지
	 * 기다린다. 보스가 가장 먼저 나오고, 지역 이름은 가장 새로운 것만 남으며 다른 글이 오면 바로 비켜 준다.
	 */
	void Announce(const FText& Title, const FText& Detail, EMmoNoticeTone Tone);

	/** 한 번에 보이는 줄 수(WBP_Notice의 Line0–3). */
	static constexpr int32 MaxLines = 4;

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override;

private:
	void Refresh();

	/** 큰 글을 다음 차례로 넘긴다. */
	void NextBanner();

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> Line0;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> Line1;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> Line2;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> Line3;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> Line0Text;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> Line1Text;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> Line2Text;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> Line3Text;

	/** 줄 앞의 그림(Line0Tile–Line3Tile)이 그리는 항목. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMmoItemSlotViewModel>> Tiles;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> Banner;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> BannerTitle;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> BannerDetail;
	float BannerAge = MAX_flt;
	EMmoNoticeTone BannerTone{};

	struct FBanner
	{
		FText Title;
		FText Detail;
		EMmoNoticeTone Tone{};
	};
	/** 차례를 기다리는 큰 글. */
	TArray<FBanner> Waiting;

	struct FLine
	{
		FText Message;
		float RemainingSeconds = 0;
		EMmoNoticeTone Tone{};
		int32 Count = 1;
		/** 얻은 것(0은 경험치)과 그 합. 없으면 글만 있는 줄이다. */
		TOptional<uint32> Gain;
		int64 Amount = 0;
	};
	/** 보이는 줄(오래된 것이 앞). */
	TArray<FLine> Lines;
};
