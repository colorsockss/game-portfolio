#pragma once

#include "CoreMinimal.h"

#include "Data/GameData.h"
#include "Screen/ItemViews.h"

class UMmoSession;

/** 아이템을 글로 쓰는 법. 상세 창, 상점, 제작, 강화 창이 같은 글을 쓴다. */
namespace MmoItemText
{
	/** 이름. 강화했으면 "이름 +N"이다. */
	FText Name(const UMmoSession& Session, const portfolio::mmo::data::ItemsRow& Item, uint32 Enchant = 0);

	/** 등급, 필요 레벨, 직업(있는 것만). */
	TArray<FString> Facts(const UMmoSession& Session, const MmoScreen::FItemDetailView& View);

	/** 능력치 줄. 입지 않은 것은 입은 것과의 차이를 붙인다. */
	FText Stats(const UMmoSession& Session, const MmoScreen::FItemDetailView& View);

	/** 얻는 곳(채집, 상점, 몬스터). 없으면 빈 글이다. */
	FText Source(const UMmoSession& Session, uint32 ItemId);

	/** 아이템의 설명(item.desc). */
	FText Description(const UMmoSession& Session, const portfolio::mmo::data::ItemsRow& Item);
}
