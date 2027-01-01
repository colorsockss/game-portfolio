#pragma once

#include "CoreMinimal.h"
#include "Game/MmoCues.h"
#include "GameFramework/Actor.h"

#include "MmoFxActor.generated.h"

class UPointLightComponent;
class UStaticMeshComponent;
class UMmoSwordWake;

/**
 * 연출 표의 모양 겹(FMmoFxLayer)을 그리는 액터(104). 겹마다 메시 컴포넌트 하나이고, 틱마다 자리·크기·회전과 색·불투명도(커스텀 프리미티브
 * 데이터 0–3), 겹의 진행(4)을 고친다. 줄에 빛(105)이 있으면 점광 하나를 켜고 끈다. 모든 겹과 빛이 끝나면 스스로 없어진다. 충돌과 그림자가 없다.
 */
UCLASS()
class PORTFOLIOMMO_API AMmoFxActor : public AActor
{
	GENERATED_BODY()

public:
	/** 겹의 재질이 Glare를 읽는 커스텀 프리미티브 데이터의 자리. */
	static constexpr int32 GlareIndex = 7;

	/** 그 자리의 맵이 초원보다 블룸이 약한 만큼 이펙트의 흰 심이 더 타야 할 몫(0이면 그대로). 배경의 뿌연 정도는 맵마다 다르지만 이펙트의 번쩍임은 같아야 한다. */
	static float Glare(const AActor& Actor);

	AMmoFxActor();

	/** 겹과 빛을 펴고 시작한다. 메시와 머티리얼을 아직 불러오지 않은 겹은 건너뛴다. Hold는 bHold인 겹이 남는 시간(초)이다. bEndAtHold면 Hold에 맞춰 나타나고 서버 확인까지 두 틱 더 이어진다. */
	void Start(const TArray<FMmoFxLayer>& Layers, float Hold, const FMmoFxLight& InLight, bool bEndAtHold);

	/** 땅에 눕는 겹은 가슴(땅에서 1 m)에 둔 액터를 기준으로 놓였다. 다른 높이에 둔 연출은 그 차이(cm)만큼 옮겨 땅에 붙인다. */
	void LiftGround(double Offset) { GroundLift += Offset; }

	/**
	 * 맞은 몸의 크기에 맞춘다. 작은 몸에서는 모두 함께 줄고, 큰 몸에서는 퍼지는 거리만 는다. 선과 불티와 섬광의 굵기, 땅 자국까지 키우면
	 * 빛이 뭉쳐 뭉뚝해 보인다. 대신 빛나는 겹을 밝게 해 흰 심을 지킨다.
	 */
	void Grow(double Scale);

	/** 큰 몸에 파묻히지 않게 발밑(가슴에서 94 cm 아래)을 기준으로 맞춘다. MoveImpact보다 먼저 부른다. */
	void Fit(double Scale)
	{
		SetActorLocation(GetActorLocation() + FVector(0., 0., 94. * (Scale - 1.)));
		Grow(Scale);
	}

	/** 맞은 자리에서 터지는 겹(bImpact)만 그 자리(월드)로 옮긴다. */
	void MoveImpact(const FVector& Place);

	/** 칼을 따르는 겹(bSwing)이 볼 칼. */
	void Follow(const UMmoSwordWake* Wake, bool bHit = true);

	/** 발사체는 전투 모델이 움직이고 끝낸다. 비행 거리가 짧으면 잔상도 짧게 그린다. */
	/** Aura가 있으면(연출 표의 Projectile 줄) 화살촉에서 뒤로 꼬이는 빛을 두른다. Hue가 있으면 꼬리도 그 색이다(스킬로 쏜 화살). */
	void StartArrow(UStaticMesh* Arrow, UStaticMesh* Trail, const FMmoFxLayer* Aura, const FLinearColor& Hue);
	void StartBolt(const FMmoFxLayer& Bolt);
	void MoveHoming(const FVector& Position, const FVector& Target, double Travel);
	void SetLaunchOffset(const FVector& Offset);
	const TOptional<FVector>& GetLaunchOffset() const { return LaunchOffset; }
	void MoveLine(const FVector& Position, const FVector& Direction, double Travel);

	/**
	 * 지팡이의 탄이 지금까지 난 거리(cm)와 그때(초). 지팡이 끝은 몸보다 1 m 넘게 앞에 있어, 거기서 떠나 남은 길을 고르게 난다(MmoArrowFlight::Close).
	 */
	double Flown = 0.;
	double FlownAt = 0.;
	/** 진행 방향으로 앞선 몫을 Reach로 옮긴다. 처음 한 번만 하고, 그때 참을 돌려준다. */
	bool LeadFrom(const FVector& Direction);
	/** 직선 발사체가 닿을 곳(거리와 높이 차이, cm). 도중에 바꾸면 궤적이 꺾이므로 처음 것을 지킨다. */
	TOptional<FVector2D> Goal;
	bool IsArrow() const { return !BoltBody; }
	/** 옮긴 몫(cm). 화살에는 없다. */
	double Reach() const { return Forward.Get(0.); }

	/** 남는 겹(bHold)이 지금부터 Seconds 뒤에 끝나게 한다. */
	void Extend(float Seconds);

	/** 남은 겹을 FinishSeconds 동안 흐리고 끝낸다(시전이 끝나거나 끊김). */
	void Finish();

	/** 투사체가 닿았다. 지나온 길에 식은 연기 가닥을 잠깐 남기고 사라진다. */
	void Land();

	/** 낙하 효과에서 꼬리와 불티를 뺀 첫 번째 겹의 현재 외곽. */
	bool LeadingSphere(FVector& Center, double& Radius) const;

	virtual void Tick(float DeltaSeconds) override;

	static constexpr float FinishSeconds = 0.2f;
	static constexpr float WakeSeconds = .5f;

private:
	struct FLive
	{
		FMmoFxLayer Layer;
		float Duration = 0.0f;
		TObjectPtr<UStaticMeshComponent> Mesh;
	};

	TArray<FLive> Live;

	FMmoFxLight Light;

	/** 땅에 눕는 겹(bGround)을 그 자리의 땅의 기울기로 눕히는 회전(액터에 대한 것. 106). */
	FQuat GroundTilt = FQuat::Identity;

	/** 땅에 눕는 겹이 솟은 땅에 묻히지 않게 더 띄우는 높이(cm). */
	double GroundLift = 0.0;

	/** 땅에 눕는 겹의 배율. 액터를 키운 만큼 되돌린다. */
	double GroundScale = 1.;

	/** 맞은 자리에서 터지는 겹을 옮기는 거리(액터에 대한 것, cm). */
	FVector ImpactShift = FVector::ZeroVector;

	TWeakObjectPtr<const UMmoSwordWake> Sword;

	/** 칼이 닿기를 기다리는 중. 그동안 이펙트의 시간이 흐르지 않는다. */
	bool bAwaitsBlade = false;

	/** 맞은 순간 칼이 지나가던 방향(월드). */
	FQuat SwingTurn = FQuat::Identity;

	UPROPERTY()
	TObjectPtr<UPointLightComponent> LightComponent;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> ArrowTrail;

	/** 평타의 꼬리는 금빛이다. */
	FLinearColor TrailColor{ 4.1f, 1.88f, .19f };

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> ArrowAura;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> BoltBody;

	UStaticMeshComponent* AttachShot(UStaticMesh* Mesh);
	void MoveFlight(const FVector& Position, const FVector& Direction, double Travel, bool bLine);

	/** 발사 순간의 기준점에서 수정 또는 화살촉까지의 벡터. 이후 손의 움직임을 따라가지 않는다. */
	TOptional<FVector> LaunchOffset;
	TOptional<double> Forward;

	float Age = 0.0f;
	/** Finish가 불린 때의 Age(아니면 음수). */
	float FinishedAt = -1.0f;

	/** 닿은 투사체가 날아온 거리(m). 0이면 날고 있거나 투사체가 아니다. */
	float WakeLength = 0.f;
};
