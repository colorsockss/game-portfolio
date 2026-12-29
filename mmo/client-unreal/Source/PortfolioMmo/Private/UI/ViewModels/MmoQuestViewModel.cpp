#include "UI/ViewModels/MmoQuestViewModel.h"
#include "Screen/MmoScreens.h"

#include "Game/MmoCoordinates.h"
#include "Game/MmoCueSubsystem.h"
#include "Game/MmoPlayerController.h"
#include "GameFramework/Pawn.h"
#include "Net/MmoSession.h"
#include "UI/MmoText.h"
#include "UI/MmoUiFlow.h"
#include "UiScreenManager.h"
#include "UI/ViewModels/MmoItemSlotViewModel.h"

namespace
{
	uint32 MyLevel(const UMmoSession& Session)
	{
		const MmoWorld::FEntity* Me = Session.World().SelfEntity();
		return Me ? Me->Info.level() : 0;
	}

	/** 퀘스트를 주는 NPC의 이름. */
	FString GiverOf(const UObject* Context, const MmoData::FGameData& Data)
	{
		for (const portfolio::mmo::data::NpcsRow& Npc : Data.Npcs.rows())
		{
			if (Npc.role() == portfolio::mmo::data::NPC_ROLE_QUEST)
			{
				return MmoText::Get(Context, Npc.name_key()).ToString();
			}
		}
		return FString();
	}

	/** 조건의 글("늑대 잡기", "쑥 잎 모으기", "레벨", "투구 입기"). */
	FString ConditionOf(const UObject* Context, const MmoData::FGameData& Data, const portfolio::mmo::data::QuestsRow& Quest)
	{
		switch (Quest.kind())
		{
		case portfolio::mmo::data::QUEST_KIND_KILL:
		{
			const portfolio::mmo::data::MonstersRow* Monster = Data.Monster(Quest.target());
			return MmoText::Format(Context, TEXT("quest.kill"), { Monster ? MmoText::Get(Context, Monster->name_key()).ToString() : FString() }).ToString();
		}
		case portfolio::mmo::data::QUEST_KIND_COLLECT:
		{
			const portfolio::mmo::data::ItemsRow* Item = Data.Item(Quest.target());
			return MmoText::Format(Context, TEXT("quest.collect"), { Item ? MmoText::Get(Context, Item->name_key()).ToString() : FString() }).ToString();
		}
		case portfolio::mmo::data::QUEST_KIND_CRAFT:
		{
			const portfolio::mmo::data::RecipesRow* Recipe = Data.Recipe(Quest.target());
			const portfolio::mmo::data::ItemsRow* Item = Recipe ? Data.RecipeItem(*Recipe) : nullptr;
			return MmoText::Format(Context, TEXT("quest.craft"), { Item ? MmoText::Get(Context, Item->name_key()).ToString() : FString() }).ToString();
		}
		case portfolio::mmo::data::QUEST_KIND_EQUIP:
			return MmoText::Format(Context, TEXT("quest.equip"), { MmoText::Get(Context, FString::Printf(TEXT("equipSlot.%u"), Quest.target())).ToString() }).ToString();
		default:
			return MmoText::Get(Context, TEXT("quest.level")).ToString();
		}
	}
}

UMmoQuestViewModel::UMmoQuestViewModel()
{
	GoldTile = CreateDefaultSubobject<UMmoItemSlotViewModel>(TEXT("GoldTile"));
	ItemTile = CreateDefaultSubobject<UMmoItemSlotViewModel>(TEXT("ItemTile"));
}

void UMmoQuestViewModel::RefreshView(UMmoSession& InSession)
{
	const uint32 Level = MyLevel(InSession);
	const AMmoPlayerController* Player = Controller();
	const APawn* Self = Player ? Player->GetPawn() : nullptr;
	const bool bNear = Self && InSession.Field()
		&& MmoWorld::FQuestState::IsNearGiver(InSession.Data(), *InSession.Field(), { MmoCoordinates::ToX(Self->GetActorLocation()), MmoCoordinates::ToZ(Self->GetActorLocation()) });
	const TArray<uint32> Now = { InSession.Quests().Version(), InSession.Inventory().Version(), Level, InSession.Strings().Version(), IsWaiting() ? 1u : 0u, bNear ? 1u : 0u };
	if (Now == Shown)
	{
		return;
	}
	Shown = Now;
	const MmoData::FGameData& Data = InSession.Data();
	const MmoWorld::FQuestState& State = InSession.Quests();
	const MmoWorld::FQuestProgress Progress = State.Progress(Data, InSession.Inventory(), Level);

	// HUD의 줄: 받은 퀘스트의 조건과 진행.
	const portfolio::mmo::data::QuestsRow* Current = State.Current(Data);
	const MmoWorld::EQuestMark Mark = State.Mark(Data, InSession.Inventory(), Level);
	const bool bReport = Mark == MmoWorld::EQuestMark::CanComplete;
	const FString Giver = GiverOf(&InSession, Data);
	// 받기 전이거나 월드에 막 들어온 때는 기준만 잡고 알리지 않는다.
	if (State.IsAccepted() && Level > 0)
	{
		if (bReport && LastReport.IsSet() && LastReport->Key == State.Completed() && !LastReport->Value)
		{
			Flow().ShowBanner(MmoText::Get(&InSession, TEXT("banner.questGoal")), MmoText::Format(&InSession, TEXT("quest.report"), { Giver }), EMmoNoticeTone::Reward);
			if (UMmoCueSubsystem* Cues = Player ? Player->GetWorld()->GetSubsystem<UMmoCueSubsystem>() : nullptr)
			{
				Cues->PlayUi(EMmoCue::UiQuest);
			}
		}
		LastReport = TPair<uint32, bool>(State.Completed(), bReport);
	}
	else
	{
		LastReport.Reset();
	}
	UI_SET(LineColor, FSlateColor(bReport ? FLinearColor(1.0f, 0.82f, 0.3f) : FLinearColor::White));
	UI_SET_TEXT(Line, bReport ? MmoText::Format(&InSession, TEXT("quest.report"), { Giver })
		: Current ? MmoText::Format(&InSession, TEXT("quest.progress"), { ConditionOf(&InSession, Data, *Current), FString::FromInt(Progress.Have), FString::FromInt(Progress.Need) })
		: FText::GetEmpty());
	UI_SET(LineVisibility, Current ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);

	// 창: 지금 퀘스트(받지 않았으면 다음 차례).
	UI_SET(bAcceptWaiting, IsWaiting() && bPendingAccept);
	UI_SET(bCompleteWaiting, IsWaiting() && !bPendingAccept);
	const portfolio::mmo::data::QuestsRow* Quest = State.Next(Data);
	UI_SET(DetailVisibility, Quest ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	if (!Quest)
	{
		UI_SET_TEXT(Name, MmoText::Get(&InSession, TEXT("quest.allDone")));
		UI_SET(GoalVisibility, ESlateVisibility::Collapsed);
		UI_SET(GoldVisibility, ESlateVisibility::Collapsed);
		UI_SET(ItemVisibility, ESlateVisibility::Collapsed);
		UI_SET(AcceptVisibility, ESlateVisibility::Collapsed);
		UI_SET(CompleteVisibility, ESlateVisibility::Collapsed);
		return;
	}
	UI_SET_TEXT(Name, State.IsAccepted() ? MmoText::Get(&InSession, Quest->name_key()) : MmoText::Format(&InSession, TEXT("quest.next"), { MmoText::Get(&InSession, Quest->name_key()).ToString() }));
	UI_SET_TEXT(Description, MmoText::Get(&InSession, Quest->description_key()));
	UI_SET_TEXT(Condition, MmoText::Format(&InSession, TEXT("quest.progress"), { ConditionOf(&InSession, Data, *Quest), FString::FromInt(Progress.Have), FString::FromInt(Quest->count()) }));
	UI_SET(ConditionRatio, Quest->count() > 0 ? FMath::Min(1.f, static_cast<float>(Progress.Have) / Quest->count()) : 0.f);
	const auto ShowTile = [&InSession](UMmoItemSlotViewModel& Tile, uint32 ItemId, uint32 Amount)
	{
		Tile.ItemId = ItemId;
		Tile.Amount = Amount;
		Tile.Refresh(InSession);
		return Amount > 0 ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
	};
	UI_SET(GoldVisibility, ShowTile(*GoldTile, UMmoItemSlotViewModel::GoldItemId, Quest->reward_gold()));
	UI_SET(ItemVisibility, ShowTile(*ItemTile, Quest->reward_item_id(), Quest->has_reward_item_id() ? Quest->reward_item_count() : 0));
	TArray<FString> Rewards;
	if (Quest->reward_gold() > 0)
	{
		Rewards.Add(MmoText::Format(&InSession, TEXT("quest.rewardGold"), { FText::AsNumber(Quest->reward_gold()).ToString() }).ToString());
	}
	if (Quest->has_reward_item_id() && Quest->reward_item_count() > 0)
	{
		const portfolio::mmo::data::ItemsRow* Item = Data.Item(Quest->reward_item_id());
		Rewards.Add(MmoText::Format(&InSession, TEXT("quest.rewardItem"), { Item ? MmoText::Get(&InSession, Item->name_key()).ToString() : FString(), FString::FromInt(Quest->reward_item_count()) }).ToString());
	}
	if (Quest->reward_exp() > 0)
	{
		Rewards.Add(MmoText::Format(&InSession, TEXT("quest.rewardExp"), { FText::AsNumber(Quest->reward_exp()).ToString() }).ToString());
	}
	UI_SET_TEXT(Reward, MmoText::Format(&InSession, TEXT("quest.reward"), { FString::Join(Rewards, TEXT(" · ")) }));
	// 받기와 끝내기는 퀘스트 NPC 곁에서만 된다. 멀면 서버가 거절할 버튼 대신 그 NPC에게 가는 버튼을 보인다.
	const auto When = [](bool bShown) { return bShown ? ESlateVisibility::Visible : ESlateVisibility::Collapsed; };
	const bool bTalk = Mark != MmoWorld::EQuestMark::None;
	UI_SET(AcceptVisibility, When(bNear && Mark == MmoWorld::EQuestMark::CanAccept));
	UI_SET(CompleteVisibility, When(bNear && bReport));
	// 목표가 있는지는 자리와 상관없다(자리는 가장 가까운 것을 고를 뿐).
	UI_SET(GoalVisibility, When(!(bNear && bTalk) && InSession.QuestGoal(0, 0).has_value()));
	UI_SET_TEXT(GoalLabel, bTalk ? MmoText::Format(&InSession, TEXT("quest.goToNpc"), { Giver }) : MmoText::Get(&InSession, TEXT("quest.goal")));
}

void UMmoQuestViewModel::Open()
{
	ForgetRequest();
	Shown.Reset();
}

void UMmoQuestViewModel::WalkToGoal()
{
	AMmoPlayerController* Player = Controller();
	if (Player && Player->WalkToQuestGoal())
	{
		Ui().Close(MmoScreen::EScreen::Quest);
	}
}

void UMmoQuestViewModel::FollowLine()
{
	AMmoPlayerController* Player = Controller();
	if (Player && !Player->WalkToQuestGoal())
	{
		Ui().Open(MmoScreen::EScreen::Quest);
	}
}

void UMmoQuestViewModel::Accept()
{
	Send(true);
}

void UMmoQuestViewModel::Complete()
{
	Send(false);
}

void UMmoQuestViewModel::Send(bool bAccept)
{
	if (Request([bAccept](MmoWorld::FInventory& Bag) { return bAccept ? Bag.QuestAccept() : Bag.QuestComplete(); }))
	{
		bPendingAccept = bAccept;
	}
}
