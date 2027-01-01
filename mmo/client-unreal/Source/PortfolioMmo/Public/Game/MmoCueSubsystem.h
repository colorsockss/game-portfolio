#pragma once

#include "CoreMinimal.h"
#include "Engine/StreamableManager.h"
#include "Game/MmoCues.h"
#include "Subsystems/WorldSubsystem.h"

#include "MmoCueSubsystem.generated.h"

class AMmoFxActor;
class UAudioComponent;
class UPrimitiveComponent;
class USkeletalMesh;
class UNiagaraComponent;
struct FMmoEntityVisual;
class USoundConcurrency;
class USoundMix;

/** 소리의 묶음(사운드 클래스). 묶음마다 크기를 정한다. */
enum class EMmoSoundGroup : uint8
{
	Effects,
	Music,
};

/**
 * 연출(이펙트와 소리)을 트는 곳. 사건에서 연출 표(UMmoCues)의 줄을 찾아 튼다. 표를 처음 읽을 때 배경음 말고 모든 줄의 에셋을 비동기로
 * 불러오고(104), 배경음은 처음 쓰일 때 불러온다. 다 불러오기 전의 사건은 연출 없이 지나간다.
 *   - 이펙트: Niagara의 컴포넌트 풀(ENCPoolMethod)에서 꺼내 쓰고 끝나면 돌려놓는다. 줄에 모양의 겹(104)이 있으면 그것을 그리는 액터
 *     (AMmoFxActor)도 띄운다(빛도 그 액터가 켬. 105). 동시에 켠 이펙트(Niagara와 모양 액터)가 MaxActiveEffects면 새 것을 틀지 않는다.
 *   - 흔들림: 줄에 Shake가 있고 내 캐릭터가 ShakeRange 안이면 카메라를 흔든다(105. 큰 스킬의 착지).
 *   - 소리: 같은 소리는 한 번에 MaxSameSound개까지(넘으면 가장 오래된 것을 끔). 효과와 배경음 두 묶음이고 SetVolume이 묶음의 크기를 바꾼다.
 *   - 배경음: 내 캐릭터가 있는 구역의 종류가 바뀌면 바꾼다(앞의 것은 줄이며 끔).
 */
UCLASS()
class PORTFOLIOMMO_API UMmoCueSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	/** 동시에 켜는 이펙트 수의 상한. 그래픽 품질의 단계가 정한다(77). */
	int32 MaxActiveEffects = 32;

	void SetEffectLimit(int32 Limit) { MaxActiveEffects = Limit; }

	/** 같은 소리를 한 번에 트는 수의 상한(처음 값). */
	static constexpr int32 MaxSameSound = 8;

	/** 줄의 Shake가 내 카메라를 흔드는 거리(언리얼 단위. 105). */
	static constexpr double ShakeRange = 2000.0;
	/** 흔들림이 이만큼 센 착지는 화면 전체가 연출의 색으로 한순간 번쩍인다. 10 m에서 사라진다. */
	static constexpr float FlashShake = 12.0f;

	/**
	 * 한 번 트는 연출(이펙트와 3D 소리)을 Location에 튼다. Facing은 모양 겹의 방향(시전자가 대상을 보는 쪽), Hold는 시전 동안 남는 겹의
	 * 시간(초), Hue는 겹의 빛깔을 바꿀 색(투명이면 그대로)이다. 모양 액터를 띄웠으면 그것을(시전의 연출을 끊을 때 Finish), 아니면 nullptr.
	 */
	AMmoFxActor* Play(EMmoCue Cue, int32 Kind, int32 Key, const FVector& Location, const FRotator& Facing = FRotator::ZeroRotator, float Hold = 0.0f,
		const FLinearColor& Hue = FLinearColor::Transparent);
	/** Play에서 소리만 낸다. */
	void PlaySound(EMmoCue Cue, int32 Kind, int32 Key, const FVector& Location);

	/** 화살 또는 발광탄을 하나 생성한다. 잔상을 포함해 연출 상한에 한 개로 센다. Skill로 쏜 화살은 그 스킬의 색으로 빛난다(0이면 평타). */
	AMmoFxActor* StartProjectile(int32 Kind, int32 Key, const FMmoEntityVisual* Look, const FVector& Location, int32 Skill = 0);

	/** UI의 소리(2D)를 튼다. */
	void PlayUi(EMmoCue Cue);

	/** 묶음의 크기(0–1). */
	void SetVolume(EMmoSoundGroup Group, float Volume);

	/** 지금 켜져 있는 이펙트 수. */
	int32 ActiveEffects();

	/** 피격 번쩍임의 머티리얼(연출 표의 HitFlash). 표가 없으면 nullptr. */
	UMaterialInterface* HitFlashMaterial();

	/** 스킬에 맞은 몸이 달아오르는 색. 맞는 연출의 빛과 같은 색이고 가장 밝은 성분이 1이다. */
	FLinearColor GlowOf(int32 Skill);

	/** 이 몸에 처음 덧씌우는 재질(피격 섬광, 가림 윤곽, 무기의 빛, 대상 윤곽)의 셰이더를 미리 준비한다. 준비하지 않으면 덧씌우는 순간 몸이 사라졌다 나타난다. */
	void WarmBody(USkeletalMesh* Body);

	/** 연출의 에셋과 셰이더가 모두 준비되었는지. 로딩 화면이 기다린다. */
	bool Ready();

	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	/** 줄을 찾고, 줄의 에셋이 아직 없으면 불러오기를 건다. */
	const FMmoCueRow* Row(EMmoCue Cue, int32 Kind, int32 Key);

	/** 같은 소리의 상한을 지키는 설정(소리마다 하나). */
	USoundConcurrency* ConcurrencyFor(USoundBase* Sound);

	/** 내 캐릭터가 있는 구역의 종류(월드에 없으면 0). */
	int32 MyZoneKind() const;
	/** 그 자리의 땅에서 이는 먼지의 색. 흙이면 투명(표의 색을 그대로 쓴다). */
	FLinearColor GroundDust(const FVector& Location) const;

	UPROPERTY()
	TObjectPtr<UMmoCues> Cues;

	UPROPERTY()
	TArray<TObjectPtr<UNiagaraComponent>> Active;

	/** 띄운 모양 액터(스스로 없어짐). */
	TArray<TWeakObjectPtr<AMmoFxActor>> Shapes;

	UPROPERTY()
	TMap<TObjectPtr<USoundBase>, TObjectPtr<USoundConcurrency>> Concurrencies;

	UPROPERTY()
	TObjectPtr<USoundMix> Mix;

	UPROPERTY()
	TObjectPtr<UAudioComponent> Music;

	/** 지금 트는 배경음의 구역 종류(-1이면 아직 정하지 않음). */
	int32 MusicZoneKind = -1;

	/** 켠 이펙트 수를 로그에 남기는 주기(초)와 다음 때. 풀이 늘지 않고 상한을 넘지 않는지 보는 데 쓴다. */
	static constexpr double LogSeconds = 10.0;
	double NextLog = 0.0;

	FStreamableManager Streamable;

	/** 불러온 에셋을 잡아 두는 핸들. 버리면 아무것도 가리키지 않는 에셋이 GC에 지워지고(Requested에 있어 다시 부르지 않음) 연출이 사라진다(104에서 고침). */
	TArray<TSharedPtr<FStreamableHandle>> Loads;
	TSet<FSoftObjectPath> Requested;

	/** 연출의 셰이더를 준비한다. 패키지는 처음 그릴 때에야 셰이더를 만들고 그동안 그 메시를 그리지 않아, 짧은 연출은 통째로 빠진다. */
	void Warm();
	/** 준비가 끝날 때까지 잡아 두는 보이지 않는 컴포넌트. */
	UPROPERTY()
	TArray<TObjectPtr<UPrimitiveComponent>> Warming;
	TSet<TWeakObjectPtr<USkeletalMesh>> WarmBodies;
};
