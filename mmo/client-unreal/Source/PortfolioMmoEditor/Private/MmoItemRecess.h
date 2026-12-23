#pragma once

class UTexture2D;

/** 가방과 거래 창이 공유하는 칸 안쪽의 가죽과 청동 턱을 굽는다. */
UTexture2D* BakeItemRecess();

/** 버튼의 금속 판 셋(T_PlateIron, T_PlateGold, T_PlateBlood)을 굽는다. 상태는 생성기가 색을 곱해 만든다. */
bool BakePlates();

/** 체력·마나·시전·경험치 바의 채움(T_GaugeHp, T_GaugeMp, T_GaugeCast, T_GaugeExp)을 굽는다. 색이 그림에 들어 있어 곱하지 않는다. */
bool BakeGauges();
