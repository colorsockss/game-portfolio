#include "Game/MmoFootsteps.h"

#include "Components/SkeletalMeshComponent.h"
#include "Game/MmoTerrain.h"
#include "Data/GameData.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	bool LeavesPrints(int32 Number)
	{
		return Number == 7 || Number == 8;
	}
}

void UMmoFootsteps::SetUp(UStaticMesh* Plane, const MmoData::FGameData& Data)
{
	for (const auto& Zone : Data.Zones.rows())
	{
		const FString Key = UTF8_TO_TCHAR(Zone.name_key().c_str());
		if (Key == TEXT("zone.battle04") || Key == TEXT("zone.battle06") || Key == TEXT("zone.battle07") || Key == TEXT("zone.battle08"))
		{
			const FVector2D Center((Zone.min_z() + Zone.max_z()) * 50., (Zone.min_x() + Zone.max_x()) * 50.);
			Regions.Add({ Center, FCString::Atoi(*Key.Right(2)) });
		}
	}
	if (auto* Water = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Effects/M_WaterStep.M_WaterStep")))
	{
		Surface = UMaterialInstanceDynamic::Create(Water, this);
	}
	if (auto* Dust = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Effects/M_PowderStep.M_PowderStep")))
	{
		Powder = UMaterialInstanceDynamic::Create(Dust, this);
	}
	if (!Surface && !Powder)
	{
		return;
	}
	SetMobility(EComponentMobility::Movable);
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetGenerateOverlapEvents(false);
	SetCanEverAffectNavigation(false);
	SetCastShadow(false);
	SetReceivesDecals(false);
	SetStaticMesh(Plane);
	SetMaterial(0, Surface ? Surface.Get() : Powder.Get());
	SetNumCustomDataFloats(3);
	SetTranslucentSortPriority(-1);
	RegisterComponent();
}

void UMmoFootsteps::BeginFrame(float DeltaTime, const FVector& Focus, bool bEnabled)
{
	Transforms.Reset();
	Attributes.Reset();
	// 지면 효과가 있는 지역을 벗어나거나 그림자를 끄면 남은 효과와 추적 기록을 버린다.
	const FRegion* Area = bEnabled ? Regions.FindByPredicate([&](const FRegion& Region)
	{
		const FVector2D Delta = FVector2D(Focus) - Region.Center;
		return FMath::Max(FMath::Abs(Delta.X), FMath::Abs(Delta.Y)) < 3000.;
	}) : nullptr;
	const int32 Next = Area ? Area->Number : 0;
	if (Active != Next)
	{
		Active = 0;
		Trails.Reset();
		Marks.Reset();
		ClearInstances();
		const bool bPrints = LeavesPrints(Next);
		UMaterialInstanceDynamic* Effect = bPrints ? Powder.Get() : Surface.Get();
		if (Area && Effect)
		{
			const FString Path = FString::Printf(TEXT("/Game/Environment/Battles/Battle%02d/ORM.ORM"), Next);
			if (UTexture2D* Mask = LoadObject<UTexture2D>(nullptr, *Path))
			{
				Effect->SetTextureParameterValue(bPrints ? TEXT("GroundMask") : TEXT("ShoreMask"), Mask);
				Effect->SetVectorParameterValue(TEXT("SurfaceOrigin"), FLinearColor(Area->Center.X, Area->Center.Y, Next));
				SetMaterial(0, Effect);
				Active = Next;
			}
		}
	}
	if (!Active)
	{
		return;
	}
	for (auto It = Trails.CreateIterator(); It; ++It)
	{
		It.Value().Idle += DeltaTime;
		if (!It.Key().IsValid() || It.Value().Idle > .3f)
		{
			It.RemoveCurrent();
		}
	}
	const float Lifetime = Active == 8 ? 3.36f : Active == 7 ? 4.8f : .87f;
	for (FMark& Mark : Marks)
	{
		Mark.Age += DeltaTime / Lifetime;
	}
	Marks.RemoveAll([](const FMark& Mark) { return Mark.Age >= 1.f; });
}

void UMmoFootsteps::Touch(const FVector& Sole, const FVector& Forward, int32 Foot, float Size, float Weight)
{
	// 이번 프레임의 물막만 먼저 쌓는다. 걷다 남긴 파문은 수명과 개수 제한이 별개다.
	if (!Active || LeavesPrints(Active) || Weight < .03f || Transforms.Num() >= 48)
	{
		return;
	}
	const double Span = FMath::Clamp(Size * .88, .57, 1.47) * 1.6;
	const FVector Position(Sole.X, Sole.Y, 11.);
	Transforms.Emplace(FRotator(0., Forward.Rotation().Yaw, 0.), Position, FVector(Span * 1.14, Span, 1.));
	// 음수 수명은 발목 단면을 뜻한다. 이동 중 무늬가 미끄러지지 않도록 발마다 위상을 고정한다.
	Attributes.Add(-1.f);
	Attributes.Add(Weight);
	Attributes.Add(FMath::Frac(Foot * .618034f));
}

bool FMmoStride::Advance(const FMmoFootContact& Step, float Moved, float Size, bool bPrint, bool bClaw)
{
	Distance += Moved;
	const float Stride = FMath::Clamp(Size * 68.f, 42.f, 105.f);
	const bool bAlternate = Step.Joint != INDEX_NONE && Foot != Step.Joint;
	const float Ratio = bAlternate ? .69f : Step.Joint == INDEX_NONE ? 1.f : 1.28f;
	const double Threshold = bClaw ? 7.5 : FMath::Max(13.6, 14. * Size);
	const bool bPressed = !bPrint || (bAlternate && Step.Lift <= Threshold);
	if (!bPressed || Distance < Stride * Ratio || Moved < .05f)
	{
		return false;
	}
	Distance = 0.f;
	Foot = Step.Joint;
	return true;
}

void UMmoFootsteps::Stamp(const FVector& Support, const FVector& Travel, float Size, float Weight, EPrint Pattern)
{
	// 뒷발이 방금 앞발로 눌렀던 자리를 다시 밟아도 어둡게 겹치지 않는다.
	if (Pattern == EPrint::Paw && Marks.ContainsByPredicate([&](const FMark& Mark)
	{
		return Mark.Pattern == static_cast<float>(EPrint::Paw) && Mark.Age < .18f && FMmoStride::Overlaps(Support, Mark.Transform.GetLocation(), Size);
	}))
	{
		return;
	}
	// 부츠와 발바닥은 실제 닿은 자리에 고정한다. 발이 빠르게 바뀌어도 최신 48개만 둔다.
	if (Marks.Num() >= 48)
	{
		Marks.RemoveAt(0, 1, EAllowShrinking::No);
	}
	const FVector Normal = AMmoTerrain::GroundNormal(Support.X, Support.Y);
	const FVector Position(Support.X, Support.Y, AMmoTerrain::GroundZ(Support.X, Support.Y) + 1.53);
	const FQuat Rotation = FRotationMatrix::MakeFromZX(Normal, Travel.GetSafeNormal2D()).ToQuat();
	const double Span = FMath::Clamp(Size, .56, 1.84);
	const FVector Shape = Pattern == EPrint::Claw ? FVector(.47, .33, 1.) :
		Pattern == EPrint::Paw ? FVector(.55, .55, 1.) : FVector(.66, .43, 1.);
	Marks.Add({ FTransform(Rotation, Position, Shape * Span), Weight, 0.f, static_cast<float>(Pattern) });
}

void UMmoFootsteps::Follow(const USkeletalMeshComponent& Body, TConstArrayView<FMmoFootContact> Pairs, float Size, float Weight)
{
	if (!Active || Weight < .03f || Pairs.IsEmpty() || Pairs.Num() > 3 ||
		(LeavesPrints(Active) && !Pairs.ContainsByPredicate([](const FMmoFootContact& Step) { return Step.Joint != INDEX_NONE; })))
	{
		return;
	}
	const FVector Current = Body.GetComponentLocation();
	const TWeakObjectPtr<const USkeletalMeshComponent> Key(&Body);
	FTrail* Track = Trails.Find(Key);
	if (!Track)
	{
		Trails.Add(Key, FTrail{ Current });
		return;
	}
	const FVector Travel = Current - Track->Location;
	const float Moved = Travel.Size2D();
	Track->Location = Current;
	Track->Idle = 0.f;
	// 순간 이동은 발걸음으로 세지 않는다. 숨쉬기나 제자리 회전으로도 흔적을 남기지 않는다.
	if (Moved > 170.f)
	{
		*Track = FTrail{ Current };
		return;
	}
	if (LeavesPrints(Active))
	{
		const EPrint Pattern = Pairs.Num() == 3 ? EPrint::Claw : Pairs.Num() == 2 ? EPrint::Paw : EPrint::Boot;
		for (int32 I = 0; I < Pairs.Num(); ++I)
		{
			if (Track->Strides[I].Advance(Pairs[I], Moved, Size, true, Pattern == EPrint::Claw))
			{
				Stamp(Pairs[I].Point, Travel, Size, Weight, Pattern);
			}
		}
		return;
	}
	// 물결은 가장 낮은 발 하나만 따른다.
	const FMmoFootContact* Lowest = &Pairs[0];
	for (const FMmoFootContact& Pair : Pairs)
	{
		if (Pair.Lift < Lowest->Lift)
		{
			Lowest = &Pair;
		}
	}
	if (Track->Strides[0].Advance(*Lowest, Moved, Size, false) && Marks.Num() < 48)
	{
		const FVector& Support = Lowest->Point;
		const double Diameter = FMath::Clamp(Size * 1.82, 1.21, 3.1);
		// 지면은 1 cm, 발밑 그림자는 1.8 cm, 공격 예고는 2.5 cm다.
		const FVector Position(Support.X, Support.Y, 2.);
		const float Seed = FMath::Frac(FMath::Abs(Position.X * .031 + Position.Y * .047));
		const double Angle = Travel.Rotation().Yaw + Seed * 28. - 14.;
		const double Span = Diameter * (.87 + Seed * .31);
		Marks.Add({ FTransform(FRotator(0., Angle, 0.), Position, FVector(Span, Span, 1.)), Weight, 0.f, Seed });
	}
}

void UMmoFootsteps::Ripple(const FVector& At, double Radius, float Delay)
{
	if (!Active || LeavesPrints(Active))
	{
		return;
	}
	for (int32 I = 0; I < 3 && Marks.Num() < 48; ++I)
	{
		// 나이가 0이 될 때까지는 그리지 않는다. 뒤따르는 물결일수록 좁고 약하다.
		const double Span = Radius * .02 * (1. - .24 * I);
		Marks.Add({ FTransform(FRotator(0., At.X + I * 67., 0.), FVector(At.X, At.Y, 2.2 + I * .1), FVector(Span, Span, 1.)), 2.4f - .6f * I, -Delay - .17f * I, FMath::Frac(I * .618034f) });
	}
}

void UMmoFootsteps::Flush()
{
	if (Marks.IsEmpty() && Transforms.IsEmpty())
	{
		if (GetInstanceCount() > 0)
		{
			ClearInstances();
		}
		return;
	}
	for (const FMark& Mark : Marks)
	{
		if (Mark.Age < 0.f)
		{
			continue;
		}
		Transforms.Add(Mark.Transform);
		Attributes.Add(Mark.Age);
		Attributes.Add(Mark.Weight);
		Attributes.Add(Mark.Pattern);
	}
	const int32 Count = GetInstanceCount();
	if (Count < Transforms.Num())
	{
		TArray<FTransform> New;
		New.Append(Transforms.GetData() + Count, Transforms.Num() - Count);
		AddInstances(New, false, true, false);
	}
	else if (Count > Transforms.Num())
	{
		Attributes.AddZeroed(3 * (Count - Transforms.Num()));
	}
	BatchUpdateInstancesTransforms(0, Transforms, true, false, true);
	SetCustomData(0, GetInstanceCount() - 1, Attributes, false);
}
