#include "Game/MmoGroundContacts.h"

#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Game/MmoTerrain.h"
#include "Game/MmoFootsteps.h"
#include "Materials/MaterialInterface.h"

void UMmoGroundContacts::SetUp(const MmoData::FGameData& Data)
{
	UStaticMesh* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
	UMaterialInterface* Shadow = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Effects/M_GroundContact.M_GroundContact"));
	if (!Plane || !Shadow)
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
	SetMaterial(0, Shadow);
	SetNumCustomDataFloats(1);
	SetTranslucentSortPriority(-2);
	RegisterComponent();
	Steps = NewObject<UMmoFootsteps>(GetOwner());
	Steps->SetUp(Plane, Data);
}

void UMmoGroundContacts::BeginFrame(float DeltaTime, bool bEnabled)
{
	Steps->BeginFrame(DeltaTime, GetOwner()->GetActorLocation(), bEnabled);
}

const UMmoGroundContacts::FFootRig& UMmoGroundContacts::RigOf(USkeletalMesh* Mesh)
{
	if (const FFootRig* Known = Rigs.Find(Mesh))
	{
		return *Known;
	}
	return Rigs.Emplace(Mesh, FFootRig(*Mesh));
}

UMmoGroundContacts::FFootRig::FFootRig(const USkeletalMesh& Mesh)
{
	const FReferenceSkeleton& Skeleton = Mesh.GetRefSkeleton();
	// 세 직업, 지역 몬스터, 구형 몬스터의 실제 발목 본을 한 번만 찾는다. IK 목표점은 쓰지 않는다.
	for (int32 Index = 0; Index < Skeleton.GetNum(); ++Index)
	{
		const FString Name = Skeleton.GetBoneName(Index).ToString();
		if (Name.StartsWith(TEXT("Foot")) && (Name.EndsWith(TEXT("_L")) || Name.EndsWith(TEXT("_R"))))
		{
			// 네 발의 Front/Hind와 여섯 발의 0/1/2를 같은 좌우 쌍으로 묶는다.
			const int32 Pair = Name.StartsWith(TEXT("Foot2_")) ? 2 :
				(Name.StartsWith(TEXT("FootHind_")) || Name.StartsWith(TEXT("Foot1_"))) ? 1 : 0;
			Feet.Add({ Index, Pair });
			PairCount = FMath::Max(PairCount, Pair + 1);
		}
	}
	if (!Feet.IsEmpty())
	{
		return;
	}
	// 늑대와 멧돼지에는 발목 대신 종아리 끝에 접지 본이 있다. 네 곳을 모두 찾은 경우에만 쓴다.
	for (const TCHAR* Joint : { TEXT("FrontLowerLeg_L_end"), TEXT("FrontLowerLeg_R_end"),
		TEXT("BackLowerLeg_L_end"), TEXT("BackLowerLeg_R_end") })
	{
		const int32 Index = Skeleton.FindBoneIndex(FName(Joint));
		if (Index != INDEX_NONE)
		{
			Feet.Add({ Index, Feet.Num() / 2 });
		}
	}
	if (Feet.Num() == 4)
	{
		PairCount = 2;
		return;
	}
	Feet.Reset();
	// 해골의 DownLeg_001은 팔이므로 접지점에 포함하지 않는다.
	const int32 Left = Skeleton.FindBoneIndex(TEXT("L_DownLeg_end"));
	const int32 Right = Skeleton.FindBoneIndex(TEXT("R_DownLeg_end"));
	if (Left != INDEX_NONE && Right != INDEX_NONE)
	{
		Feet.Add({ Left, 0 });
		Feet.Add({ Right, 0 });
	}
}

void UMmoGroundContacts::AddContact(const FVector& Origin, const FVector& Forward, double Length, double Width, float Weight)
{
	if (Weight < .007f)
	{
		return;
	}
	const FVector Normal = AMmoTerrain::GroundNormal(Origin.X, Origin.Y);
	// 전투 지면은 기준면 위 1 cm, 공격 예고는 2.5 cm 위다.
	const FVector Position(Origin.X, Origin.Y, AMmoTerrain::GroundZ(Origin.X, Origin.Y) + 1.8);
	const FQuat Rotation = FRotationMatrix::MakeFromZX(Normal, Forward).ToQuat();
	Contacts.Emplace(Rotation, Position, FVector(Length, Width, 1.));
	Weights.Add(Weight);
}

void UMmoGroundContacts::Collect(const USkeletalMeshComponent& Body, float Strength, float FeetFade)
{
	USkeletalMesh* Mesh = Body.GetSkeletalMeshAsset();
	if (!Mesh || Strength <= 0.f)
	{
		return;
	}
	const FFootRig& Rig = RigOf(Mesh);
	const FTransform& ToWorld = Body.GetComponentTransform();
	const FVector Forward = ToWorld.GetUnitAxis(EAxis::Y);
	const double Height = Mesh->GetImportedBounds().BoxExtent.Z * 2. * ToWorld.GetScale3D().GetAbs().Z;
	const double Scale = FMath::Clamp(Height / 180., .42, 2.7);
	const bool bHasFeet = !Rig.Feet.IsEmpty();
	AddContact(ToWorld.GetLocation(), Forward, Scale * (Rig.PairCount == 2 ? 2.68 : 1.42), Scale * 1.32,
		Strength * (bHasFeet ? .255f : .34f));
	if (FeetFade <= 0.f || !Body.WasRecentlyRendered(.2f))
	{
		return;
	}
	FMmoFootContact ContactsByPair[3];
	ContactsByPair[0].Point = ToWorld.GetLocation();
	// 재생 중인 포즈의 읽기 버퍼만 참조한다. 가려진 개체의 포즈 계산을 강제하지 않는다.
	const auto& Pose = Body.GetComponentSpaceTransforms();
	for (const auto& Joint : Rig.Feet)
	{
		const int32 Index = Joint.Index;
		if (!Pose.IsValidIndex(Index))
		{
			continue;
		}
		const FVector Ankle = ToWorld.TransformPosition(Pose[Index].GetLocation());
		const double Lift = (Ankle.Z - AMmoTerrain::GroundZ(Ankle.X, Ankle.Y)) / Scale;
		// 곤충의 관절은 발톱 끝에 있어 장화 앞코만큼의 여유를 더하지 않는다.
		const FVector Sole = Rig.PairCount == 3 ? Ankle : Ankle + Forward * (6. * Scale);
		FMmoFootContact& Contact = ContactsByPair[Joint.Pair];
		if (Lift * Scale < Contact.Lift)
		{
			Contact = { Sole, Index, Lift * Scale };
		}
		const double Spread = FMath::SmoothStep(9., 35., Lift);
		const float Opacity = Strength * FeetFade * .46f * (1. - Spread);
		AddContact(Sole, Forward, Scale * (.66 + .20 * Spread), Scale * (.44 + .24 * Spread), Opacity);
		Steps->Touch(Sole, Forward, Index, Scale, Strength * FeetFade * (1. - Spread));
	}
	Steps->Follow(Body, MakeArrayView(ContactsByPair, Rig.PairCount), Scale, Strength * FeetFade);
}

void UMmoGroundContacts::CollectLoot(const UStaticMeshComponent& Prop, float Strength)
{
	// 동전과 주머니는 표면에 닿은 바닥만 살짝 어둡게 한다.
	const FVector Extent = Prop.Bounds.BoxExtent;
	const float Weight = Extent.Z < 10. ? .28f : .48f;
	AddContact(Prop.GetComponentLocation(), FVector::ForwardVector, Extent.X * .032, Extent.Y * .032, Strength * Weight);
}

void UMmoGroundContacts::Flush()
{
	Steps->Flush();
	const int32 Count = Contacts.Num();
	if (Count == 0)
	{
		if (GetInstanceCount() > 0)
		{
			ClearInstances();
		}
		return;
	}
	const int32 Existing = GetInstanceCount();
	if (Count > Existing)
	{
		TArray<FTransform> Added;
		Added.Append(Contacts.GetData() + Existing, Count - Existing);
		AddInstances(Added, false, true, false);
	}
	else if (Count < Existing)
	{
		// 발이 들릴 때마다 인스턴스를 제거하지 않고 남는 칸은 투명하게 만든다.
		Weights.AddZeroed(Existing - Count);
	}
	BatchUpdateInstancesTransforms(0, Contacts, true, false, true);
	// 변경 추적기가 인스턴스 버퍼만 갱신하므로 매 프레임 장면 프록시를 다시 만들지 않는다.
	SetCustomData(0, Weights.Num() - 1, Weights, false);
	Contacts.Reset();
	Weights.Reset();
}
