#include "UI/ViewModels/MmoQuestViewModel.h"

#include "Game/MmoPlayerController.h"
#include "Net/MmoSession.h"
#include "UI/MmoText.h"
#include "UI/MmoUiManager.h"

namespace
{
	uint32 MyLevel(const UMmoSession& Session)
	{
		const MmoWorld::FEntity* Me = Session.World().SelfEntity();
		return Me ? Me->Info.level() : 0;
	}

	FString NameOf(const UObject* Context, const std::string& Key)
	{
		return MmoText::Get(Context, UTF8_TO_TCHAR(Key.c_str())).ToString();
	}

	/** 조건의 글("늑대 잡기", "쑥 잎 모으기", "레벨", "투구 입기"). */
	FString ConditionOf(const UObject* Context, const MmoData::FGameData& Data, const portfolio::mmo::data::QuestsRow& Quest)
	{
		switch (Quest.kind())
		{
		case portfolio::mmo::data::QUEST_KIND_KILL:
		{
			const portfolio::mmo::data::MonstersRow* Monster = Data.Monster(Quest.target());
			return MmoText::Format(Context, TEXT("quest.kill"), { Monster ? NameOf(Context, Monster->name_key()) : FString() }).ToString();
		}
		case portfolio::mmo::data::QUEST_KIND_COLLECT:
		{
			const portfolio::mmo::data::ItemsRow* Item = Data.Item(Quest.target());
			return MmoText::Format(Context, TEXT("quest.collect"), { Item ? NameOf(Context, Item->name_key()) : FString() }).ToString();
		}
		case portfolio::mmo::data::QUEST_KIND_CRAFT:
		{
			const portfolio::mmo::data::RecipesRow* Recipe = Data.Recipe(Quest.target());
			const portfolio::mmo::data::ItemsRow* Item = Recipe ? Data.RecipeItem(*Recipe) : nullptr;
			return MmoText::Format(Context, TEXT("quest.craft"), { Item ? NameOf(Context, Item->name_key()) : FString() }).ToString();
		}
		case portfolio::mmo::data::QUEST_KIND_EQUIP:
			return MmoText::Format(Context, TEXT("quest.equip"), { MmoText::Get(Context, FString::Printf(TEXT("equipSlot.%u"), Quest.target())).ToString() }).ToString();
		default:
			return MmoText::Get(Context, TEXT("quest.level")).ToString();
		}
	}
}

void UMmoQuestViewModel::Refresh(UMmoSession& InSession)
{
	if (PendingRequest != 0 && !InSession.Inventory().IsWaiting(PendingRequest))
	{
		PendingRequest = 0;
	}
	const uint32 Level = MyLevel(InSession);
	const TArray<uint32> Now = { InSession.Quests().Version(), InSession.Inventory().Version(), Level, InSession.Strings().Version(), PendingRequest };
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
	MMO_SET_TEXT(Line, Current ? MmoText::Format(&InSession, TEXT("quest.progress"), { ConditionOf(&InSession, Data, *Current), FString::FromInt(Progress.Have), FString::FromInt(Progress.Need) })
		: FText::GetEmpty());
	UE_MVVM_SET_PROPERTY_VALUE(LineVisibility, Current ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);

	// 창: 지금 퀘스트(받지 않았으면 다음 차례).
	UE_MVVM_SET_PROPERTY_VALUE(bAcceptWaiting, PendingRequest != 0 && bPendingAccept);
	UE_MVVM_SET_PROPERTY_VALUE(bCompleteWaiting, PendingRequest != 0 && !bPendingAccept);
	const portfolio::mmo::data::QuestsRow* Quest = State.Next(Data);
	UE_MVVM_SET_PROPERTY_VALUE(DetailVisibility, Quest ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	if (!Quest)
	{
		MMO_SET_TEXT(Name, MmoText::Get(&InSession, TEXT("quest.allDone")));
		UE_MVVM_SET_PROPERTY_VALUE(bGoalAllowed, false);
		UE_MVVM_SET_PROPERTY_VALUE(bAcceptAllowed, false);
		UE_MVVM_SET_PROPERTY_VALUE(bCompleteAllowed, false);
		return;
	}
	MMO_SET_TEXT(Name, State.IsAccepted() ? Named(InSession, Quest->name_key()) : MmoText::Format(&InSession, TEXT("quest.next"), { NameOf(&InSession, Quest->name_key()) }));
	MMO_SET_TEXT(Description, Named(InSession, Quest->description_key()));
	MMO_SET_TEXT(Condition, MmoText::Format(&InSession, TEXT("quest.progress"), { ConditionOf(&InSession, Data, *Quest), FString::FromInt(Progress.Have), FString::FromInt(Quest->count()) }));
	TArray<FString> Rewards;
	if (Quest->reward_gold() > 0)
	{
		Rewards.Add(MmoText::Format(&InSession, TEXT("quest.rewardGold"), { FText::AsNumber(Quest->reward_gold()).ToString() }).ToString());
	}
	if (Quest->has_reward_item_id() && Quest->reward_item_count() > 0)
	{
		const portfolio::mmo::data::ItemsRow* Item = Data.Item(Quest->reward_item_id());
		Rewards.Add(MmoText::Format(&InSession, TEXT("quest.rewardItem"), { Item ? NameOf(&InSession, Item->name_key()) : FString(), FString::FromInt(Quest->reward_item_count()) }).ToString());
	}
	if (Quest->reward_exp() > 0)
	{
		Rewards.Add(MmoText::Format(&InSession, TEXT("quest.rewardExp"), { FText::AsNumber(Quest->reward_exp()).ToString() }).ToString());
	}
	MMO_SET_TEXT(Reward, MmoText::Format(&InSession, TEXT("quest.reward"), { FString::Join(Rewards, TEXT(" · ")) }));
	const MmoWorld::EQuestMark Mark = State.Mark(Data, InSession.Inventory(), Level);
	// 목표가 있는지는 자리와 상관없다(자리는 가장 가까운 것을 고를 뿐).
	UE_MVVM_SET_PROPERTY_VALUE(bGoalAllowed, InSession.QuestGoal(0, 0).has_value());
	UE_MVVM_SET_PROPERTY_VALUE(bAcceptAllowed, PendingRequest == 0 && Mark == MmoWorld::EQuestMark::CanAccept);
	UE_MVVM_SET_PROPERTY_VALUE(bCompleteAllowed, PendingRequest == 0 && Mark == MmoWorld::EQuestMark::CanComplete);
}

void UMmoQuestViewModel::Open()
{
	PendingRequest = 0;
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
	UMmoSession& Net = Session();
	if (PendingRequest != 0)
	{
		return;
	}
	Net.Send(bAccept ? Net.Inventory().QuestAccept() : Net.Inventory().QuestComplete());
	PendingRequest = Net.Inventory().RequestId();
	bPendingAccept = bAccept;
}
