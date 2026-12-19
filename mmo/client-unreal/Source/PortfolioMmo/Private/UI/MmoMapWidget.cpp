#include "UI/MmoMapWidget.h"
#include "Screen/MmoScreens.h"

#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Game/MmoCoordinates.h"
#include "GameFramework/Pawn.h"
#include "Net/MmoSession.h"
#include "UI/MmoButtonWidget.h"
#include "UI/MmoMapDrawing.h"
#include "UI/MmoHudTrim.h"
#include "UI/MmoText.h"
#include "UiScreenManager.h"
#include "Game/MmoPlayerController.h"

namespace
{
	/** 퀘스트의 목표(50)를 지도 모델의 (X, Z)로. 없으면 nullopt. */
	std::optional<std::pair<int32_t, int32_t>> GoalOf(const UMmoSession& Session, const FVector& Location)
	{
		const std::optional<MmoWorld::FPoint> Goal = Session.QuestGoal(MmoCoordinates::ToX(Location), MmoCoordinates::ToZ(Location));
		return Goal ? std::optional<std::pair<int32_t, int32_t>>(std::make_pair(Goal->X, Goal->Z)) : std::nullopt;
	}
}

void UMmoMapWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	UMmoHudTrim* Margin = NewObject<UMmoHudTrim>(MapDots);
	Margin->Kind = EMmoTrim::Atlas;
	Margin->SetVisibility(ESlateVisibility::HitTestInvisible);
	UCanvasPanelSlot* Rim = MapDots->AddChildToCanvas(Margin);
	Rim->SetSize(FVector2D(MapSize, MapSize));
	Rim->SetZOrder(-1);
	CastChecked<UCanvasPanelSlot>(SelfArrow->Slot)->SetZOrder(5);
	CloseButton->OnClicked().AddUObject(this, &UMmoMapWidget::HandleCloseClicked);
	if (const MmoWorld::FFieldMap* Field = GetGameInstance()->GetSubsystem<UMmoSession>()->Field())
	{
		Texture = MmoMapDrawing::MakeTexture(this, *Field);
		MapImage->SetBrushFromTexture(Texture);
	}
}

void UMmoMapWidget::NativeConstruct()
{
	Super::NativeConstruct();
	NextDraw = 0;
	ShownLanguage = MAX_uint32;
}

void UMmoMapWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	UMmoSession* Session = GetGameInstance()->GetSubsystem<UMmoSession>();
	const MmoWorld::FFieldMap* Field = Session->Field();
	const APawn* Self = GetOwningPlayerPawn();
	const double Now = FPlatformTime::Seconds();
	if (!Field || !Self || Now < NextDraw)
	{
		return;
	}
	NextDraw = Now + 0.2;

	// 전투 지역은 아래쪽, 마을은 위쪽에 이름을 둬서 길과 NPC를 가리지 않는다.
	if (ShownLanguage != Session->Strings().Version())
	{
		ShownLanguage = Session->Strings().Version();
		for (UTextBlock* Name : ZoneNames)
		{
			Name->RemoveFromParent();
		}
		ZoneNames.Reset();
		for (const portfolio::mmo::data::ZonesRow& Zone : Session->Data().Zones.rows())
		{
			const auto [U, V] = MmoWorld::FMapView::ToMap(*Field, (Zone.min_x() + Zone.max_x()) * 0.5 * MmoWorld::Units::PerMeter, (Zone.min_z() + Zone.max_z()) * 0.5 * MmoWorld::Units::PerMeter);
			UTextBlock* Name = NewObject<UTextBlock>(MapDots);
			Name->SetText(MmoText::Get(this, Zone.name_key()));
			const bool bBattle = FString(UTF8_TO_TCHAR(Zone.name_key().c_str())).StartsWith(TEXT("zone.battle"));
			FSlateFontInfo Font = Name->GetFont();
			Font.Size = bBattle ? 14 : 15;
			Font.OutlineSettings.OutlineSize = 2;
			Font.OutlineSettings.OutlineColor = FLinearColor(0.012f, 0.008f, 0.005f);
			Name->SetFont(Font);
			Name->SetJustification(ETextJustify::Center);
			Name->SetWrapTextAt(bBattle ? 204.0f : 125.0f);
			Name->SetColorAndOpacity(bBattle ? FLinearColor(1.0f, 0.87f, 0.60f) : FLinearColor(0.93f, 0.95f, 0.82f));
			Name->SetShadowOffset(FVector2D(1.0, 2.0));
			Name->SetShadowColorAndOpacity(FLinearColor(0, 0, 0, 0.7f));
			Name->SetVisibility(ESlateVisibility::HitTestInvisible);
			UCanvasPanelSlot* Slot = MapDots->AddChildToCanvas(Name);
			Slot->SetAutoSize(true);
			Slot->SetAlignment(FVector2D(0.5, 0.5));
			const double HalfHeight = (Zone.max_z() - Zone.min_z()) * MapSize * 0.5 / Field->GridSize();
			// 북쪽 고원에 속한 성좌궁과 그 지명의 높이를 덜어 낸 중심선을 쓴다.
			const double Offset = bBattle ? HalfHeight + 18.0 : Zone.safe() ? -HalfHeight - 18.0
				: Zone.min_z() > 0 ? HalfHeight * 0.44 : 0.0;
			Slot->SetPosition(FVector2D(U * MapSize, V * MapSize + Offset));
			ZoneNames.Add(Name);
		}
	}

	const FVector Location = Self->GetActorLocation();
	const std::vector<MmoWorld::FMapPoint> Points = MmoWorld::FMapView::Points(*Field, Session->Data(), MmoCoordinates::ToX(Location), MmoCoordinates::ToZ(Location),
		MmoCoordinates::ToYaw(Self->GetActorRotation()), Session->Party().Positions(Session->World()), Session->Bosses().Positions(), GoalOf(*Session, Location));
	MmoMapDrawing::PlaceDots(*MapDots, Dots, Points, 0, 0, 1, MapSize);
	SelfArrow->SetRenderTransformAngle(static_cast<float>(Points[0].YawDegrees));
	if (UCanvasPanelSlot* Slot = Cast<UCanvasPanelSlot>(SelfArrow->Slot))
	{
		Slot->SetPosition(FVector2D(Points[0].U * MapSize, Points[0].V * MapSize));
	}
}

FReply UMmoMapWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	UMmoSession* Session = GetGameInstance()->GetSubsystem<UMmoSession>();
	const MmoWorld::FFieldMap* Field = Session->Field();
	const APawn* Self = GetOwningPlayerPawn();
	const std::optional<std::pair<int32_t, int32_t>> Goal = Self ? GoalOf(*Session, Self->GetActorLocation()) : std::nullopt;
	if (Field && Goal)
	{
		// 지도 좌표의 목표 점에서 이 거리(지도 픽셀) 안을 누르면 목표를 누른 것이다.
		constexpr double PickPixels = 18.0;
		const auto [U, V] = MmoWorld::FMapView::ToMap(*Field, Goal->first, Goal->second);
		const FVector2D Local = MapDots->GetCachedGeometry().AbsoluteToLocal(InMouseEvent.GetScreenSpacePosition());
		if (FVector2D::Distance(Local, FVector2D(U * MapSize, V * MapSize)) <= PickPixels)
		{
			if (AMmoPlayerController* Controller = Cast<AMmoPlayerController>(GetOwningPlayer()); Controller && Controller->WalkToQuestGoal())
			{
				GetOwningLocalPlayer()->GetSubsystem<UUiScreenManager>()->Close(MmoScreen::EScreen::Map);
			}
			return FReply::Handled();
		}
	}
	return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}

void UMmoMapWidget::HandleCloseClicked()
{
	GetOwningLocalPlayer()->GetSubsystem<UUiScreenManager>()->Close(MmoScreen::EScreen::Map);
}
