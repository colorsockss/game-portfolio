#include "UI/MmoNameTagLayer.h"

#include "UI/ViewModels/MmoItemSlotViewModel.h"
#include "World/Interaction.h"

#include "UI/MmoText.h"
#include "UiScreenManager.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Game/MmoCharacter.h"
#include "Game/MmoEntitySubsystem.h"
#include "Game/MmoTerrain.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformTime.h"
#include "Materials/MaterialInterface.h"
#include "Net/MmoSession.h"
#include "UI/MmoNameTagWidget.h"
#include "UI/MmoHudWidget.h"
#include "UI/MmoIcons.h"
#include "UI/MmoUiPaths.h"
#include "ProfilingDebugging/CsvProfiler.h"

CSV_DEFINE_CATEGORY(MmoUi, true);

namespace
{
	/** 피해 숫자가 떠 있는 시간(초). */
	constexpr float NumberLife = 1.0f;
	/** 말풍선이 떠 있는 시간(초. 41). */
	constexpr double BubbleSeconds = 5.0;
	/** 이 층의 화면 밖으로 이만큼(위젯 단위) 넘은 자리의 이름표와 피해 숫자는 그리지 않고 풀로 돌린다(60). 이름표의 너비와 높이를 덮는다. */
	constexpr double OffscreenMargin = 150.0;

	/** 층의 크기(Size) 밖으로 여유보다 더 나간 자리인가. 투영은 카메라 앞이면 화면 밖이어도 성공한다. */
	bool Offscreen(const FVector2D& Position, const FVector2D& Size)
	{
		return Position.X < -OffscreenMargin || Position.Y < -OffscreenMargin || Position.X > Size.X + OffscreenMargin || Position.Y > Size.Y + OffscreenMargin;
	}

	/** 선공 몬스터의 이름 색, 내가 받은 피해의 색, 치명타의 색. */
	const FLinearColor AggressiveColor(1.0f, 0.45f, 0.3f);
	const FLinearColor ReceivedColor(1.0f, 0.3f, 0.25f);
	const FLinearColor CriticalColor(1.0f, 0.62f, 0.07f);
	/** NPC의 이름 색(37). */
	const FLinearColor NpcColor(0.55f, 0.9f, 0.6f);
	/** 표시가 있는 퀘스트 NPC의 이름 색(50). */
	const FLinearColor QuestMarkColor(1.0f, 0.9f, 0.2f);
	/** 채집물의 이름 색(47). */
	const FLinearColor GatherColor(0.95f, 0.8f, 0.55f);
	/** 플레이어의 이름 색(44): 선공 표시는 보라색, 무법자는 빨간색. */
	const FLinearColor AggressorColor(0.75f, 0.45f, 1.0f);
	const FLinearColor OutlawColor(1.0f, 0.25f, 0.25f);

}

void UMmoNameTagLayer::NativeConstruct()
{
	Super::NativeConstruct();
	ShotClearance = {};
	ShotTarget = 0;
	if (UMmoEntitySubsystem* Entities = GetWorld()->GetSubsystem<UMmoEntitySubsystem>())
	{
		CombatHandle = Entities->OnCombatEvent.AddUObject(this, &UMmoNameTagLayer::HandleCombatEvent);
	}
}

void UMmoNameTagLayer::NativeDestruct()
{
	if (UMmoEntitySubsystem* Entities = GetWorld() ? GetWorld()->GetSubsystem<UMmoEntitySubsystem>() : nullptr)
	{
		Entities->OnCombatEvent.Remove(CombatHandle);
	}
	Super::NativeDestruct();
}

void UMmoNameTagLayer::HandleCombatEvent(const MmoWorld::FCombatEvent& Event)
{
	if ((Event.Kind == MmoWorld::ECombatEventKind::Swing || Event.Kind == MmoWorld::ECombatEventKind::Skill) &&
		Event.Attacker == GetGameInstance()->GetSubsystem<UMmoSession>()->World().SelfId())
	{
		ShotTarget = Event.Target;
	}
	if (Event.Kind != MmoWorld::ECombatEventKind::Damage || !Event.bMine || !Canvas)
	{
		return;
	}
	const auto Take = [this]
	{
		UTextBlock* Text = NumberPool.Num() > 0 ? NumberPool.Pop().Get() : nullptr;
		if (Text)
		{
			return Text;
		}
		Text = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		UCanvasPanelSlot* Slot = Canvas->AddChildToCanvas(Text);
		Slot->SetAutoSize(true);
		Slot->SetAlignment(FVector2D(0.5, 1.0));
		Slot->SetZOrder(1);
		Text->SetRenderTransformPivot(FVector2D(.5, 1.));
		// 뒤로 기운 글씨라 서 있는 이름표와 한눈에 갈린다.
		Text->SetRenderShear(FVector2D(-11., 0.));
		Text->SetShadowOffset(FVector2D(2.0, 3.0));
		Text->SetShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.55f));
		return Text;
	};
	UTextBlock* Text = Take();
	const bool bReceived = Event.Target == GetGameInstance()->GetSubsystem<UMmoSession>()->World().SelfId();
	FSlateFontInfo Font = Text->GetFont();
	Font.Size = Event.bCritical ? 44 : 29;
	Font.LetterSpacing = -20;
	Font.FontMaterial = NumberInk;
	Font.OutlineSettings.OutlineSize = Event.bCritical ? 3 : 2;
	Font.OutlineSettings.OutlineColor = Event.bCritical ? FLinearColor(.19f, .010f, .002f, 1.f) : FLinearColor(.016f, .006f, .004f, .98f);
	Text->SetFont(Font);
	const FLinearColor Color = bReceived ? ReceivedColor : Event.bCritical ? CriticalColor : FLinearColor(1.f, .93f, .74f);
	Text->SetColorAndOpacity(FSlateColor(Color));
	const int64 Amount = Event.Damage;
	Text->SetText(FText::AsNumber(bReceived ? -Amount : Amount));
	Text->SetRenderOpacity(1.0f);
	Text->SetVisibility(ESlateVisibility::Hidden);
	// 같은 대상에 붙어 있는 앞 타격의 반대편을 택한다. 다른 적의 타격은 방향에 영향을 주지 않는다.
	const int32 Last = Numbers.FindLastByPredicate([&](const FNumber& N) { return N.Target == Event.Target; });
	const bool bLeft = Last == INDEX_NONE ? bReceived : !Numbers[Last].bLeft;
	UTextBlock* Caption = Event.bCritical && !bReceived ? Take() : nullptr;
	if (Caption)
	{
		Font.Size = 19;
		Font.LetterSpacing = 40;
		Caption->SetFont(Font);
		Caption->SetText(MmoText::Get(this, TEXT("combat.critical")));
		Caption->SetColorAndOpacity(FLinearColor(1.f, .84f, .42f));
		Caption->SetVisibility(ESlateVisibility::Hidden);
	}
	Numbers.Add({ Text, Caption, Event.Target, Event.Attacker, 0.0f, bLeft, Event.bCritical, Color });
}

void UMmoNameTagLayer::UpdateNumbers(float DeltaTime, MmoScreen::FCombatLabels& Layout, uint32 HeaderBoss)
{
	APlayerController* Controller = GetOwningPlayer();
	// 이름표는 이미 이번 프레임의 카메라와 개체별 키를 반영했다.
	for (int32 Index = Numbers.Num() - 1; Index >= 0; --Index)
	{
		FNumber& Number = Numbers[Index];
		Number.Age += DeltaTime;
		const UMmoNameTagWidget* Tag = Active.FindRef(Number.Target);
		if (Number.Age >= NumberLife || !Tag || !Controller)
		{
			Number.Text->SetVisibility(ESlateVisibility::Collapsed);
			NumberPool.Add(Number.Text);
			if (Number.Caption)
			{
				Number.Caption->SetVisibility(ESlateVisibility::Collapsed);
				NumberPool.Add(Number.Caption);
			}
			Numbers.RemoveAt(Index);
			continue;
		}
		const float Progress = Number.Age / NumberLife;
		FVector2D Position = CastChecked<UCanvasPanelSlot>(Tag->Slot)->GetPosition();
		const bool bBoss = HeaderBoss != 0 && HeaderBoss == Number.Target;
		// 거인이 몸을 숙이면 내 이름표 위로 얼굴이 온다. 내가 받은 숫자도 어깨 바깥으로 띄운다.
		const bool bBossFight = bBoss || (HeaderBoss != 0 && HeaderBoss == Number.Attacker);
		Position.Y -= bBoss ? 7. : FMath::Max(42., Tag->GetDesiredSize().Y + 6.);
		const float Pulse = FMath::Max(0.f, 1.f - 4.f * Progress);
		const float Scale = 1.f + (Number.bCritical ? .85f : .38f) * Pulse * Pulse * Pulse;
		// 1프레임째의 확대 폭도 배치에 포함한다.
		const FVector2D Size = Number.Text->GetDesiredSize() * Scale;
		const auto Box = Layout.PlaceNumber({ Position.X, Position.Y, FMath::Max(Size.X, 46.), FMath::Max(Size.Y, 27.) },
			Progress, Number.bLeft, bBossFight);
		CastChecked<UCanvasPanelSlot>(Number.Text->Slot)->SetPosition(FVector2D(Box.X, Box.Y));
		Number.Text->SetRenderScale(FVector2D(Scale, Scale));
		if (Number.bCritical)
		{
			// 하얗게 달아 나왔다가 제 색으로 식는다.
			Number.Text->SetColorAndOpacity(FSlateColor(FMath::Lerp(FLinearColor::White, Number.Color, FMath::SmoothStep(.06f, .28f, Progress))));
		}
		Number.Text->SetRenderOpacity(1.f - FMath::SmoothStep(.45f, 1.f, Progress));
		Number.Text->SetVisibility(ESlateVisibility::HitTestInvisible);
		if (Number.Caption)
		{
			CastChecked<UCanvasPanelSlot>(Number.Caption->Slot)->SetPosition(FVector2D(Box.X, Box.Y - Size.Y * .80));
			Number.Caption->SetRenderScale(FVector2D(Scale, Scale));
			Number.Caption->SetRenderOpacity(Number.Text->GetRenderOpacity());
			Number.Caption->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
	}
}

TSharedRef<SWidget> UMmoNameTagLayer::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Canvas"));
		Canvas->SetVisibility(ESlateVisibility::HitTestInvisible);
		WidgetTree->RootWidget = Canvas;
	}
	return WithLootBackground(Super::RebuildWidget());
}

void UMmoNameTagLayer::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	// 작은 위젯 하나라 처음에 한 번 바로 불러온다.
	TagClass = MmoUiPaths::ClassOf(MmoUiPaths::NameTag).TryLoadClass<UMmoNameTagWidget>();
	NumberInk = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Effects/M_NumberInk.M_NumberInk"));
}

void UMmoNameTagLayer::SetNotices(UUserWidget& Widget)
{
	Notices = Widget.GetWidgetFromName(TEXT("Lines"));
	Banner = Widget.GetWidgetFromName(TEXT("Banner"));
}

void UMmoNameTagLayer::SetHud(UUserWidget& Hud)
{
	HudScreen = Cast<UMmoHudWidget>(&Hud);
	TargetHeader = Hud.GetWidgetFromName(TEXT("TopCenter"));
	Menu = Hud.GetWidgetFromName(TEXT("TopRight"));
	HudPanels.Reset();
	// 왼쪽 위는 큰 사각형 하나로 잡으면 지도 오른쪽의 빈 곳까지 가린다.
	for (const TCHAR* Name : { TEXT("Vitals"), TEXT("Compass"), TEXT("ZoneBack"),
		TEXT("EffectIcons"), TEXT("EffectsText"), TEXT("Party"), TEXT("TopRight"), TEXT("Actions"),
		TEXT("ActionClusterSize"), TEXT("ChatBox"), TEXT("Joystick") })
	{
		HudPanels.Add(Hud.GetWidgetFromName(Name));
	}
}

void UMmoNameTagLayer::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
	Super::NativeTick(Geometry, DeltaTime);
	// CSV 프로파일러의 MmoUi/NameTags: 이 층의 프레임 일(자리 구하기, 글, 겹침 피하기)만의 시간.
	CSV_SCOPED_TIMING_STAT(MmoUi, NameTags);
	LootPlates.Reset();
	APlayerController* Controller = GetOwningPlayer();
	const UMmoEntitySubsystem* Actors = GetWorld()->GetSubsystem<UMmoEntitySubsystem>();
	if (!TagClass || !Controller || !Actors)
	{
		return;
	}

	const AMmoCharacter* Avatar = Cast<AMmoCharacter>(Controller->GetPawn());
	if (const float Wanted = Avatar ? 1.f - Avatar->PortraitAmount() : 1.f; GetRenderOpacity() != Wanted)
	{
		SetRenderOpacity(Wanted);
	}
	UMmoSession* Session = GetGameInstance()->GetSubsystem<UMmoSession>();
	const MmoWorld::FWorldState& World = Session->World();
	// 주변 채팅의 말풍선(41): 그 액터가 있을 때만 띄우고, 같은 개체의 새 채팅이 옛 말풍선을 바꾼다.
	const double Now = FPlatformTime::Seconds();
	for (const MmoWorld::FChatBubble& Bubble : Session->Chat().TakeBubbles())
	{
		if (Actors->FindActor(Bubble.EntityId))
		{
			Bubbles.Add(Bubble.EntityId, { UTF8_TO_TCHAR(Bubble.Text.c_str()), Now + BubbleSeconds });
		}
	}
	for (auto It = Bubbles.CreateIterator(); It; ++It)
	{
		if (It.Value().Value <= Now || !World.Entities().contains(It.Key()))
		{
			It.RemoveCurrent();
		}
	}
	struct FPendingTag
	{
		uint32 Id;
		UMmoNameTagWidget* Tag;
		FVector2D Position;
		int32 Priority;
		bool bPeripheral;
		bool bRepeat;
		FLinearColor Plate;
	};
	// 격자의 버퍼를 남기려고 멤버를 비워 다시 쓴다(115).
	MmoScreen::FCombatLabels& Layout = Labels;
	Layout.Clear();
	TArray<FPendingTag, TInlineAllocator<32>> Pending;
	TSet<uint32> Shown;
	const uint32 HeaderTarget = HudScreen.IsValid() ? HudScreen->DisplayedTarget() : 0;
	const uint32 AimAt = ShotTarget;
	ShotTarget = 0;
	const uint32 HeaderBoss = HudScreen.IsValid() ? HudScreen->DisplayedBoss() : 0;
	QuietUntil = Session->Combat().Target() != 0 ? Now + 3. : QuietUntil;
	for (const auto& [Id, Entity] : World.Entities())
	{
		const AActor* Actor = Actors->FindActor(Id);
		// 그리지 않는 개체(그릴 캐릭터 수에 들지 못해 다 사라진 플레이어와 그 소환수. 59)는 이름표도 그리지 않는다.
		if (!Actor || Actor->IsHidden())
		{
			continue;
		}
		// 쓰러진 몬스터의 이름은 거둔다. 시체의 이름표가 남으면 그 위에 선 다음 대상의 이름과 겹친다.
		if (Entity.Info.kind() == portfolio::mmo::ENTITY_KIND_MONSTER && Entity.Info.max_hp() > 0 && Entity.Info.hp() == 0)
		{
			continue;
		}
		const FVector Location = Actor->GetActorLocation();
		FVector2D Position;
		// 바닥 아이템의 이름은 바닥 가까이에 둔다(33).
		const double Floor = Id == World.SelfId() ? AMmoTerrain::GroundZ(Location.X, Location.Y) : Location.Z;
		const portfolio::mmo::EntityEnter& Info = Entity.Info;
		const bool bDrop = Info.kind() == portfolio::mmo::ENTITY_KIND_GROUND_ITEM;
		const auto* Item = bDrop ? Session->Data().Item(Info.item_id()) : nullptr;
		const bool bGold = Item && Item->kind() == portfolio::mmo::data::ITEM_KIND_GOLD;
		// 대기 중에도 내 마법사가 든 지팡이 수정이 체력 바 위로 올라오지 않게 한다.
		const bool bStaff = Id == World.SelfId() && Info.character_class() == portfolio::mmo::CHARACTER_CLASS_MAGE;
		const double Height = bDrop ? (bGold ? 38. : 63.) : Actors->BodyHeight(Id) + (bStaff ? 95. : 38.);
		if (!UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(Controller, FVector(Location.X, Location.Y, Floor + Height), Position, false) || Offscreen(Position, Geometry.GetLocalSize()))
		{
			continue;
		}
		if (Id == World.SelfId())
		{
			FVector2D Foot;
			if (UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(Controller, FVector(Location.X, Location.Y, Floor), Foot, false))
			{
				Layout.ReservePlayer(Position.X, Position.Y, Foot.X, Foot.Y);
			}
		}
		UMmoNameTagWidget& Tag = Acquire(Id);
		FLinearColor Plate = FLinearColor::Transparent;
		float Hp = -1.0f;
		UTexture2D* Picture = nullptr;
		FLinearColor PictureColor = FLinearColor::White;
		float Mp = -1.0f;
		// 한 마리를 노리는 동안 나머지 몬스터는 이름만 흐리게 두어, 겹친 이름표 사이에서 대상이 먼저 읽힌다.
		const bool bQuiet = Info.kind() == portfolio::mmo::ENTITY_KIND_MONSTER && Now < QuietUntil && Id != Session->Combat().Target();
		const bool bInHeader = Id == HeaderBoss && Info.kind() == portfolio::mmo::ENTITY_KIND_MONSTER;
		if (bInHeader)
		{
			Tag.SetName(FString(), FLinearColor::White);
		}
		else if (Info.kind() == portfolio::mmo::ENTITY_KIND_MONSTER)
		{
			const portfolio::mmo::data::MonstersRow* Row = Session->Data().Monster(Info.template_id());
			const FString Name = Row ? MmoText::Get(this, Row->name_key()).ToString() : FString();
			Tag.SetName(!Row || bQuiet ? Name : MmoText::Format(this, TEXT("hud.level"), { Name, FString::FromInt(Row->level()) }).ToString(),
				Row && Row->aggressive() ? AggressiveColor : FLinearColor::White);
			Hp = Info.max_hp() > 0 ? static_cast<float>(Info.hp()) / Info.max_hp() : -1.0f;
		}
		else if (Info.kind() == portfolio::mmo::ENTITY_KIND_SUMMON)
		{
			// 소환수(95): 주인의 이름과 소환수의 이름, 체력 바.
			const portfolio::mmo::data::MonstersRow* Row = Session->Data().Monster(Info.template_id());
			const FString Name = Row ? MmoText::Get(this, Row->name_key()).ToString() : FString();
			const auto Owner = World.Entities().find(Info.summon_owner_id());
			Tag.SetName(Owner == World.Entities().end() ? Name
				: MmoText::Format(this, TEXT("summon.owner"), { UTF8_TO_TCHAR(Owner->second.Info.name().c_str()), Name }).ToString(), FLinearColor::White);
			Hp = Info.max_hp() > 0 ? static_cast<float>(Info.hp()) / Info.max_hp() : -1.0f;
		}
		else if (Info.kind() == portfolio::mmo::ENTITY_KIND_NPC)
		{
			// 이름과 그 위의 역할 표식(37). 경비병(44)은 말하는 NPC가 아니라 이름만 둔다.
			const portfolio::mmo::data::NpcsRow* Row = Session->Data().Npc(Info.template_id());
			const FString Name = Row ? MmoText::Get(this, Row->name_key()).ToString() : FString();
			FLinearColor Color = NpcColor;
			int32 MarkId = Row ? static_cast<int32>(Row->role()) : 0;
			if (Row && Row->role() == portfolio::mmo::data::NPC_ROLE_QUEST)
			{
				// 퀘스트 NPC의 머리 위 표시(50): 받을 수 있으면 "!", 끝낼 수 있으면 "?"를 담은 표식을 띄우고 이름을 노랗게 그린다.
				const MmoWorld::FEntity* Me = World.SelfEntity();
				const MmoWorld::EQuestMark Mark = Session->Quests().Mark(Session->Data(), Session->Inventory(), Me ? Me->Info.level() : 0);
				if (Mark != MmoWorld::EQuestMark::None)
				{
					MarkId = Mark == MmoWorld::EQuestMark::CanAccept ? 10 : 11;
					Color = QuestMarkColor;
				}
			}
			Tag.SetName(Name, Color);
			const UMmoIcons* Icons = LoadObject<UMmoIcons>(nullptr, UMmoIcons::Path);
			Picture = Icons ? Icons->Load(EMmoIconKind::Npc, MarkId) : nullptr;
			PictureColor = MarkId >= 10 ? FLinearColor(1.f, .62f, .12f) : FLinearColor::White;
		}
		else if (Info.kind() == portfolio::mmo::ENTITY_KIND_GATHER_NODE)
		{
			// 이름과 필요 레벨(47). 내 레벨이 모자라면 흐리게 그린다.
			const portfolio::mmo::data::GatherNodesRow* Row = Session->Data().GatherNode(Info.template_id());
			const MmoWorld::FEntity* Me = World.SelfEntity();
			FLinearColor Color = GatherColor;
			Color.A = Me && MmoWorld::FInteraction::CanGather(Info, Session->Data(), Me->Info.level()) ? 1.0f : 0.45f;
			Tag.SetName(Row ? MmoText::Format(this, TEXT("hud.level"), { MmoText::Get(this, Row->name_key()).ToString(), FString::FromInt(Row->level()) }).ToString()
				: FString(), Color);
		}
		else if (bDrop)
		{
			// 이름(골드는 금액, 겹친 것은 수)과 등급의 색. 내가 아직 주울 수 없는 것은 흐리게(33).
			FString Name = !Item ? FString() : bGold ? MmoText::Format(this, TEXT("inventory.gold"), { FText::AsNumber(Info.count()).ToString() }).ToString()
				: MmoText::Get(this, Item->name_key()).ToString();
			if (Item && !bGold && Info.count() > 1)
			{
				Name += TEXT(" ") + MmoText::Format(this, TEXT("detail.count"), { FString::FromInt(Info.count()) }).ToString();
			}
			// 어두운 청동색 칸 테두리는 흙 위에서 읽히지 않아 일반 전리품 글자는 상아색으로 구분한다.
			FLinearColor Color = bGold ? FLinearColor(1.f, .74f, .19f)
				: Item && Item->grade() != portfolio::mmo::data::ITEM_GRADE_COMMON ? UMmoItemSlotViewModel::GradeColor(Item->grade())
				: FLinearColor(1.f, .91f, .7f);
			Color.A = MmoWorld::FInteraction::CanPickUp(Info, World.SelfId(), World.Clock().Now(FPlatformTime::Seconds()), Session->Party().Id()) ? 1.0f : 0.45f;
			Tag.SetName(Name, Color);
			Plate = Color;
			FVector2D Foot;
			if (UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(Controller, Location, Foot, false))
			{
				// 바닥과 이름표 사이를 기준으로 줌과 창 크기에 맞춰 예상 너비를 잡는다.
				const double Span = FMath::Max(12., (Foot.Y - Position.Y) * (bGold ? 2.1 : 1.45));
				Layout.ReserveDrop({ Foot.X, Foot.Y + Span * .3, Span, Foot.Y - Position.Y + Span * .3 - 4. });
			}
		}
		else
		{
			// 플레이어는 이름 색(44)으로 그린다.
			Tag.SetName(UTF8_TO_TCHAR(Info.name().c_str()), Info.name_color() == portfolio::mmo::NAME_COLOR_OUTLAW ? OutlawColor
				: Info.name_color() == portfolio::mmo::NAME_COLOR_AGGRESSOR ? AggressorColor : FLinearColor::White);
			if (Info.kind() == portfolio::mmo::ENTITY_KIND_PLAYER)
			{
				// 내 체력은 SelfVitals가 따로 오므로 내 상태에서 읽는다.
				const MmoWorld::FSelfState& Mine = World.SelfState();
				const bool bSelf = Id == World.SelfId();
				if (bSelf && Mine.MaxMp > 0)
				{
					Mp = static_cast<float>(Mine.Mp) / Mine.MaxMp;
				}
				const uint32 Value = bSelf ? Mine.Hp : Info.hp();
				const uint32 Max = bSelf ? Mine.MaxHp : Info.max_hp();
				Hp = Max > 0 ? static_cast<float>(Value) / Max : -1.0f;
			}
		}
		Tag.SetMark(Picture, PictureColor);
		Tag.SetVitals(Hp, Mp, Id == World.SelfId(), Id == Session->Combat().Target(), DeltaTime);
		// 상태 이상은 효과 목록에서, 진행 바는 진행 중인 일에서 그린다(끝나는 틱이 지난 것은 월드가 이미 뺐다).
		// 냉기의 감속과 다른 감속이 함께 걸려도 하나만 보인다.
		UTexture2D* Stun = nullptr;
		UTexture2D* Slow = nullptr;
		for (const portfolio::mmo::EffectState& Effect : Info.effects())
		{
			const portfolio::mmo::data::EffectsRow* Row = Session->Data().Effect(Effect.effect_id());
			UTexture2D** Icon = !Row ? nullptr : Row->kind() == portfolio::mmo::data::EFFECT_KIND_STUN ? &Stun : Row->kind() == portfolio::mmo::data::EFFECT_KIND_SLOW ? &Slow : nullptr;
			const UMmoIcons* Icons = Icon && !*Icon ? LoadObject<UMmoIcons>(nullptr, UMmoIcons::Path) : nullptr;
			if (Icons)
			{
				*Icon = Icons->Load(EMmoIconKind::Effect, static_cast<int32>(Row->id()));
			}
		}
		Tag.SetStatus(Stun, Slow);
		const bool bCalm = !Stun && !Slow;
		const std::optional<double> Progress = World.ProgressRatio(Entity, Session->Data(), FPlatformTime::Seconds());
		Tag.SetProgress(Progress ? static_cast<float>(*Progress) : -1.0f);
		const TPair<FString, double>* Bubble = Bubbles.Find(Id);
		Tag.SetBubble(Bubble ? Bubble->Key : FString());
		const bool bRepeat = HeaderTarget == Id && Info.kind() == portfolio::mmo::ENTITY_KIND_MONSTER &&
			bCalm && !Progress && !Bubble;
		if (Id == World.SelfId())
		{
			const bool bRanged = bStaff || Info.character_class() == portfolio::mmo::CHARACTER_CLASS_ARCHER;
			const bool bCanFade = bRanged && bCalm && !Progress && !Bubble && HudScreen.IsValid() &&
				HudScreen->GetParent() && HudScreen->IsVisible() && Info.name_color() == portfolio::mmo::NAME_COLOR_NORMAL;
			if (bCanFade && AimAt != 0 && AimAt != Id)
			{
				// 공격을 시작할 때 한 번만 투영한다. 시전 중 적이 움직여도 이름표가 깜빡이지 않는다.
				if (const AActor* Target = Actors->FindActor(AimAt))
				{
					const FVector Other = Target->GetActorLocation();
					// 머리 위로 치켜드는 수정과 어깨까지 당기는 화살의 출발 높이를 구분한다.
					const double LaunchZ = Floor + (bStaff ? 198. : 145.);
					FVector2D From, To;
					if (UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(Controller, FVector(Location.X, Location.Y, LaunchZ), From, false) &&
						UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(Controller, FVector(Other.X, Other.Y, LaunchZ), To, false))
					{
						ShotClearance.Start(Now, To.X - From.X, To.Y - From.Y, From.Y - Position.Y, Tag.GetDesiredSize().X);
					}
				}
			}
			Tag.SetRenderOpacity(ShotClearance.Update(Now, bCanFade, Hp, Mp));
		}
		else if (const float Wanted = bQuiet && bCalm ? .6f : 1.f; Tag.GetRenderOpacity() != Wanted && !bRepeat)
		{
			Tag.SetRenderOpacity(Wanted);
		}
		if (bInHeader && bCalm && !Progress && !Bubble)
		{
			// 상단에 이미 표시된 보스만 생략한다. 투영 위치는 피해 숫자가 계속 사용한다.
			CastChecked<UCanvasPanelSlot>(Tag.Slot)->SetPosition(Position);
			Tag.SetVisibility(ESlateVisibility::Hidden);
			Shown.Add(Id);
			continue;
		}
		const int32 Priority = Id == World.SelfId() ? 0 : Id == Session->Combat().Target() ? 1 : Info.kind() == portfolio::mmo::ENTITY_KIND_GROUND_ITEM ? 3 : 2;
		// 외곽 여유 구간은 풀을 유지하기 위한 것이다. 화면 밖의 개체를 모서리에 모으지 않는다.
		const bool bOutside = Position.X < 0. || Position.Y < 0. || Position.X > Geometry.GetLocalSize().X || Position.Y > Geometry.GetLocalSize().Y;
		// 몬스터만이 아니라 NPC와 다른 플레이어의 이름도 메뉴 버튼과 미니맵 위에 겹쳐 그리지 않는다. 전리품은 주울 물건이라 옆에라도 보인다.
		const bool bPeripheral = Priority >= 2 && (bOutside || (!Bubble && Info.kind() != portfolio::mmo::ENTITY_KIND_GROUND_ITEM));
		Pending.Add(FPendingTag{ Id, &Tag, Position, Priority, bPeripheral, bRepeat, Plate });
		Shown.Add(Id);
	}

	// 나갔거나 화면 밖의 개체는 이름표를 풀로 돌린다.
	for (auto It = Active.CreateIterator(); It; ++It)
	{
		if (!Shown.Contains(It.Key()))
		{
			It.Value()->SetVisibility(ESlateVisibility::Collapsed);
			Pool.Add(It.Value());
			It.RemoveCurrent();
		}
	}
	// 나와 현재 대상의 자리를 우선 확보한다. 같은 우선순위는 개체 번호로 고정한다.
	Pending.Sort([](const FPendingTag& L, const FPendingTag& R)
	{
		return L.Priority == R.Priority ? L.Id < R.Id : L.Priority < R.Priority;
	});
	Layout.SetViewport(Geometry.GetLocalSize().X, Geometry.GetLocalSize().Y);
	const auto Reserve = [&](const UWidget* Widget)
	{
		if (!Widget || !Widget->IsVisible())
		{
			return;
		}
		const FGeometry& Area = Widget->GetCachedGeometry();
		const FVector2D Start = Geometry.AbsoluteToLocal(Area.LocalToAbsolute(FVector2D::ZeroVector));
		const FVector2D End = Geometry.AbsoluteToLocal(Area.LocalToAbsolute(Area.GetLocalSize()));
		Layout.ReservePanel({ (Start.X + End.X) * .5, End.Y, End.X - Start.X, End.Y - Start.Y });
	};
	for (const auto& Panel : HudPanels)
	{
		Reserve(Panel.Get());
	}
	// 떠 있는 동안에만 비켜 선다. 겹치면 이름과 부제를 둘 다 읽을 수 없다.
	Reserve(Banner.Get());
	// HUD와 알림은 서로 다른 층에 있다. 표시 중인 메뉴·퀘스트 높이만큼 내리고 피해 숫자도 이 공간을 피한다.
	if (UWidget* Column = Notices.Get(); Column && Column->GetDesiredSize().Y > 0.)
	{
		UWidget* Anchor = Menu.Get();
		const double Height = HudScreen.IsValid() && HudScreen->GetParent() && Anchor && Anchor->IsVisible() ? Anchor->GetDesiredSize().Y : 0.;
		// 오른쪽 끝에 붙은 창(가방, 캐릭터, 스킬)이 열려 있으면 그 제목과 닫기 버튼을 덮지 않게 창의 왼쪽으로 비켜 선다.
		double Aside = 0.;
		const UUiScreenManager& Ui = *GetOwningLocalPlayer()->GetSubsystem<UUiScreenManager>();
		if (Ui.InputMode() != UiCore::EInputMode::Game)
		{
			for (const UiCore::FScreenId Screen : Ui.Screens().Opened())
			{
				const UUserWidget* Window = Ui.Widget(Screen);
				const UWidget* Frame = Window ? Window->GetWidgetFromName(TEXT("Frame")) : nullptr;
				if (Frame)
				{
					const FGeometry& Panel = Frame->GetCachedGeometry();
					const double Left = Geometry.AbsoluteToLocal(Panel.LocalToAbsolute(FVector2D::ZeroVector)).X;
					const double Right = Geometry.AbsoluteToLocal(Panel.LocalToAbsolute(Panel.GetLocalSize())).X;
					Aside = Left > 0. && Right > Geometry.GetLocalSize().X - 80. ? FMath::Max(Aside, Right - Left) : Aside;
				}
			}
		}
		const FVector2D Moved(-Aside, Height);
		const FVector2D Before = Column->GetRenderTransform().Translation;
		if (!Moved.Equals(Before, .01))
		{
			Column->SetRenderTranslation(Moved);
		}
		const FGeometry& Area = Column->GetCachedGeometry();
		const FVector2D TopRight = Geometry.AbsoluteToLocal(Area.LocalToAbsolute(FVector2D(Area.GetLocalSize().X, 0.)));
		const FVector2D Extent = Column->GetDesiredSize();
		Layout.ReservePanel({ TopRight.X + Moved.X - Before.X - Extent.X * .5, TopRight.Y + Height - Before.Y + Extent.Y, Extent.X, Extent.Y });
	}
	if (UWidget* Header = TargetHeader.Get(); Header && Header->IsVisible() && Header->GetDesiredSize().Y > 0.)
	{
		// 실제로 보이는 대상·보스 줄과 양끝 장식을 피한다. 접힌 줄에는 공간을 남기지 않는다.
		const FGeometry& Panel = Header->GetCachedGeometry();
		const FVector2D Origin = Geometry.AbsoluteToLocal(Panel.LocalToAbsolute(FVector2D::ZeroVector));
		const FVector2D End = Geometry.AbsoluteToLocal(Panel.LocalToAbsolute(Panel.GetLocalSize()));
		Layout.ReserveHeader({ (Origin.X + End.X) * .5, End.Y + 8., End.X - Origin.X + (HeaderBoss ? 86. : 46.), End.Y + 8. });
	}
	for (const FPendingTag& Entry : Pending)
	{
		// 새로 뜬 이름표는 아직 크기를 재지 않아, 전리품의 받침이 첫 프레임에 크게 그려진다.
		if (Fresh.Contains(Entry.Id))
		{
			Entry.Tag->ForceLayoutPrepass();
		}
		const FVector2D Size = Entry.Tag->GetDesiredSize();
		const bool bDrop = Entry.Plate.A > 0.f;
		const double Width = bDrop ? FMath::Max(Size.X, 80.) + 20. : FMath::Max(Size.X, Entry.Tag->Vitals().Health >= 0.f ? 102. : 88.) + (Entry.Tag->Vitals().bTarget ? 28. : 0.);
		const MmoScreen::FLabelRect Anchor{ Entry.Position.X, Entry.Position.Y, Width, FMath::Max(Size.Y, 30.) };
		const bool bHidden = !Entry.Tag->IsVisible();
		if (Entry.bRepeat && (Layout.HeaderDisplaces(Anchor, bHidden) || Layout.CoversPlayer(Anchor, bHidden)))
		{
			// 사라진 이름표도 피해 숫자의 기준점은 투영 위치에 남긴다.
			CastChecked<UCanvasPanelSlot>(Entry.Tag->Slot)->SetPosition(Entry.Position);
			Entry.Tag->SetVisibility(ESlateVisibility::Hidden);
			continue;
		}
		const auto Box = Layout.Place(Anchor, false, bDrop, Entry.bPeripheral);
		if (Entry.bRepeat)
		{
			// 자리 자체를 빼면 이웃 이름표와 피해 숫자가 잠시 그 자리로 뛰어든다.
			float Opacity = 1.f;
			FVector WorldCenter;
			double Radius;
			if (Actors->IncomingSpell(Entry.Id, WorldCenter, Radius))
			{
				FVector Eye;
				FRotator View;
				Controller->GetPlayerViewPoint(Eye, View);
				const FVector WorldEdge = WorldCenter + FRotationMatrix(View).GetUnitAxis(EAxis::Y) * Radius;
				FVector2D Center, Edge;
				if (UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(Controller, WorldCenter, Center, false) &&
					UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(Controller, WorldEdge, Edge, false))
				{
					Opacity = Box.OpacityNear(Center.X, Center.Y, FVector2D::Distance(Center, Edge));
				}
			}
			Entry.Tag->SetRenderOpacity(Opacity);
		}
		if (bDrop && Box.Width > 0. && Size.Y > 6.)
		{
			LootPlates.Add({ FVector2D(Box.X, Box.Y), Entry.Position, FVector2D(Width, Size.Y), Entry.Plate });
		}
		Entry.Tag->SetVisibility(Box.Width > 0. ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
		CastChecked<UCanvasPanelSlot>(Entry.Tag->Slot)->SetPosition(FVector2D(Box.X, Box.Y));
	}
	Fresh.Reset();
	UpdateNumbers(DeltaTime, Layout, HeaderBoss);
}

UMmoNameTagWidget& UMmoNameTagLayer::Acquire(uint32 Id)
{
	if (UMmoNameTagWidget* Tag = Active.FindRef(Id))
	{
		return *Tag;
	}
	UMmoNameTagWidget* Tag = Pool.Num() > 0 ? Pool.Pop().Get() : nullptr;
	if (!Tag)
	{
		Tag = CreateWidget<UMmoNameTagWidget>(this, TagClass);
		UCanvasPanelSlot* Slot = Canvas->AddChildToCanvas(Tag);
		Slot->SetAutoSize(true);
		// 이름표의 아래 가운데를 머리 위 자리에 맞춘다.
		Slot->SetAlignment(FVector2D(0.5, 1.0));
	}
	Tag->SetVisibility(ESlateVisibility::HitTestInvisible);
	Tag->ResetVitals();
	Active.Add(Id, Tag);
	Fresh.Add(Id);
	return *Tag;
}
