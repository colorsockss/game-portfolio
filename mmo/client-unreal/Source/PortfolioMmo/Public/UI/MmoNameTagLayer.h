#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Screen/CombatLabels.h"
#include "World/CombatState.h"
#include "Screen/OverheadVitals.h"

#include "MmoNameTagLayer.generated.h"

class UCanvasPanel;
class UMmoHudWidget;
class UMmoNameTagWidget;
class UTextBlock;

/**
 * 이름표 층. 화면 하나의 캔버스에서 프레임마다 시야 안 개체(내 캐릭터 포함)의 머리 위를 화면 좌표로 바꿔 이름표를 놓는다.
 * 이름표 위젯은 개체마다 만들지 않고 풀에서 꺼내 쓰고, 개체가 나가거나 화면 밖이면 감춰 풀로 돌린다. 몬스터는 이름(Strings의 키, 74 전)과
 * 레벨을, 선공 몬스터는 다른 색으로 보이고, 플레이어와 몬스터는 체력 바를 단다.
 * 주변 채팅의 말풍선(41)도 이 층의 이름표가 BubbleSeconds 동안 띄운다(채팅을 받을 때 그 액터가 없으면 띄우지 않음).
 * 피해 숫자도 이 층에서 그린다: 내가 주거나 받은 피해만 맞은 개체의 머리 위에 1초 동안 떠오르며 사라지고, 치명타는 크게 그린다(풀로 돌려씀).
 */
UCLASS()
class UMmoNameTagLayer : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetHud(UUserWidget& Hud);
	void SetNotices(UUserWidget& Widget);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Clip,
		FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override;

private:
	TWeakObjectPtr<UMmoHudWidget> HudScreen;
	TWeakObjectPtr<UWidget> TargetHeader;
	TWeakObjectPtr<UWidget> Menu;
	TWeakObjectPtr<UWidget> Notices;
	/** 지역의 이름과 보스의 출현을 알리는 큰 글. */
	TWeakObjectPtr<UWidget> Banner;
	TArray<TWeakObjectPtr<UWidget>> HudPanels;

	UMmoNameTagWidget& Acquire(uint32 Id);

	/** 내가 주거나 받은 피해면 숫자를 띄운다. */
	void HandleCombatEvent(const MmoWorld::FCombatEvent& Event);

	/** 떠 있는 숫자들을 옮기고, 다 산 숫자는 풀로 돌린다. */
	void UpdateNumbers(float DeltaTime, MmoScreen::FCombatLabels& Layout, uint32 HeaderBoss);

	/** 떠 있는 피해 숫자 하나. 글 위젯은 캔버스의 자식이라 GC가 지킨다. */
	struct FNumber
	{
		UTextBlock* Text = nullptr;

		/** 치명타 숫자 위의 작은 글. 치명타가 아니면 없다. */
		UTextBlock* Caption = nullptr;
		uint32 Target = 0;
		uint32 Attacker = 0;
		float Age = 0.0f;
		bool bLeft = false;
		bool bCritical = false;
		FLinearColor Color;
	};
	TArray<FNumber> Numbers;

	/** 이름표와 피해 숫자의 자리(프레임마다 비우고 다시 씀. 버퍼를 남기려고 멤버로 둠). */
	MmoScreen::FCombatLabels Labels;

	/** 전리품 이름 뒤에 한 번에 그릴 받침과 등급색. */
	struct FLootPlate
	{
		FVector2D Bottom;
		FVector2D Anchor;
		FVector2D Size;
		FLinearColor Tint;
	};
	TArray<FLootPlate> LootPlates;
	class SLootBackground;
	TSharedRef<SWidget> WithLootBackground(TSharedRef<SWidget> Content);
	void PaintMarks(const FGeometry& Geometry, FSlateWindowElementList& Out, int32 DrawLayer, const FWidgetStyle& Style, bool bBackground) const;

	UPROPERTY()
	TArray<TObjectPtr<UTextBlock>> NumberPool;

	/** 대미지 숫자의 글자에 입히는 빛(create_battle_markers.py의 number_ink). */
	UPROPERTY()
	TObjectPtr<UMaterialInterface> NumberInk;

	FDelegateHandle CombatHandle;
	MmoScreen::FShotClearance ShotClearance;
	uint32 ShotTarget = 0;
	/** 이때까지 대상이 아닌 몬스터의 이름표를 흐리게 둔다. 대상을 쓰러뜨리고 다음 대상을 고르는 사이에 이름이 깜빡이지 않는다. */
	double QuietUntil = 0.;

	/** 떠 있는 말풍선(개체 번호 → 글과 지우는 때). */
	TMap<uint32, TPair<FString, double>> Bubbles;

	UPROPERTY()
	TObjectPtr<UCanvasPanel> Canvas;

	UPROPERTY()
	TSubclassOf<UMmoNameTagWidget> TagClass;

	/** 개체 번호 → 쓰는 중인 이름표. */
	UPROPERTY()
	TMap<uint32, TObjectPtr<UMmoNameTagWidget>> Active;
	/** 이번 프레임에 새로 뜬 이름표. */
	TSet<uint32> Fresh;

	/** 감춰 둔 이름표. */
	UPROPERTY()
	TArray<TObjectPtr<UMmoNameTagWidget>> Pool;
};
