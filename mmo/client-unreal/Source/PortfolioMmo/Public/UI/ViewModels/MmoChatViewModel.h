#pragma once

#include "CoreMinimal.h"
#include "Components/SlateWrapperTypes.h"
#include "UI/ViewModels/MmoViewModel.h"

#include "MmoChatViewModel.generated.h"

/**
 * HUD의 채팅창(41): 세션의 채팅 기록(FChatLog)의 줄, 보낼 채널, 두 입력 칸의 안내 글.
 * 줄은 수가 바뀌는 목록이라 바인딩 대신 위젯이 Lines 필드의 알림을 받아 글 위젯을 만든다(줄의 색은 위젯의 스타일이 종류로 고름).
 */
UCLASS()
class PORTFOLIOMMO_API UMmoChatViewModel : public UMmoViewModel
{
	GENERATED_BODY()

public:
	virtual void Refresh(UMmoSession& InSession) override;

	const TArray<FText>& GetLines() const { return Lines; }

	/** 줄마다의 종류(MmoWorld::EChatKind의 값). Lines와 같은 차례다. */
	const TArray<int32>& GetLineKinds() const { return LineKinds; }

	/** 채널을 다음 것으로 돌린다(주변 → 파티 → 전체 → 귓속말). */
	void CycleChannel();

	/** 채널을 귓속말로 바꾼다(대상 정보창의 귓속말 버튼). */
	void StartWhisper();

	/** 입력한 줄을 지금 채널로 보낸다. /로 시작하는 줄은 개발 명령(68)이다. */
	void Send(const FString& Text, const FString& To);

	/** Constants의 채팅 길이(UTF-8 바이트)를 넘는 글을 잘라 돌려준다. */
	FString Trim(const FString& Text) const;

private:
	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	TArray<FText> Lines;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	FText ChannelLabel;

	/** 받는 사람의 칸은 귓속말일 때만 보인다. */
	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	ESlateVisibility ToVisibility = ESlateVisibility::Collapsed;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	FText Hint;

	UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
	FText ToHint;

	TArray<int32> LineKinds;

	/** 보낼 채널(portfolio::mmo::ChatChannel의 값). 처음은 주변이다. */
	int32 Channel = 1;
	int32 ShownChannel = -1;
	uint64 ShownRevision = MAX_uint64;
	uint32 ShownLanguage = MAX_uint32;
};
