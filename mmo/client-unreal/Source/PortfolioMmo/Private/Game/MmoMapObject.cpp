#include "Game/MmoMapObject.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstance.h"

namespace
{
	// 엔진의 r.ForceLODShadow는 배포용(Shipping) 빌드에서 빠지므로 따로 둔다. 휴대폰은 DefaultDeviceProfiles.ini가 켠다.
	TAutoConsoleVariable<bool> CVarSimpleShadows(TEXT("Mmo.SimpleShadows"), false, TEXT("Cast the shadows of the map objects with their second LOD."));
}

FIntPoint AMmoMapObject::Footprint(const FMmoMapObjectKind& Kind, int32 Rotation)
{
	return Rotation % 180 == 0 ? FIntPoint(Kind.Width, Kind.Depth) : FIntPoint(Kind.Depth, Kind.Width);
}

AMmoMapObject::AMmoMapObject()
{
	PrimaryActorTick.bCanEverTick = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	GetRootComponent()->SetMobility(EComponentMobility::Static);

	MeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	MeshComponent->SetupAttachment(GetRootComponent());
	MeshComponent->SetMobility(EComponentMobility::Static);
	MeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MeshComponent->SetCanEverAffectNavigation(false);

	Collision = CreateDefaultSubobject<UBoxComponent>(TEXT("Collision"));
	Collision->SetupAttachment(GetRootComponent());
	Collision->SetMobility(EComponentMobility::Static);
	Collision->SetCanEverAffectNavigation(false);
	Collision->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AMmoMapObject::Place(const FMmoMapObjectKind& InKind, int32 X, int32 Z, int32 Rotation)
{
	KindRow = InKind;
	const FIntPoint Size = Footprint(KindRow, Rotation);

	// 패킷의 z(앞)가 Unreal의 X, x(오른쪽)가 Y이고 yaw는 둘 다 위에서 볼 때 시계 방향이다(MmoCoordinates와 같음).
	const FVector Center((Z + Size.Y * 0.5) * 100.0, (X + Size.X * 0.5) * 100.0, 0.0);
	SetActorLocationAndRotation(Center, FRotator(0.0, Rotation, 0.0));

	// 상자는 돌리기 전의 크기로 두고 액터와 함께 돈다(로컬 X가 세로, Y가 가로).
	if (KindRow.bBlocks || KindRow.bBlocksCamera)
	{
		SetHeight(MinBlockHeight);
	}
	KindRow.SetBlocking(*Collision);
}

void FMmoMapObjectKind::SetBlocking(UBoxComponent& Box) const
{
	Box.SetCollisionObjectType(ECC_WorldStatic);
	Box.SetCollisionResponseToAllChannels(ECR_Ignore);
	Box.SetCollisionResponseToChannel(ECC_Pawn, bBlocks ? ECR_Block : ECR_Ignore);
	Box.SetCollisionResponseToChannel(ECC_Camera, bBlocksCamera ? ECR_Block : ECR_Ignore);
	Box.SetCollisionEnabled(bBlocks ? ECollisionEnabled::QueryAndPhysics :
		bBlocksCamera ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
}

EMmoOccluderShape FMmoMapObjectKind::OccluderShape() const
{
	if (MeshKey == TEXT("tree") || MeshKey == TEXT("SM_BattleFir") || MeshKey == TEXT("SM_BattleCherry") ||
		MeshKey == TEXT("SM_BattleWillow") || MeshKey == TEXT("SM_BattleElderOak"))
	{
		return EMmoOccluderShape::Canopy;
	}
	if (MeshKey == TEXT("SM_BattleSunPillar") || MeshKey == TEXT("SM_BattleStarColumn"))
	{
		return EMmoOccluderShape::Column;
	}
	if (MeshKey == TEXT("market_stall") || MeshKey == TEXT("market_stand"))
	{
		return EMmoOccluderShape::Awning;
	}
	return EMmoOccluderShape::Local;
}

void AMmoMapObject::BeginPlay()
{
	Super::BeginPlay();
	const auto Shape = KindRow.OccluderShape();
	if (Shape != EMmoOccluderShape::Local)
	{
		// 9~12번은 근접 몬스터 주변 가지용 벡터다. 물체의 윤곽은 한 번만 전달한다.
		MeshComponent->SetCustomPrimitiveDataFloat(13, static_cast<float>(Shape));
	}

	UStaticMesh* Asset = MeshComponent->GetStaticMesh();
	if (CVarSimpleShadows.GetValueOnGameThread() && MeshComponent->CastShadow && Asset && Asset->GetNumLODs() > 1)
	{
		// 그림자는 윤곽만 남으므로 보이지 않는 두 단계 단순한 메시(LOD 2, 없으면 가장 단순한 것)가 대신 드리운다.
		auto* Caster = NewObject<UStaticMeshComponent>(this);
		Caster->SetupAttachment(MeshComponent);
		Caster->SetMobility(EComponentMobility::Static);
		Caster->SetStaticMesh(Asset);
		for (int32 Index = 0; Index < MeshComponent->GetNumMaterials(); ++Index)
		{
			Caster->SetMaterial(Index, MeshComponent->GetMaterial(Index));
		}
		Caster->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Caster->SetCanEverAffectNavigation(false);
		Caster->SetForcedLodModel(3);
		Caster->SetHiddenInGame(true);
		Caster->SetCastHiddenShadow(true);
		Caster->RegisterComponent();

		// CastShadow를 끄면 접촉 그림자까지 꺼지므로 그림자 맵에서만 뺀다.
		MeshComponent->bCastDynamicShadow = false;
		MeshComponent->MarkRenderStateDirty();
	}

	// 처음 몸을 가리는 순간에 셰이더를 만드느라 물체가 사라지지 않게 구멍 난 재질도 미리 준비한다.
	SetOpening(*MeshComponent, true);
	MeshComponent->PrecachePSOs();
	SetOpening(*MeshComponent, false);

	// 이전 레벨에도 메시 높이와 점유 폭이 저장돼 있다. 시야 전용 상자가 꺼져 있는 경우만 복구한다.
	if (!KindRow.bBlocks && KindRow.bBlocksCamera && Collision->GetCollisionEnabled() == ECollisionEnabled::NoCollision)
	{
		KindRow.SetBlocking(*Collision);
	}
}

void AMmoMapObject::SetOpening(UStaticMeshComponent& Mesh, bool bOpen)
{
	const UStaticMesh* Asset = Mesh.GetStaticMesh();
	for (int32 Index = 0; Asset && Index < Asset->GetStaticMaterials().Num(); ++Index)
	{
		const auto* Solid = Cast<UMaterialInstance>(Asset->GetMaterial(Index));
		if (Solid && Solid->BasePropertyOverrides.bOverride_BlendMode)
		{
			Mesh.SetMaterial(Index, bOpen ? Solid->Parent.Get() : nullptr);
		}
	}
}

void AMmoMapObject::SetHeight(double Meters)
{
	const double Height = FMath::Max(Meters, MinBlockHeight) * 100.0;
	Collision->SetBoxExtent(FVector(KindRow.Depth * 50.0, KindRow.Width * 50.0, Height * 0.5));
	Collision->SetRelativeLocation(FVector(0.0, 0.0, Height * 0.5));
}

bool AMmoMapObject::ReadPlacement(int32& X, int32& Z, int32& Rotation, FString& Error) const
{
	const double Yaw = FRotator::ClampAxis(GetActorRotation().Yaw);
	const double Quarter = FMath::RoundToDouble(Yaw / 90.0);
	if (!FMath::IsNearlyEqual(Yaw, Quarter * 90.0, 0.01))
	{
		Error = FString::Printf(TEXT("yaw %.2f is not a multiple of 90 degrees"), Yaw);
		return false;
	}
	Rotation = static_cast<int32>(Quarter) % 4 * 90;

	const FIntPoint Size = Footprint(KindRow, Rotation);
	const FVector Location = GetActorLocation();
	const double MinX = Location.Y / 100.0 - Size.X * 0.5;
	const double MinZ = Location.X / 100.0 - Size.Y * 0.5;
	X = FMath::RoundToInt32(MinX);
	Z = FMath::RoundToInt32(MinZ);
	if (!FMath::IsNearlyEqual(MinX, X, 0.001) || !FMath::IsNearlyEqual(MinZ, Z, 0.001))
	{
		Error = FString::Printf(TEXT("the small corner (%.3f, %.3f) m is not on whole meters"), MinX, MinZ);
		return false;
	}

	return true;
}
