#pragma once

class UMmoBandViewModel;
class UUserWidget;

namespace MmoBand
{
	/** 결과의 띠(생성기의 ResultBand)를 가진 화면(제작, 강화)을 띠의 뷰모델에 묶는다. */
	void Bind(UUserWidget& Widget, UMmoBandViewModel& Model);
}
