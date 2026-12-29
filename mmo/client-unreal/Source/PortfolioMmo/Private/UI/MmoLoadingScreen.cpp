#include "UI/MmoLoadingScreen.h"

#include "Engine/LocalPlayer.h"
#include "Engine/Texture2D.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"
#include "UI/MmoText.h"
#include "UI/MmoUiFlow.h"
#include "UiScreenManager.h"
#include "Widgets/Layout/SSpacer.h"

void UMmoLoadingScreen::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (UTexture2D* Art = LoadObject<UTexture2D>(nullptr, TEXT("/Game/UI/Art/loading_village.loading_village")))
	{
		Backdrop.SetResourceObject(Art);
		// 에디터가 텍스처를 컴파일하는 동안에도 원본 비율을 쓴다.
		Backdrop.SetImageSize(FVector2D(Art->GetImportedSize()));
		Backdrop.DrawAs = ESlateBrushDrawType::Image;
	}
	Font = MmoText::Font(24.f);
	TipFont = MmoText::Font(20.f);
	SetVisibility(ESlateVisibility::Visible);
}

TSharedRef<SWidget> UMmoLoadingScreen::RebuildWidget()
{
	return SNew(SSpacer);
}

void UMmoLoadingScreen::SetMessage(const FText& Text)
{
	Message = Text;
	constexpr int32 TipCount = 8;
	Tip = MmoText::Get(this, FString::Printf(TEXT("loading.tip%d"), FMath::RandRange(1, TipCount)));
	SetRenderOpacity(1.f);
}

void UMmoLoadingScreen::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
	Super::NativeTick(Geometry, DeltaTime);
	Elapsed += DeltaTime;
	GetOwningLocalPlayer()->GetSubsystem<UMmoUiFlow>()->TickLoading(DeltaTime);
}

int32 UMmoLoadingScreen::NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Clip,
	FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const
{
	using V = FVector2f;
	const V Size(Geometry.GetLocalSize());
	const V Center = Size * .5f;
	const float Opacity = Style.GetColorAndOpacityTint().A;
	const auto Rect = [&Geometry](V P, V Extent)
	{
		return Geometry.ToPaintGeometry(Extent, FSlateLayoutTransform(P));
	};
	const V ArtSize(Backdrop.GetImageSize());
	const bool bArt = Backdrop.GetResourceObject() && ArtSize.X > 0 && ArtSize.Y > 0;
	// 켠 직후 한 프레임은 그림이 아직 올라오지 않으므로 뒤의 월드가 비치지 않게 바탕을 깐다. 걷히는 동안은 두 겹이 되지 않게 그림만 그린다.
	if (!bArt || Opacity >= 1.f)
	{
		FSlateDrawElement::MakeBox(Out, Layer, Geometry.ToPaintGeometry(), FCoreStyle::Get().GetBrush("WhiteBrush"),
			ESlateDrawEffect::None, FLinearColor(.009f, .016f, .026f, Opacity));
	}
	++Layer;
	if (bArt)
	{
		// 그림 비율은 유지하고 화면 바깥으로 넘치는 가장자리만 자른다.
		const V Fit = ArtSize * FMath::Max(Size.X / ArtSize.X, Size.Y / ArtSize.Y);
		FSlateDrawElement::MakeBox(Out, Layer, Rect(Center - Fit * .5f, Fit), &Backdrop, ESlateDrawEffect::None, FLinearColor(1, 1, 1, Opacity));
	}

	const V Footer(0.f, Size.Y * .36f);
	TArray<FSlateGradientStop> Shade;
	Shade.Emplace(V::ZeroVector, FLinearColor(0.f, 0.f, 0.f, 0.f));
	Shade.Emplace(Footer * .58f, FLinearColor(.003f, .006f, .012f, Opacity * .61f));
	Shade.Emplace(Footer, FLinearColor(.002f, .005f, .011f, Opacity * .96f));
	FSlateDrawElement::MakeGradient(Out, Layer + 1, Rect(V(0.f, Size.Y - Footer.Y), V(Size.X, Footer.Y)), MoveTemp(Shade), Orient_Horizontal);

	const auto Say = [&](const FText& Words, const FSlateFontInfo& Face, float Height, const FLinearColor& Color)
	{
		const V Measure(FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Words, Face));
		FSlateDrawElement::MakeText(Out, Layer + 2, Rect(V(Center.X - Measure.X * .5f, Size.Y * Height - Measure.Y * .5f), Measure), Words, Face, ESlateDrawEffect::None, Color);
	};
	Say(Message, Font, .82f, FLinearColor(1.f, .87f, .64f, Opacity));
	Say(Tip, TipFont, .935f, FLinearColor(.80f, .80f, .78f, Opacity));

	// 수치를 알 수 없는 대기 상태이므로 백분율 대신 금빛이 흐르는 마름모 장식을 쓴다.
	const float Y = Size.Y * .875f;
	const float Span = FMath::Min(295.f, Size.X * .32f);
	const auto Line = [&](TArray<V> Points, float Light, float Width)
	{
		FSlateDrawElement::MakeLines(Out, Layer + 3, Geometry.ToPaintGeometry(), MoveTemp(Points), ESlateDrawEffect::None,
			FLinearColor(1.f, .63f, .23f, Opacity * Light), true, Width);
	};
	for (float Side : { -1.f, 1.f })
	{
		Line({ V(Center.X + Side * 84.f, Y), V(Center.X + Side * Span, Y) }, .65f, 1.5f);
	}
	for (int32 Index = -2; Index <= 2; ++Index)
	{
		const float X = Center.X + Index * 30.f;
		const float Pulse = FMath::Pow(.5f + .5f * FMath::Cos(Elapsed * 5.f - Index * 1.14f), 2.f);
		const float R = Index == 0 ? 11.f : 7.f;
		Line({ V(X - R, Y), V(X, Y - R), V(X + R, Y), V(X, Y + R), V(X - R, Y) }, .45f + Pulse * .55f, 2.f);
		Line({ V(X, Y - R * .48f), V(X, Y + R * .48f) }, Pulse, 4.f);
	}
	return Layer + 3;
}
