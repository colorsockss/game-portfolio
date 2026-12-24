#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

#include "MmoMapObject.generated.h"

class UBoxComponent;
class UStaticMeshComponent;

/** 머티리얼이 시야를 열 때 남길 윤곽을 구분한다. */
enum class EMmoOccluderShape : uint8
{
	Local = 0,
	Canopy = 1,
	Column = 2,
	Awning = 3
};

/** 맵에 놓인 것의 종류 한 줄(MapObjectKinds. 맵 생성기가 낸 Map.tsv의 kind 줄). 놓을 때 읽은 값을 액터가 그대로 가진다. */
USTRUCT()
struct PORTFOLIOMMO_API FMmoMapObjectKind
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere)
	int32 Id = 0;

	/** 방향 0일 때 차지하는 x 칸 수(m). */
	UPROPERTY(VisibleAnywhere)
	int32 Width = 1;

	/** 방향 0일 때 차지하는 z 칸 수(m). */
	UPROPERTY(VisibleAnywhere)
	int32 Depth = 1;

	/** 걷기와 선을 막는지. 끄면 막지 않는 장식이다. */
	UPROPERTY(VisibleAnywhere)
	bool bBlocks = false;

	/** 카메라를 막는지. 통행을 허용하는 문도 시야는 가릴 수 있다. */
	UPROPERTY(VisibleAnywhere)
	bool bBlocksCamera = false;

	/** 메시를 고르는 키. /Game/Environment/<키>의 스태틱 메시이고, 없으면 에디터 도구가 자리 표시 도형을 입힌다. */
	UPROPERTY(VisibleAnywhere)
	FString MeshKey;

	EMmoOccluderShape OccluderShape() const;

	/** 이동을 막는지와 시야를 막는지를 독립적으로 적용한다. */
	void SetBlocking(UBoxComponent& Box) const;
};

/**
 * 맵에 놓인 것 하나(건물, 나무, 바위, 울타리, 산, 장식). 에디터 모듈의 MmoBuildMap이 놓인 것의 목록(Map.tsv)에서 Field 레벨에 놓고,
 * 에디터에서 옮긴 배치는 MmoExportMap이 원본(mmo/data/MapObjects.tsv)으로 내보낸다. 액터의 자리는 차지하는 사각형의 가운데이고
 * yaw가 방향(0·90·180·270도)이다. 막는 종류는 차지하는 칸의 경계 그대로인 충돌 상자를 가지고(서버의 막힌 칸과 같음. 캡슐의 중심이
 * 반지름만큼 떨어져 서버보다 엄격함), 메시 자체의 충돌은 끈다. 시야만 가리는 장식의 상자는 카메라 질의에만 응답한다.
 */
UCLASS()
class PORTFOLIOMMO_API AMmoMapObject : public AActor
{
	GENERATED_BODY()

public:
	AMmoMapObject();
	virtual void BeginPlay() override;

	/** 종류와 놓인 줄(작은 모서리 x, z(m), 방향(도))로 자리, 방향, 충돌 상자를 맞춘다. 메시는 부르는 쪽이 고르고 SetHeight로 상자의 높이를 맞춘다. */
	void Place(const FMmoMapObjectKind& InKind, int32 X, int32 Z, int32 Rotation);

	/** 충돌 상자의 높이(m)를 메시의 높이로 맞춘다. 캡슐(1.8 m)을 막도록 MinBlockHeight보다 낮게 두지 않는다. */
	void SetHeight(double Meters);

	/**
	 * 지금의 자리와 방향을 놓인 줄로 읽는다(에디터에서 옮긴 뒤 내보낼 때). 방향이 90도의 배수가 아니거나 작은 모서리가 정수 미터가
	 * 아니면 Error에 까닭을 담고 false다.
	 */
	bool ReadPlacement(int32& X, int32& Z, int32& Rotation, FString& Error) const;

	const FMmoMapObjectKind& Kind() const { return KindRow; }
	UStaticMeshComponent& Mesh() const { return *MeshComponent; }

	/** 몸을 가리는 동안만 구멍을 낼 수 있는 부모 재질로 바꾼다. 평소의 재질(_Solid)은 같은 그림의 불투명한 자식이라 가려진 픽셀을 계산하지 않는다. */
	static void SetOpening(UStaticMeshComponent& Mesh, bool bOpen);

	/** 방향대로 돌린 뒤 차지하는 x, z 칸 수(m). 90도와 270도는 가로와 세로가 바뀐다. */
	static FIntPoint Footprint(const FMmoMapObjectKind& Kind, int32 Rotation);

	/** 충돌 상자의 가장 낮은 높이(m). 캡슐(1.8 m)보다 높다. 카메라는 놓일 자리가 상자 안일 때만 당기므로(AMmoCharacter) 상자는 메시만큼만 높다. */
	static constexpr double MinBlockHeight = 2.5;

private:
	UPROPERTY(VisibleAnywhere)
	FMmoMapObjectKind KindRow;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> MeshComponent;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UBoxComponent> Collision;
};
