#include "Game/MmoTerrain.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"

TWeakObjectPtr<const AMmoTerrain> AMmoTerrain::Current;

AMmoTerrain::AMmoTerrain()
{
	PrimaryActorTick.bCanEverTick = false;
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(EComponentMobility::Static);
	SetRootComponent(Root);
}

void AMmoTerrain::SetHeights(const FVector2D& InOrigin, float InSpacing, int32 InCountX, int32 InCountY, TArray<float> InHeights)
{
	check(InHeights.Num() == InCountX * InCountY && InCountX >= 2 && InCountY >= 2);
	Origin = InOrigin;
	Spacing = InSpacing;
	CountX = InCountX;
	CountY = InCountY;
	Heights = MoveTemp(InHeights);
}

double AMmoTerrain::HeightAt(double X, double Y) const
{
	const double U = (X - Origin.X) / Spacing;
	const double V = (Y - Origin.Y) / Spacing;
	if (Heights.IsEmpty() || U < 0.0 || V < 0.0 || U > CountX - 1 || V > CountY - 1)
	{
		return 0.0;
	}
	const int32 I = FMath::Min(FMath::FloorToInt32(U), CountX - 2);
	const int32 J = FMath::Min(FMath::FloorToInt32(V), CountY - 2);
	const double A = U - I;
	const double B = V - J;
	const auto H = [this](int32 Row, int32 Column) { return static_cast<double>(Heights[Row * CountY + Column]); };
	// 칸을 (I, J)–(I+1, J+1)의 대각선으로 나눈 두 삼각형(땅의 메시와 같음).
	return A >= B
		? H(I, J) + A * (H(I + 1, J) - H(I, J)) + B * (H(I + 1, J + 1) - H(I + 1, J))
		: H(I, J) + B * (H(I, J + 1) - H(I, J)) + A * (H(I + 1, J + 1) - H(I, J + 1));
}

FVector AMmoTerrain::NormalAt(double X, double Y) const
{
	const double Step = Spacing;
	const double DX = HeightAt(X + Step, Y) - HeightAt(X - Step, Y);
	const double DY = HeightAt(X, Y + Step) - HeightAt(X, Y - Step);
	return FVector(-DX, -DY, 2.0 * Step).GetSafeNormal();
}

double AMmoTerrain::GroundZ(double X, double Y)
{
	const AMmoTerrain* Terrain = Current.Get();
	return Terrain ? Terrain->HeightAt(X, Y) : 0.0;
}

FVector AMmoTerrain::GroundNormal(double X, double Y)
{
	const AMmoTerrain* Terrain = Current.Get();
	return Terrain ? Terrain->NormalAt(X, Y) : FVector::UpVector;
}

FQuat AMmoTerrain::GroundTilt(double X, double Y, double Radius, double& OutLift)
{
	OutLift = 0.0;
	const AMmoTerrain* Terrain = Current.Get();
	if (!Terrain || Radius <= 0.0)
	{
		return FQuat::Identity;
	}
	// 원의 가장자리와 그 안쪽을 재서 가장 가까운 평면을 구하고, 평면보다 솟은 만큼만 들어 올린다.
	constexpr int32 Rays = 16;
	const double Center = Terrain->HeightAt(X, Y);
	FVector Rim[Rays * 2];
	FVector2D Slope = FVector2D::ZeroVector;
	double Weight = 0.0;
	for (int32 Index = 0; Index < Rays * 2; ++Index)
	{
		double Sin, Cos;
		FMath::SinCos(&Sin, &Cos, Index * UE_DOUBLE_TWO_PI / Rays);
		const double Reach = Index < Rays ? Radius : Radius * 0.55;
		const FVector2D At(Cos * Reach, Sin * Reach);
		Rim[Index] = FVector(At, Terrain->HeightAt(X + At.X, Y + At.Y) - Center);
		Slope += At * Rim[Index].Z;
		Weight += Reach * Reach * 0.5;
	}
	Slope /= Weight;
	for (const FVector& Point : Rim)
	{
		OutLift = FMath::Max(OutLift, Point.Z - (Slope | FVector2D(Point)));
	}
	return FQuat::FindBetweenNormals(FVector::UpVector, FVector(-Slope.X, -Slope.Y, 1.0).GetSafeNormal());
}

TConstArrayView<int8> AMmoTerrain::GetMapRelief()
{
	const AMmoTerrain* Terrain = Current.Get();
	return Terrain ? TConstArrayView<int8>(Terrain->MapRelief) : TConstArrayView<int8>();
}

void AMmoTerrain::BeginPlay()
{
	Super::BeginPlay();
	Current = this;
	// 휴대폰은 마을 땅의 석판과 문양을 픽셀마다 계산하는 데 GPU 시간의 43%를 썼다. 같은 그림을 구워 둔 재질(MmoTownGround)로 그린다.
	if (GetWorld()->GetFeatureLevel() > ERHIFeatureLevel::ES3_1)
	{
		return;
	}
	UMaterialInterface* TownGround = LoadObject<UMaterialInterface>(nullptr, TownGroundPath);
	FLinearColor Rect;
	if (!TownGround || !TownGround->GetVectorParameterValue(FMaterialParameterInfo(TEXT("Rect")), Rect))
	{
		return;
	}
	const FVector Middle(Rect.R + Rect.B * .5, Rect.G + Rect.B * .5, 0.);
	TInlineComponentArray<UStaticMeshComponent*> Chunks(this);
	for (UStaticMeshComponent* Chunk : Chunks)
	{
		if (Chunk->Bounds.GetBox().IsInsideXY(Middle))
		{
			Chunk->SetMaterial(0, TownGround);
		}
	}
}

void AMmoTerrain::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Current.Get() == this)
	{
		Current.Reset();
	}
	Super::EndPlay(Reason);
}
