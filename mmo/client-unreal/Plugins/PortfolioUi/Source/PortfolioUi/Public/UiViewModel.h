#pragma once

#include "CoreMinimal.h"

#include "INotifyFieldValueChanged.h"
#include "FieldNotificationDeclaration.h"
#include "FieldNotificationDelegate.h"
#include "UObject/Object.h"

#include "UiViewModel.generated.h"

/**
 * 화면 뷰모델의 기반. 화면에 보일 값(글, 색, 보임)을 FieldNotify 속성으로 가지고, 값이 달라진 속성만 알린다.
 * 위젯의 C++이 그 속성의 알림을 구독해(UI_BIND) 위젯에 넣으므로, 위젯은 틱에서 모델을 읽지 않는다.
 * 알림은 엔진의 FieldNotification 모듈(UWidget이 쓰는 것)이고 플러그인을 쓰지 않는다: 이 클래스가 INotifyFieldValueChanged를 직접 구현한다.
 * 모델이 바뀐 것을 스스로 알리지 못해도 되게, 화면 관리자가 프레임마다 한 번 Update를 부른다. 무엇을 읽을지는 게임의 자식 클래스가 정한다.
 */
UCLASS(Abstract)
class PORTFOLIOUI_API UUiViewModel : public UObject, public INotifyFieldValueChanged
{
	GENERATED_BODY()

public:
	/** 필드의 목록(UHT가 FieldNotify 속성으로 자식 클래스의 것을 만든다). 기반에는 필드가 없다. */
	struct FFieldNotificationClassDescriptor : public ::UE::FieldNotification::IClassDescriptor
	{
	};

	virtual FDelegateHandle AddFieldValueChangedDelegate(UE::FieldNotification::FFieldId FieldId, FFieldValueChangedDelegate Delegate) override final;
	virtual bool RemoveFieldValueChangedDelegate(UE::FieldNotification::FFieldId FieldId, FDelegateHandle Handle) override final;
	virtual int32 RemoveAllFieldValueChangedDelegates(FDelegateUserObjectConst UserObject) override final;
	virtual int32 RemoveAllFieldValueChangedDelegates(UE::FieldNotification::FFieldId FieldId, FDelegateUserObjectConst UserObject) override final;
	virtual const UE::FieldNotification::IClassDescriptor& GetFieldNotificationDescriptor() const override;
	virtual void BroadcastFieldValueChanged(UE::FieldNotification::FFieldId FieldId) override;

	/** 화면 관리자가 만든 직후 한 번 부른다. 바깥의 신호로 바뀌는 뷰모델이 여기서 그 신호에 건다. */
	virtual void Start() {}

	/** 화면 관리자가 프레임마다 한 번 부른다. 보일 값이 그대로면 하는 일이 없어야 한다. */
	virtual void Update() PURE_VIRTUAL(UUiViewModel::Update, );

protected:
	/** 값이 달라졌을 때만 넣고 알린다(UI_SET). */
	template <typename T, typename U = T>
	bool SetField(T& Value, const U& NewValue, UE::FieldNotification::FFieldId FieldId)
	{
		if (Value == NewValue)
		{
			return false;
		}
		Value = NewValue;
		BroadcastFieldValueChanged(FieldId);
		return true;
	}

	/** 글은 내용으로 견준다(UI_SET_TEXT). FText::FromString으로 만든 글은 내용이 같아도 IdenticalTo가 다르다고 답해 매번 알리게 된다. */
	bool SetText(FText& Value, const FText& NewValue, UE::FieldNotification::FFieldId FieldId);

private:
	UE::FieldNotification::FFieldMulticastDelegate Delegates;
};

/** 속성을 견줘 달라졌을 때만 넣고 알린다. */
#define UI_SET(MemberName, NewValue) \
	SetField(MemberName, NewValue, ThisClass::FFieldNotificationClassDescriptor::MemberName)

/** 값을 이미 고친 속성을 알린다(배열처럼 통째로 견주지 않는 것). */
#define UI_NOTIFY(MemberName) \
	BroadcastFieldValueChanged(ThisClass::FFieldNotificationClassDescriptor::MemberName)

/** 글 속성을 내용으로 견줘 달라졌을 때만 넣고 알린다. */
#define UI_SET_TEXT(MemberName, NewValue) \
	SetText(MemberName, NewValue, ThisClass::FFieldNotificationClassDescriptor::MemberName)

namespace UiBind
{
	/** 화면(UUserWidget)의 위젯을 이름으로 찾는다. C++ 멤버(BindWidget)가 없는 위젯과 번호가 붙은 위젯에 쓴다. 없으면 위젯을 다시 생성해야 한다. */
	template <typename TWidget, typename TOwner>
	TWidget* Find(TOwner& Owner, const TCHAR* Name)
	{
		TWidget* Found = Cast<TWidget>(Owner.GetWidgetFromName(Name));
		checkf(Found, TEXT("%s has no %s named %s. Regenerate the widget blueprint."), *Owner.GetClass()->GetName(), *TWidget::StaticClass()->GetName(), Name);
		return Found;
	}

	/** 지금 값을 넣고, 필드가 알릴 때마다 다시 넣는다. 구독은 Owner(위젯)가 없어지면 함께 없어진다. */
	template <typename TApply>
	void To(UObject& Owner, UUiViewModel& ViewModel, UE::FieldNotification::FFieldId FieldId, TApply Apply)
	{
		Apply();
		ViewModel.AddFieldValueChangedDelegate(FieldId, INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateWeakLambda(&Owner, [Apply](UObject*, UE::FieldNotification::FFieldId) { Apply(); }));
	}
}

/**
 * 뷰모델의 필드를 위젯의 세터에 한 방향으로 묶는다(위젯의 C++에서 씀): UI_BIND(ViewModel, GoldText, GoldLabel, SetText).
 * 없는 필드나 세터, 형이 어긋난 것은 컴파일 오류다. 같은 위젯이 같은 뷰모델을 다시 묶을 때는 먼저 RemoveAllFieldValueChangedDelegates(this)를 부른다.
 */
#define UI_BIND(ViewModel, FieldName, Target, Setter) \
	UiBind::To(*this, ViewModel, std::remove_reference_t<decltype(ViewModel)>::FFieldNotificationClassDescriptor::FieldName, \
		[BoundTarget = Target, BoundSource = &(ViewModel)] { BoundTarget->Setter(BoundSource->FieldName); })
