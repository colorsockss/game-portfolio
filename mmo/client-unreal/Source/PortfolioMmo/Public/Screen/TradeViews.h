#pragma once

// 상점과 강화 창에서 고른 것으로 무엇을 할 수 있는지 정한다(엔진 없는 코드). 뷰모델이 이 값을 글과 버튼의 상태로 옮긴다.
#include <cstdint>
#include <optional>
#include <vector>

#include "Data/GameData.h"
#include "World/Inventory.h"

namespace MmoScreen
{
	/** 상점에서 고른 것(37): 사기 목록의 아이템이나 팔 인벤토리 칸. */
	struct FShopChoice
	{
		/** 없으면 고른 것이 없다(목록에 없는 아이템, 빈 칸). */
		const portfolio::mmo::data::ItemsRow* Item = nullptr;

		/** 하나의 값(살 때는 Shops의 값, 팔 때는 아이템의 파는 값). */
		uint32_t Price = 0;

		/** 한 번에 사거나 팔 수 있는 수. 0이면 버튼을 끄고(골드가 모자람, 팔 수 없는 아이템), 1보다 크면 수량 입력을 거친다. */
		uint32_t Max = 0;
	};

	/** 겹치지 않는 아이템은 골드가 넉넉해도 하나씩 산다. */
	FShopChoice ShopBuy(const MmoData::FGameData& Data, const MmoWorld::FInventory& Inventory, uint32_t ItemId);
	FShopChoice ShopSell(const MmoData::FGameData& Data, const MmoWorld::FInventory& Inventory, uint32_t Slot);

	/** 강화할 수 있는 장비 하나: 입은 장비의 칸이나 인벤토리의 칸. */
	struct FEnchantTarget
	{
		uint32_t Index = 0;
		bool bWorn = false;
	};

	/** 강화 창의 대상 목록(35): 입은 장비 먼저, 그 뒤에 가방의 장비. 칸의 차례대로다. */
	std::vector<FEnchantTarget> EnchantTargets(const MmoData::FGameData& Data, const MmoWorld::FInventory& Inventory);

	/** 강화 창에서 고른 대상(35). */
	struct FEnchantChoice
	{
		/** 고른 칸에 아이템이 있다(강화가 실패해 사라졌으면 거짓). */
		bool bFound = false;
		const portfolio::mmo::data::ItemsRow* Item = nullptr;

		/** 지금 강화 단계. */
		uint32_t Enchant = 0;

		/** 다음 단계의 성공 확률. 없으면 이미 최대 단계다. */
		std::optional<double> Chance;

		/** 실패하면 사라질 수 있다(확인 팝업을 거침). */
		bool bRisky = false;

		/** 강화하기를 누를 수 있다: 다음 단계가 있고 주문서가 있다. */
		bool bCanGo = false;

		/** 가진 주문서의 수. */
		uint32_t Scrolls = 0;
	};

	/** Target이 없으면 고르지 않은 것이다. */
	FEnchantChoice EnchantChoice(const MmoData::FGameData& Data, const MmoWorld::FInventory& Inventory, uint32_t ScrollItemId, std::optional<FEnchantTarget> Target);
}
