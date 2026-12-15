#pragma once

// 아이템 칸과 아이템 상세 창에 무엇을 보일지 정한다(엔진 없는 코드). 뷰모델이 이 값을 글, 색, 보임으로 옮긴다.
// 규칙(무엇을 쓸 수 있는지, 어떤 줄을 보이는지)만 여기에 두고, 문장과 모양은 두지 않는다.
#include <cstdint>
#include <optional>
#include <vector>

#include "Data/GameData.h"
#include "World/Inventory.h"
#include "World/WorldState.h"

namespace MmoScreen
{
	/** 아이템 칸 하나에 보일 것. */
	struct FItemSlotView
	{
		/** 없으면 빈 칸이다(빈 칸이거나 테이블에 없는 아이템). */
		const portfolio::mmo::data::ItemsRow* Item = nullptr;
		/** 0이면 수를 쓰지 않는다(겹치지 않는 아이템, 수 없이 그리는 칸). */
		uint32_t Count = 0;
	};

	/** 아이템과 겹친 수로 칸을 정한다. 겹치는 아이템만 수를 쓴다. */
	FItemSlotView SlotView(const MmoData::FGameData& Data, uint32_t ItemId, uint32_t Count);

	/** 장비의 능력치 한 줄: Strings의 키, 테이블의 값, 지금 입은 것과의 차이. */
	struct FItemStatLine
	{
		const char* Key = "";
		uint32_t Value = 0;
		int32_t Change = 0;
	};

	/** 아이템 상세 창(32–36)에 보일 것. */
	struct FItemDetailView
	{
		const portfolio::mmo::data::ItemsRow* Item = nullptr;
		/** 필요 레벨과 직업. 스킬북(36)은 Items의 열이 아니라 가르치는 Skills의 줄의 것이다. */
		std::optional<uint32_t> Level;
		std::optional<uint32_t> Class;
		/** 쓰기 버튼: 지금 쓸 수 있는 종류(물약, 귀환, 스킬북)이고 입은 것이 아니다. */
		bool bUsable = false;
		/** 퀵슬롯에 올리는 줄: 물약이고 입은 것이 아니다. */
		bool bQuickslot = false;
		/** 떨어뜨리기 버튼: 입지 않은 것만. */
		bool bDroppable = false;
		/** 강화 버튼: 강화 주문서(35). */
		bool bEnchant = false;
		/** 장비다: 능력치 줄과 입기·벗기 버튼을 보인다(34). */
		bool bGear = false;
		/** 입은 장비를 보는 중이다: 능력치 줄에 차이를 붙이지 않고 버튼은 벗기다. */
		bool bWorn = false;
		/** 값과 차이가 모두 0인 줄은 뺀 능력치 줄. */
		std::vector<FItemStatLine> Stats;
		/** 입을 수 없는 까닭. 입을 수 있거나 볼 것이 없으면(입은 것, 내 캐릭터를 모름) NONE이다. */
		portfolio::mmo::FailReason EquipFail = portfolio::mmo::FAIL_REASON_NONE;
	};

	/** 인벤토리 칸(bEquipment면 입은 장비의 칸)의 상세. 칸이 비었거나 테이블에 없는 아이템이면 nullopt다(창을 닫음). */
	std::optional<FItemDetailView> ItemDetail(const MmoData::FGameData& Data, const MmoWorld::FInventory& Inventory, const MmoWorld::FEntity* Me, uint32_t Slot, bool bEquipment);
}
