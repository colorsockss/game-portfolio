#pragma once

class UTexture2D;

/** 아이템 칸의 명암(T_ItemTile)을 굽는다. 등급의 색을 곱해 쓴다. */
UTexture2D* BakeItemTile();

/** 버튼의 판 셋(T_PlateIron, T_PlateGold, T_PlateBlood)을 굽는다. 상태는 생성기가 색을 곱해 만든다. */
bool BakePlates();

/** 원형 버튼의 유리 넷(T_RoundIron, T_RoundEmber, T_RoundJade, T_RoundFlame)과 상세 창의 등급 머리띠(T_GradeBand)를 굽는다. */
bool BakeRounds();

/** 전체 지도 위에 덮는 그늘(T_MapVeil): 들판은 어둡게 누르고 전투 지역과 마을은 제 색으로 비우며 금빛 테를 두른다. */
bool BakeMapVeil();

/** 체력·마나·시전·경험치 바의 채움(T_GaugeHp, T_GaugeMp, T_GaugeCast, T_GaugeExp)을 굽는다. 색이 그림에 들어 있어 곱하지 않는다. */
bool BakeGauges();
