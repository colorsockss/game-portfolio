#pragma once

#include "CoreMinimal.h"
#include <string>

#include "MVVMViewModelBase.h"

#include "MmoViewModel.generated.h"

class AMmoPlayerController;
enum class EMmoCue : uint8;
class UMmoSession;
class UMmoUiManager;
class UUserWidget;

/**
 * 화면 뷰모델의 기반(MVVM). 엔진 없는 모델(World/)과 화면의 규칙(Screen/)에서 화면에 보일 값(글, 색, 보임)을 만들어 FieldNotify 속성으로 가진다.
 * 위젯 블루프린트의 바인딩(생성기가 씀)이 그 속성을 위젯에 넣으므로, 위젯은 틱에서 모델을 읽지 않는다.
 * 모델은 엔진이 없어 바뀐 것을 스스로 알리지 못한다. 그래서 UI 관리자가 프레임마다 한 번 Refresh를 부르고, 뷰모델은 값이 달라진 속성만 알린다.
 * 화면의 명령(쓰기, 입기 등)도 뷰모델의 함수이고, 위젯은 버튼을 그 함수에 잇기만 한다.
 */
UCLASS(Abstract)
class PORTFOLIOMMO_API UMmoViewModel : public UMVVMViewModelBase
{
	GENERATED_BODY()

public:
	/** 화면 관리자가 만든 직후 한 번 부른다. 세션의 신호(패킷, 연결, 끊김)로 바뀌는 뷰모델이 여기서 그 신호에 건다. */
	virtual void Start() {}

	/** 모델을 다시 읽어 화면에 보일 값을 채운다. 모델의 판(Version)과 언어가 그대로면 하는 일이 없어야 한다. */
	virtual void Refresh(UMmoSession& Session) PURE_VIRTUAL(UMmoViewModel::Refresh, );

	/**
	 * 위젯 블루프린트에서 그 클래스의 뷰모델 자리의 이름. 생성기(자리를 만듦)와 실행 중(뷰모델을 넣음)이 이 규칙 하나를 쓴다.
	 * 한 화면에 같은 클래스가 여럿이면(퀵슬롯 8칸) Index를 붙인다.
	 */
	static FName SlotName(const UClass* Class, int32 Index = INDEX_NONE);

	/** 위젯의 뷰모델 자리(생성기의 ViewModel이 만듦)에 넣는다. 자리가 없으면 위젯을 다시 생성해야 한다. */
	static void SetOn(UUserWidget& Widget, UMmoViewModel& ViewModel, int32 Index = INDEX_NONE);

	/** 그 자리를 비운다(되돌려진 목록의 칸이 옛 항목을 따라 그리지 않게). */
	static void ClearOn(UUserWidget& Widget, const UClass* Class, int32 Index = INDEX_NONE);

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

	/**
	 * 글의 내용이 달라졌을 때만 넣고 알린다(MMO_SET_TEXT). 엔진의 SetPropertyValue는 글을 IdenticalTo로 견주는데, FText::FromString으로 만든 글은
	 * 내용이 같아도 다르다고 답해 매번 알리게 된다.
	 */
	bool SetText(FText& Value, const FText& NewValue, UE::FieldNotification::FFieldId FieldId);
};

/** 글 속성을 내용으로 견줘 달라졌을 때만 넣고 알린다. */
#define MMO_SET_TEXT(MemberName, NewValue) \
	SetText(MemberName, NewValue, ThisClass::FFieldNotificationClassDescriptor::MemberName)
