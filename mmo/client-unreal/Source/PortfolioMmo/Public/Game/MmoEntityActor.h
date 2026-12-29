#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

#include "MmoEntityActor.generated.h"

class UCapsuleComponent;
class USkeletalMeshComponent;
class UStaticMeshComponent;

/**
 * 시야 안의 다른 개체 하나. UMmoEntitySubsystem이 만들고 지우고, 모습을 입히고, 프레임마다 보간한 자리에 놓고 달리는 속도를 넣는다.
 * 액터의 틱과 이동 컴포넌트는 두지 않고 충돌도 없다(서버가 개체끼리 막지 않는다). 누르기(대상 고르기)만 받는 캡슐이 Visibility 채널을 막는다.
 * 루트는 지면에 있다.
 */
UCLASS()
class AMmoEntityActor : public AActor
{
	GENERATED_BODY()

public:
	AMmoEntityActor();
	void FitLootPick();

	/** 쓰러진 몸은 누르기를 통과시켜, 시체에 가려진 땅과 다른 몬스터를 누를 수 있게 한다. */
	void SetPickable(bool bPickable);

	/** 전리품이 풀밭에 묻히지 않게 등급의 색으로 반짝이게 한다. Rank는 일반이 0인 등급의 순서로, 1부터 빛기둥이 서고 클수록 높고 화려하다. */
	void Gleam(const FLinearColor& Color, int32 Rank);

	/** 살아 있는 보스의 발치에서 붉은 기운이 타오르고 그 빛이 바닥을 물들인다. 쓰러지면 끈다. */
	void Loom(bool bOn);

	USkeletalMeshComponent& Mesh() const { return *Body; }

	UStaticMeshComponent& PlaceholderMesh() const { return *Placeholder; }

	/** 이 액터가 그리는 개체의 번호. 누른 액터에서 대상을 얻는다. */
	uint32 EntityId = 0;

private:
	/** 몸을 두르고 도는 이펙트 하나를 단다. 진행도 칸에는 Phase가 들어간다. */
	UStaticMeshComponent* Wrap(const TCHAR* Model, const TCHAR* Surface, const FLinearColor& Color, float Phase);

	/** 보스의 기운. 빛은 그 아래에 달려 함께 켜지고 꺼진다. */
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Aura;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USkeletalMeshComponent> Body;

	/** 커서와 터치의 누르기만 받는 캡슐(캐릭터는 지름 0.8 m, 높이 1.8 m). */
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UCapsuleComponent> Pick;

	/** 모습을 불러오는 동안 보이는 단순한 메시. */
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Placeholder;
};
