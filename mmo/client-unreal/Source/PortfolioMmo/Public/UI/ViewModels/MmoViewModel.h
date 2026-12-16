#pragma once

#include "CoreMinimal.h"
#include <string>

#include "INotifyFieldValueChanged.h"
#include "FieldNotificationDeclaration.h"
#include "FieldNotificationDelegate.h"
#include "UObject/Object.h"

#include "MmoViewModel.generated.h"

class AMmoPlayerController;
enum class EMmoCue : uint8;
class UMmoSession;
class UMmoUiManager;

/**
 * 화면 뷰모델의 기반. 엔진 없는 모델(World/)과 화면의 규칙(Screen/)에서 화면에 보일 값(글, 색, 보임)을 만들어 FieldNotify 속성으로 가진다.
 * 위젯의 C++이 그 속성의 알림을 구독해(MMO_BIND) 위젯에 넣으므로, 위젯은 틱에서 모델을 읽지 않는다.
 * 알림은 엔진의 FieldNotification 모듈(UWidget이 쓰는 것)이고 플러그인을 쓰지 않는다: 이 클래스가 INotifyFieldValueChanged를 직접 구현한다.
 * 모델은 엔진이 없어 바뀐 것을 스스로 알리지 못한다. 그래서 UI 관리자가 프레임마다 한 번 Refresh를 부르고, 뷰모델은 값이 달라진 속성만 알린다.
 * 화면의 명령(쓰기, 입기 등)도 뷰모델의 함수이고, 위젯은 버튼을 그 함수에 잇기만 한다.
 */
UCLASS(Abstract)
class PORTFOLIOMMO_API UMmoViewModel : public UObject, public INotifyFieldValueChanged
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

	/** 화면 관리자가 만든 직후 한 번 부른다. 세션의 신호(패킷, 연결, 끊김)로 바뀌는 뷰모델이 여기서 그 신호에 건다. */
	virtual void Start() {}

	/** 모델을 다시 읽어 화면에 보일 값을 채운다. 모델의 판(Version)과 언어가 그대로면 하는 일이 없어야 한다. */
	virtual void Refresh(UMmoSession& Session) PURE_VIRTUAL(UMmoViewModel::Refresh, );

protected:
	/** 이 뷰모델을 가진 화면 관리자(관리자가 만든 뷰모델과 그 뷰모델이 만든 칸만 부른다). */
	UMmoUiManager& Ui() const;
	UMmoSession& Session() const;

	/** 내 컨트롤러. 월드에 들어가기 전에는 없다. */
	AMmoPlayerController* Controller() const;

	/** UI의 소리를 튼다(성공·실패의 소리 등). */
	void PlayUi(EMmoCue Cue) const;

	/** 테이블의 이름 키(Strings)를 지금 언어의 글로. */
	static FText Named(const UMmoSession& InSession, const std::string& Key);

	/** 값이 달라졌을 때만 넣고 알린다(MMO_SET). */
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

	/** 글은 내용으로 견준다(MMO_SET_TEXT). FText::FromString으로 만든 글은 내용이 같아도 IdenticalTo가 다르다고 답해 매번 알리게 된다. */
	bool SetText(FText& Value, const FText& NewValue, UE::FieldNotification::FFieldId FieldId);

private:
	UE::FieldNotification::FFieldMulticastDelegate Delegates;
};

/** 속성을 견줘 달라졌을 때만 넣고 알린다. */
#define MMO_SET(MemberName, NewValue) \
	SetField(MemberName, NewValue, ThisClass::FFieldNotificationClassDescriptor::MemberName)

/** 값을 이미 고친 속성을 알린다(배열처럼 통째로 견주지 않는 것). */
#define MMO_NOTIFY(MemberName) \
	BroadcastFieldValueChanged(ThisClass::FFieldNotificationClassDescriptor::MemberName)

/** 글 속성을 내용으로 견줘 달라졌을 때만 넣고 알린다. */
#define MMO_SET_TEXT(MemberName, NewValue) \
	SetText(MemberName, NewValue, ThisClass::FFieldNotificationClassDescriptor::MemberName)

namespace MmoBind
{
	/** 화면(UUserWidget)의 위젯을 이름으로 찾는다. C++ 멤버(BindWidget)가 없는 위젯과 번호가 붙은 위젯에 쓴다. 없으면 위젯을 다시 생성해야 한다. */
	template <typename TWidget, typename TOwner>
	TWidget* Find(TOwner& Owner, const TCHAR* Name)
	{
		TWidget* Found = Cast<TWidget>(Owner.GetWidgetFromName(Name));
		checkf(Found, TEXT("%s has no %s named %s. Run the MmoCreateWidgets commandlet."), *Owner.GetClass()->GetName(), *TWidget::StaticClass()->GetName(), Name);
		return Found;
	}

	/** 지금 값을 넣고, 필드가 알릴 때마다 다시 넣는다. 구독은 Owner(위젯)가 없어지면 함께 없어진다. */
	template <typename TApply>
	void To(UObject& Owner, UMmoViewModel& ViewModel, UE::FieldNotification::FFieldId FieldId, TApply Apply)
	{
		Apply();
		ViewModel.AddFieldValueChangedDelegate(FieldId, INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateWeakLambda(&Owner, [Apply](UObject*, UE::FieldNotification::FFieldId) { Apply(); }));
	}
}

/**
 * 뷰모델의 필드를 위젯의 세터에 한 방향으로 묶는다(위젯의 C++에서 씀): MMO_BIND(ViewModel, GoldText, GoldLabel, SetText).
 * 없는 필드나 세터, 형이 어긋난 것은 컴파일 오류다. 같은 위젯이 같은 뷰모델을 다시 묶을 때는 먼저 RemoveAllFieldValueChangedDelegates(this)를 부른다.
 */
#define MMO_BIND(ViewModel, FieldName, Target, Setter) \
	MmoBind::To(*this, ViewModel, std::remove_reference_t<decltype(ViewModel)>::FFieldNotificationClassDescriptor::FieldName, \
		[BoundTarget = Target, BoundSource = &(ViewModel)] { BoundTarget->Setter(BoundSource->FieldName); })
