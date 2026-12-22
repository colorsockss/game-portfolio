#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameUserSettings.h"

#include "MmoGameUserSettings.generated.h"

/**
 * 기기에 남기는 설정(77). 서버에는 남기지 않는다. 엔진의 GameUserSettings.ini에 함께 쓰고(DefaultEngine.ini의 GameUserSettingsClassName), 바꿀 때마다 Apply로
 * 바로 적용한 뒤 저장한다. 그래픽 품질의 세 단계(낮음·중간·높음)는 엔진의 scalability 1·2·3단계이고(111), 고른 단계는 엔진이 같은 파일의 [ScalabilityGroups]에 남긴다.
 * 엔진의 값(해상도 배율, 시야 거리, 그림자, 반사, 블룸, 선명도)은 Config의 scalability 파일에, 게임만의 값은 표 하나(Levels)에 둔다.
 */
UCLASS(config = GameUserSettings)
class PORTFOLIOMMO_API UMmoGameUserSettings : public UGameUserSettings
{
	GENERATED_BODY()

public:
	/** 그래픽 품질 한 단계에서 게임이 정하는 값(엔진에 대응하는 scalability 그룹이 없는 것). */
	struct FLevel
	{
		/** 그림자를 드리우는 캐릭터: 0 없음, 1 내 캐릭터만, 2 가까운 캐릭터까지(59. 그림자의 품질은 scalability의 ShadowQuality). */
		int32 Shadows;
		/** 동시에 켜는 이펙트 수의 상한(27의 풀). */
		int32 MaxEffects;
		/** 그릴 캐릭터 수(59가 씀). */
		int32 DrawCharacters;
		/** 내 캐릭터와 착용 장비의 UV 밀도에 곱할 스트리밍 요청 배율. */
		float PlayerTextureScale;
	};

	static const FLevel Levels[3];

	static UMmoGameUserSettings& Get();

	/** 효과음과 배경음의 크기(0–1). */
	UPROPERTY(config)
	float EffectVolume = 1.0f;

	UPROPERTY(config)
	float MusicVolume = 0.7f;

	/** 프레임 상한(30, 60, 0 제한 없음. 제한 없음은 PC만). */
	UPROPERTY(config)
	int32 FrameCap = 60;

	/** 언어("ko", "en"). 비면 기기의 언어가 한국어면 한국어, 아니면 영어다. */
	UPROPERTY(config)
	FString Language;

	/** 맞았을 때 카메라 흔들림(92). */
	UPROPERTY(config)
	bool bCameraShake = true;

	/** 마지막으로 쓴 ID. 로그인 화면이 채워 둔다. */
	UPROPERTY(config)
	FString LastLoginId;

	/** 조작 안내(94)를 본 캐릭터("서버 주소|캐릭터 번호"). */
	UPROPERTY(config)
	TArray<FString> GuideSeen;

	/**
	 * 그래픽 품질(0 낮음, 1 중간, 2 높음). 엔진의 scalability 단계에서 읽는다: 고른 적이 없으면 기기 프로파일이 정한 단계다
	 * (그룹마다 다르면 가장 낮은 것. 엔진의 0·1단계가 낮음).
	 */
	int32 QualityLevel() const;

	/** 그래픽 품질을 고른다: 엔진의 scalability 그룹을 모두 그 단계로 둔다. ApplyMmo가 적용한다. */
	void SetQualityLevel(int32 Level);

	/** 정하지 않았으면 기기의 언어로 고른 언어("ko"나 "en"). */
	FString LanguageCode() const;

	/** 지금 값을 엔진(프레임 상한, scalability 단계, 카메라 흔들림)과 World의 연출(소리의 두 크기, 이펙트 상한)에 적용한다. World가 없으면 연출은 건너뛴다. */
	void ApplyMmo(UWorld* World);
};
