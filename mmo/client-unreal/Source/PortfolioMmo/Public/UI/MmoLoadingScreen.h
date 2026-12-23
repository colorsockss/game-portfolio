#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "MmoLoadingScreen.generated.h"

/** 목적지 화면이 뒤에서 준비되는 동안만 뷰포트의 맨 위에 놓는다. */
UCLASS()
class UMmoLoadingScreen : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetMessage(const FText& Text);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override;
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Clip, FSlateWindowElementList& Out,
		int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override;

private:
	UPROPERTY()
	FSlateBrush Backdrop;

	UPROPERTY()
	FSlateFontInfo Font;

	FText Message;
	float Elapsed = 0.f;
};
