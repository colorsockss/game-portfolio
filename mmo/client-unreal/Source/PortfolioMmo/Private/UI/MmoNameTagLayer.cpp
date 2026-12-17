#include "UI/MmoNameTagLayer.h"

#include "UI/ViewModels/MmoItemSlotViewModel.h"
#include "World/Interaction.h"

#include "UI/MmoText.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Game/MmoEntitySubsystem.h"
#include "Game/MmoTerrain.h"
#include "HAL/PlatformTime.h"
#include "Net/MmoSession.h"
#include "UI/MmoNameTagWidget.h"
#include "UI/MmoUiPaths.h"
#include "ProfilingDebugging/CsvProfiler.h"

CSV_DEFINE_CATEGORY(MmoUi, true);

namespace
{
	/** 바닥 아이템의 이름표 높이(33). */
	constexpr double GroundTagHeight = 60.0;

	/** 피해 숫자가 떠 있는 시간(초)과 그동안 오르는 거리(화면 픽셀). */
	constexpr float NumberLife = 1.0f;
	constexpr float NumberRise = 60.0f;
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
	const FLinearColor CriticalColor(1.0f, 0.85f, 0.2f);
	/** NPC의 이름 색(37). */
	const FLinearColor NpcColor(0.55f, 0.9f, 0.6f);
	/** 표시가 있는 퀘스트 NPC의 이름 색(50). */
	const FLinearColor QuestMarkColor(1.0f, 0.9f, 0.2f);
	/** 채집물의 이름 색(47). */
	const FLinearColor GatherColor(0.95f, 0.8f, 0.55f);
	/** 플레이어의 이름 색(44): 선공 표시는 보라색, 무법자는 빨간색. */
	const FLinearColor AggressorColor(0.75f, 0.45f, 1.0f);
	const FLinearColor OutlawColor(1.0f, 0.25f, 0.25f);

	/** NPC 역할의 글 키(37). */
	const TCHAR* RoleKey(int32 Role)
	{
		switch (Role)
		{
		case portfolio::mmo::data::NPC_ROLE_STORAGE: return TEXT("npcRole.storage");
		case portfolio::mmo::data::NPC_ROLE_CRAFT: return TEXT("npcRole.craft");
		case portfolio::mmo::data::NPC_ROLE_QUEST: return TEXT("npcRole.quest");
		default: return TEXT("npcRole.shop");
		}
	}
}

void UMmoNameTagLayer::NativeConstruct()
{
	Super::NativeConstruct();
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
	if (Event.Kind != MmoWorld::ECombatEventKind::Damage || !Event.bMine || !Canvas)
	{
		return;
	}
	UTextBlock* Text = NumberPool.Num() > 0 ? NumberPool.Pop().Get() : nullptr;
	if (!Text)
	{
		Text = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		UCanvasPanelSlot* Slot = Canvas->AddChildToCanvas(Text);
		Slot->SetAutoSize(true);
		Slot->SetAlignment(FVector2D(0.5, 1.0));
		Slot->SetZOrder(1);
		Text->SetShadowOffset(FVector2D(1.0, 1.0));
		Text->SetShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.8f));
	}
	const bool bReceived = Event.Target == GetGameInstance()->GetSubsystem<UMmoSession>()->World().SelfId();
	FSlateFontInfo Font = Text->GetFont();
	Font.Size = Event.bCritical ? 30 : 20;
	Text->SetFont(Font);
	Text->SetColorAndOpacity(FSlateColor(Event.bCritical ? CriticalColor : bReceived ? ReceivedColor : FLinearColor::White));
	Text->SetText(FText::AsNumber(Event.Damage));
	Text->SetRenderOpacity(1.0f);
	Text->SetVisibility(ESlateVisibility::Hidden);
	Numbers.Add({ Text, Event.Target, 0.0f });
}

void UMmoNameTagLayer::UpdateNumbers(float DeltaTime, MmoScreen::FCombatLabels& Layout)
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
			Numbers.RemoveAt(Index);
			continue;
		}
		const float Progress = Number.Age / NumberLife;
		FVector2D Position = CastChecked<UCanvasPanelSlot>(Tag->Slot)->GetPosition();
		Position.Y -= FMath::Max(42., Tag->GetDesiredSize().Y + 6.) + NumberRise * Progress;
		const FVector2D Size = Number.Text->GetDesiredSize();
		const auto Box = Layout.Place({ Position.X, Position.Y, FMath::Max(Size.X, 46.), FMath::Max(Size.Y, 27.) }, true);
		CastChecked<UCanvasPanelSlot>(Number.Text->Slot)->SetPosition(FVector2D(Box.X, Box.Y));
		Number.Text->SetRenderOpacity(1.0f - Progress * Progress);
		Number.Text->SetVisibility(ESlateVisibility::HitTestInvisible);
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
	return Super::RebuildWidget();
}

void UMmoNameTagLayer::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	// 작은 위젯 하나라 처음에 한 번 바로 불러온다.
	TagClass = MmoUiPaths::ClassOf(MmoUiPaths::NameTag).TryLoadClass<UMmoNameTagWidget>();
}

void UMmoNameTagLayer::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
	Super::NativeTick(Geometry, DeltaTime);
	// CSV 프로파일러의 MmoUi/NameTags: 이 층의 프레임 일(자리 구하기, 글, 겹침 피하기)만의 시간.
	CSV_SCOPED_TIMING_STAT(MmoUi, NameTags);
	APlayerController* Controller = GetOwningPlayer();
	const UMmoEntitySubsystem* Actors = GetWorld()->GetSubsystem<UMmoEntitySubsystem>();
	if (!TagClass || !Controller || !Actors)
	{
		return;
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
	};
	TArray<FPendingTag, TInlineAllocator<32>> Pending;
	TSet<uint32> Shown;
	for (const auto& [Id, Entity] : World.Entities())
	{
		const AActor* Actor = Actors->FindActor(Id);
		// 그리지 않는 개체(그릴 캐릭터 수에 들지 못해 다 사라진 플레이어와 그 소환수. 59)는 이름표도 그리지 않는다.
		if (!Actor || Actor->IsHidden())
		{
			continue;
		}
		const FVector Location = Actor->GetActorLocation();
		FVector2D Position;
		// 바닥 아이템의 이름은 바닥 가까이에 둔다(33).
		const double Floor = Id == World.SelfId() ? AMmoTerrain::GroundZ(Location.X, Location.Y) : Location.Z;
		const double Height = Entity.Info.kind() == portfolio::mmo::ENTITY_KIND_GROUND_ITEM ? GroundTagHeight : Actors->BodyHeight(Id) + 38.0;
		if (!UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(Controller, FVector(Location.X, Location.Y, Floor + Height), Position, false) || Offscreen(Position, Geometry.GetLocalSize()))
		{
			continue;
		}
		UMmoNameTagWidget& Tag = Acquire(Id);
		const portfolio::mmo::EntityEnter& Info = Entity.Info;
		float Hp = -1.0f;
		float Mp = -1.0f;
		if (Info.kind() == portfolio::mmo::ENTITY_KIND_MONSTER)
		{
			const portfolio::mmo::data::MonstersRow* Row = Session->Data().Monster(Info.template_id());
			Tag.SetName(Row ? MmoText::Format(this, TEXT("hud.level"), { MmoText::Get(this, UTF8_TO_TCHAR(Row->name_key().c_str())).ToString(), FString::FromInt(Row->level()) }).ToString() : FString(),
				Row && Row->aggressive() ? AggressiveColor : FLinearColor::White);
			Hp = Info.max_hp() > 0 ? static_cast<float>(Info.hp()) / Info.max_hp() : -1.0f;
		}
		else if (Info.kind() == portfolio::mmo::ENTITY_KIND_SUMMON)
		{
			// 소환수(95): 주인의 이름과 소환수의 이름, 체력 바.
			const portfolio::mmo::data::MonstersRow* Row = Session->Data().Monster(Info.template_id());
			const FString Name = Row ? MmoText::Get(this, UTF8_TO_TCHAR(Row->name_key().c_str())).ToString() : FString();
			const auto Owner = World.Entities().find(Info.summon_owner_id());
			Tag.SetName(Owner == World.Entities().end() ? Name
				: MmoText::Format(this, TEXT("summon.owner"), { UTF8_TO_TCHAR(Owner->second.Info.name().c_str()), Name }).ToString(), FLinearColor::White);
			Hp = Info.max_hp() > 0 ? static_cast<float>(Info.hp()) / Info.max_hp() : -1.0f;
		}
		else if (Info.kind() == portfolio::mmo::ENTITY_KIND_NPC)
		{
			// 이름과 역할(37). 경비병(44)은 말하는 NPC가 아니라 이름만 둔다.
			const portfolio::mmo::data::NpcsRow* Row = Session->Data().Npc(Info.template_id());
			const FString Name = Row ? MmoText::Get(this, UTF8_TO_TCHAR(Row->name_key().c_str())).ToString() : FString();
			FString Label = !Row || Row->role() == portfolio::mmo::data::NPC_ROLE_GUARD ? Name : FString::Printf(TEXT("%s [%s]"), *Name, *MmoText::Get(this, RoleKey(Row->role())).ToString());
			FLinearColor Color = NpcColor;
			if (Row && Row->role() == portfolio::mmo::data::NPC_ROLE_QUEST)
			{
				// 퀘스트 NPC의 머리 위 표시(50): 받을 수 있으면 "!", 끝낼 수 있으면 "?"를 붙이고 노랗게 그린다.
				const MmoWorld::FEntity* Me = World.SelfEntity();
				const MmoWorld::EQuestMark Mark = Session->Quests().Mark(Session->Data(), Session->Inventory(), Me ? Me->Info.level() : 0);
				if (Mark != MmoWorld::EQuestMark::None)
				{
					Label = FString::Printf(TEXT("%s %s"), *MmoText::Get(this, Mark == MmoWorld::EQuestMark::CanAccept ? TEXT("quest.markAccept") : TEXT("quest.markComplete")).ToString(), *Label);
					Color = QuestMarkColor;
				}
			}
			Tag.SetName(Label, Color);
		}
		else if (Info.kind() == portfolio::mmo::ENTITY_KIND_GATHER_NODE)
		{
			// 이름과 필요 레벨(47). 내 레벨이 모자라면 흐리게 그린다.
			const portfolio::mmo::data::GatherNodesRow* Row = Session->Data().GatherNode(Info.template_id());
			const MmoWorld::FEntity* Me = World.SelfEntity();
			FLinearColor Color = GatherColor;
			Color.A = Me && MmoWorld::FInteraction::CanGather(Info, Session->Data(), Me->Info.level()) ? 1.0f : 0.45f;
			Tag.SetName(Row ? MmoText::Format(this, TEXT("hud.level"), { MmoText::Get(this, UTF8_TO_TCHAR(Row->name_key().c_str())).ToString(), FString::FromInt(Row->level()) }).ToString()
				: FString(), Color);
		}
		else if (Info.kind() == portfolio::mmo::ENTITY_KIND_GROUND_ITEM)
		{
			// 이름(골드는 금액, 겹친 것은 수)과 등급의 색. 내가 아직 주울 수 없는 것은 흐리게(33).
			const portfolio::mmo::data::ItemsRow* Item = Session->Data().Item(Info.item_id());
			const bool bGold = Item && Item->kind() == portfolio::mmo::data::ITEM_KIND_GOLD;
			FString Name = !Item ? FString() : bGold ? MmoText::Format(this, TEXT("inventory.gold"), { FText::AsNumber(Info.count()).ToString() }).ToString()
				: MmoText::Get(this, UTF8_TO_TCHAR(Item->name_key().c_str())).ToString();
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
		Tag.SetHp(Hp);
		Tag.SetMp(Mp);
		// 상태 이상은 효과 목록에서, 진행 바는 진행 중인 일에서 그린다(끝나는 틱이 지난 것은 월드가 이미 뺐다).
		FString Status;
		for (const portfolio::mmo::EffectState& Effect : Info.effects())
		{
			const portfolio::mmo::data::EffectsRow* Row = Session->Data().Effect(Effect.effect_id());
			if (Row && Row->kind() == portfolio::mmo::data::EFFECT_KIND_STUN)
			{
				Status += TEXT("[") + MmoText::Get(this, TEXT("effect.stun")).ToString() + TEXT("]");
			}
			else if (Row && Row->kind() == portfolio::mmo::data::EFFECT_KIND_SLOW)
			{
				Status += TEXT("[") + MmoText::Get(this, TEXT("effect.slow")).ToString() + TEXT("]");
			}
		}
		Tag.SetStatus(Status);
		const std::optional<double> Progress = World.ProgressRatio(Entity, Session->Data(), FPlatformTime::Seconds());
		Tag.SetProgress(Progress ? static_cast<float>(*Progress) : -1.0f);
		const TPair<FString, double>* Bubble = Bubbles.Find(Id);
		Tag.SetBubble(Bubble ? Bubble->Key : FString());
		const int32 Priority = Id == World.SelfId() ? 0 : Id == Session->Combat().Target() ? 1 : Info.kind() == portfolio::mmo::ENTITY_KIND_GROUND_ITEM ? 3 : 2;
		Pending.Add(FPendingTag{ Id, &Tag, Position, Priority });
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
	Labels.Clear();
	for (const FPendingTag& Entry : Pending)
	{
		const FVector2D Size = Entry.Tag->GetDesiredSize();
		const auto Box = Labels.Place({ Entry.Position.X, Entry.Position.Y, FMath::Max(Size.X, 88.), FMath::Max(Size.Y, 30.) }, false, Entry.Priority == 3);
		CastChecked<UCanvasPanelSlot>(Entry.Tag->Slot)->SetPosition(FVector2D(Box.X, Box.Y));
	}
	UpdateNumbers(DeltaTime, Labels);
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
	Active.Add(Id, Tag);
	return *Tag;
}
