#include "UiRoot.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"

namespace
{
	void Fill(UOverlaySlot& Slot)
	{
		Slot.SetHorizontalAlignment(HAlign_Fill);
		Slot.SetVerticalAlignment(VAlign_Fill);
	}
}

void UUiRoot::AddToLayer(UiCore::ELayer Layer, UUserWidget& Widget)
{
	Widget.RemoveFromParent();
	Fill(*Layers[static_cast<int32>(Layer)]->AddChildToOverlay(&Widget));
}

void UUiRoot::AddAboveScreens(UUserWidget& Widget)
{
	Widget.RemoveFromParent();
	Fill(*Above->AddChildToOverlay(&Widget));
}

UUserWidget* UUiRoot::AddBelowScreens(TSubclassOf<UUserWidget> Class)
{
	UUserWidget* Widget = WidgetTree->ConstructWidget<UUserWidget>(Class);
	Fill(*Below->AddChildToOverlay(Widget));
	return Widget;
}

TSharedRef<SWidget> UUiRoot::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UOverlay* Root = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("Root"));
		Root->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		WidgetTree->RootWidget = Root;

		Below = AddLayer(*Root, TEXT("Below"));
		Layers = { AddLayer(*Root, TEXT("Hud")), AddLayer(*Root, TEXT("Window")), AddLayer(*Root, TEXT("Popup")) };
		Above = AddLayer(*Root, TEXT("Above"));
	}
	return Super::RebuildWidget();
}

UOverlay* UUiRoot::AddLayer(UOverlay& Root, const TCHAR* Name)
{
	UOverlay* Layer = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), Name);
	Layer->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	Fill(*Root.AddChildToOverlay(Layer));
	return Layer;
}
