#include "UI/MmoTouchScale.h"

#include "UI/MmoButtonWidget.h"

void UMmoTouchScale::SynchronizeProperties()
{
	SetStretch(EStretch::UserSpecified);
	SetUserSpecifiedScale(!IsDesignTime() && UMmoButtonWidget::IsTouchDevice() ? TouchScale : PointerScale);
	Super::SynchronizeProperties();
}
