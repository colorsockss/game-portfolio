#pragma once

class UMmoBandViewModel;
class UUserWidget;

namespace MmoBand
{
	/** 결과의 띠(생성기의 ResultBand)를 가진 화면(제작, 강화)을 띠의 뷰모델에 묶는다. Under는 띠가 뜨는 자리의 글이라 그동안 감춘다. */
	void Bind(UUserWidget& Widget, UMmoBandViewModel& Model, std::initializer_list<const TCHAR*> Under);
}
