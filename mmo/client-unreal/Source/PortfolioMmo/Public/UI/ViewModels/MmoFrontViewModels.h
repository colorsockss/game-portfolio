#pragma once

#include "CoreMinimal.h"
#include "Components/SlateWrapperTypes.h"
#include "UI/ViewModels/MmoViewModel.h"
#include "MmoFrontViewModels.generated.h"

namespace portfolio::mmo
{
	class Packet;
	enum CharacterClass : int;
}

/**
 * 로그인 화면: 아이디를 받아 세션(UMmoSession)에 로그인을 맡기고, LoginResult나 Kicked, 연결 끊김을 상태 줄에 보인다.
 * 화면이 닫혀 있어도 세션을 계속 들으므로, 게임 중에 끊긴 까닭도 다시 열릴 때 보인다.
 */
UCLASS()
class PORTFOLIOMMO_API UMmoLoginViewModel : public UMmoViewModel
{
	GENERATED_BODY()

public:
	virtual void Start() override;
	virtual void Refresh(UMmoSession& InSession) override {}

	/** 화면이 뜰 때: 아이디가 비었으면 마지막으로 쓴 ID(77)를 채운다. */
	void Open();

	/** 그 아이디로 로그인한다. 버튼과 명령줄의 -MmoLogin이 부른다. */
	void LogIn(const FString& Id);

	bool IsWaiting() const { return bLogInWaiting; }

private:
	void HandleConnected();
	void HandlePacket(const portfolio::mmo::Packet& Packet);
	void HandleClosed(const FString& Reason);

public:
	/** 아이디 칸에 넣을 글. 로그인할 때와 화면이 뜰 때만 바뀐다(치는 글은 칸이 가진다). */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText LoginId;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText Status;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	bool bLogInWaiting = false;

private:

	/** 로그인 실패나 Kicked를 이미 보여 줬다. 뒤따르는 연결 끊김으로 그 메시지를 덮지 않는다. */
	bool bExplained = false;
};

/** 캐릭터 선택 화면의 칸 하나: 이름, 직업과 레벨(빈 칸이면 빈 칸의 글), 누를 수 있는지, 고른 칸인지. 값은 UMmoCharacterSelectViewModel이 넣는다. */
UCLASS()
class PORTFOLIOMMO_API UMmoCharacterSlotViewModel : public UMmoViewModel
{
	GENERATED_BODY()

public:
	void Set(const FText& InTitle, const FText& InDetail, bool bInAllowed, bool bInSelected, int32 InCharacterClass);

public:
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText Title;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText Detail;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	int32 CharacterClass = 0;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	bool bAllowed = false;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	bool bSelected = false;
};

/**
 * 캐릭터 선택 화면: 계정의 캐릭터 4칸, 고른 칸, 시작과 만들기 버튼, 상태 줄. 목록은 세션이 가진 마지막 CharacterList다.
 * 고른 캐릭터의 직업과 입은 무기(38)도 내어, 화면이 그 미리 보기(34)를 세운다.
 */
UCLASS()
class PORTFOLIOMMO_API UMmoCharacterSelectViewModel : public UMmoViewModel
{
	GENERATED_BODY()

public:
	static constexpr int32 SlotCount = 4;

	virtual void Start() override;
	virtual void Refresh(UMmoSession& InSession) override;

	const TArray<TObjectPtr<UMmoCharacterSlotViewModel>>& GetSlots() const { return Slots; }
	int32 GetPreviewClass() const { return PreviewClass; }
	int32 GetPreviewWeapon() const { return PreviewWeapon; }

	/** 화면이 뜰 때(처음이거나 월드에서 돌아옴): 첫 캐릭터를 고르고 상태 줄을 비운다. */
	void Open();
	void Select(int32 Index);

	/** 만들기 창에서 고른 직업의 모습(시작 무기를 든)을 미리 보인다. 0이면 고른 캐릭터로 돌아간다. */
	void TryClass(uint32 Class);

	/** 고른 캐릭터로 월드에 들어간다. */
	void Enter();

private:
	void HandlePacket(const portfolio::mmo::Packet& Packet);

	/** 칸과 버튼을 세션의 목록과 고른 칸에 맞춘다. */
	void Show();

	/** 명령줄에 -MmoEnter가 있으면 처음 한 번 첫 캐릭터로 들어간다(개발용. -MmoLogin과 함께 써서 클릭 없이 월드까지 간다). */
	void EnterFromCommandLine();

	UPROPERTY()
	TArray<TObjectPtr<UMmoCharacterSlotViewModel>> Slots;

public:
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText Status;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	bool bEnterAllowed = false;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	bool bCreateAllowed = false;

	/** 고른 캐릭터의 직업. 고른 것이 없으면 0. */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	int32 PreviewClass = 0;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	int32 PreviewWeapon = 0;

	/** 제목과 칸, 버튼. 만들기 창이 같은 자리에 뜨는 동안 숨긴다. */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	ESlateVisibility ListVisibility = ESlateVisibility::SelfHitTestInvisible;

private:

	/** 고른 칸. 없으면 INDEX_NONE. */
	int32 Selected = INDEX_NONE;

	/** 만들기 창이 보이는 직업. 창이 없으면 0. */
	uint32 TriedClass = 0;

	/** 마지막으로 그린 캐릭터 수. 목록이 늘었는지 본다. */
	int32 ShownCount = 0;

	/** EnterWorld를 보내고 답을 기다린다. */
	bool bEntering = false;

	uint32 ShownLanguage = 0;
};

/**
 * 캐릭터 만들기(캐릭터 선택 위의 팝업): 직업(기사, 마법사, 엘프 궁수)과 체험 캐릭터(94)를 고르고 이름으로 만든다. 성공하면 닫는다.
 * 이름의 형식과 겹침은 서버가 검사하고, 실패하면 그 까닭을 보인다.
 */
UCLASS()
class PORTFOLIOMMO_API UMmoCharacterCreateViewModel : public UMmoViewModel
{
	GENERATED_BODY()

public:
	virtual void Start() override;
	virtual void Refresh(UMmoSession& InSession) override {}

	/** 팝업이 뜰 때: 기사를 고르고 상태 줄을 비운다. 체험 캐릭터는 서버가 만들 수 있다고 알렸을 때만 보인다. */
	void Open();

	/** 팝업이 닫힐 때: 미리 보기를 고른 캐릭터로 돌린다. */
	void Close();
	void PickClass(portfolio::mmo::CharacterClass Class);
	void ToggleDemo();
	void Create(const FString& Name);

private:
	void HandlePacket(const portfolio::mmo::Packet& Packet);

public:
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText NameHint;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText Status;

	/** 고른 직업의 설명. */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	FText Description;

	/** 고른 직업. 특성과 스킬(아래의 세 배열)을 채운 뒤에 알린다. */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	int32 PickedClass = 0;

	/** 최대 레벨의 체력, 공격력, 방어력과 기본 공격의 사거리. 세 직업 중 가장 큰 값이 1이다. */
	UPROPERTY()
	TArray<float> Traits;

	UPROPERTY()
	TArray<TObjectPtr<UTexture2D>> SkillIcons;

	UPROPERTY()
	TArray<FText> SkillNames;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	bool bKnightSelected = true;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	bool bMageSelected = false;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	bool bArcherSelected = false;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	bool bDemoSelected = false;

	UPROPERTY(BlueprintReadOnly, FieldNotify)
	ESlateVisibility DemoVisibility = ESlateVisibility::Collapsed;

	/** CreateCharacter를 보내고 답을 기다린다. */
	UPROPERTY(BlueprintReadOnly, FieldNotify)
	bool bCreateWaiting = false;
};
