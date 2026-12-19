#include "MmoStageShadows.h"

#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/Texture2D.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "UI/MmoStage.h"
#include "UObject/SavePackage.h"

namespace
{
	constexpr int32 Side = 512;
	constexpr float Density = Side / MmoStage::Width;

	// 런타임과 같은 스킨 웨이트로 선택 자세의 밑면을 구한다. 월드나 렌더 스레드에 임시 액터를 띄우지 않는다.
	bool PoseOnStage(const FMmoEntityVisual& Row, TArray<FVector3f>& Points, TArray<uint32>& Triangles)
	{
		USkeletalMesh* Mesh = Row.Mesh.LoadSynchronous();
		UAnimSequence* Idle = Row.SelectionIdle.LoadSynchronous();
		if (!Mesh || !Idle || !Idle->GetSkeleton() || !Mesh->GetResourceForRendering() || Mesh->GetResourceForRendering()->LODRenderData.IsEmpty())
		{
			return false;
		}
		const FSkeletalMeshLODRenderData& Lod = Mesh->GetResourceForRendering()->LODRenderData[0];
		const auto* Weights = Lod.GetSkinWeightVertexBuffer();
		const FReferenceSkeleton& Rig = Mesh->GetRefSkeleton();
		const FReferenceSkeleton& ClipRig = Idle->GetSkeleton()->GetReferenceSkeleton();
		const TArray<FMatrix44f>& Inverse = Mesh->GetRefBasesInvMatrix();
		if (!Weights || Inverse.Num() < Rig.GetNum())
		{
			return false;
		}
		TArray<FTransform> Bones = Rig.GetRefBonePose();
		TArray<FMatrix44f> Skin;
		const FAnimExtractContext FirstFrame(0.);
		for (int32 I = 0; I < Rig.GetNum(); ++I)
		{
			const int32 Joint = ClipRig.FindBoneIndex(Rig.GetBoneName(I));
			if (Joint != INDEX_NONE)
			{
				Idle->GetBoneTransform(Bones[I], FSkeletonPoseBoneIndex(Joint), FirstFrame, false);
			}
			const int32 Parent = Rig.GetParentIndex(I);
			if (Parent != INDEX_NONE)
			{
				Bones[I] *= Bones[Parent];
			}
			Skin.Add(Inverse[I] * FMatrix44f(Bones[I].ToMatrixWithScale()));
		}
		USkeletalMeshComponent* Body = NewObject<USkeletalMeshComponent>();
		Body->SetSkeletalMesh(Mesh);
		USkeletalMeshComponent::ComputeSkinnedPositions(Body, Points, Skin, Lod, *Weights);
		Lod.MultiSizeIndexContainer.GetIndexBuffer(Triangles);
		if (Points.IsEmpty() || Triangles.IsEmpty())
		{
			return false;
		}
		const FQuat4f Turn(MmoStage::Facing(Row.Key).Quaternion());
		float Floor = MAX_flt;
		for (FVector3f& Point : Points)
		{
			Point = Turn.RotateVector(Point * Row.Scale);
			Floor = FMath::Min(Floor, Point.Z);
		}
		UE_LOG(LogTemp, Display, TEXT("Stage %s: %d vertices, sole %.2f cm"), *Mesh->GetName(), Points.Num(), Floor);
		if (!FMath::IsFinite(Floor) || FMath::Abs(Floor) > 10.f)
		{
			return false;
		}
		// 신발 밑면과 액터의 원점 차이로 인해 그림자가 들리지 않게 카메라에서 본 위치를 맞춘다.
		const FVector3f Eye(MmoStage::CameraOffset);
		for (FVector3f& Point : Points)
		{
			Point = (Point - Eye) * (Eye.Z / (Eye.Z - Floor)) + Eye;
		}
		return true;
	}

	// 단상 위로 삼각형을 투영한다. 같은 화소에서 면이 포개져도 가장 가까운 한 면의 가림만 남긴다.
	TArray<float> Project(const TArray<FVector3f>& Points, const TArray<uint32>& Indices, FVector2f Direction, float Reach)
	{
		TArray<float> Ink;
		Ink.SetNumZeroed(Side * Side);
		const auto Pixel = [Direction](FVector3f A)
		{
			return (FVector2f(A.X, A.Y) + Direction * A.Z) * Density + FVector2f((Side - 1) * .5f);
		};
		for (int32 I = 0; I + 2 < Indices.Num(); I += 3)
		{
			const FVector3f A = Points[Indices[I]], B = Points[Indices[I + 1]], C = Points[Indices[I + 2]];
			if (FMath::Min3(A.Z, B.Z, C.Z) > Reach * 4.f)
			{
				continue;
			}
			const FVector2f P = Pixel(A), Q = Pixel(B), R = Pixel(C);
			const FVector2f U = Q - P, V = R - P;
			const float Area = U ^ V;
			if (FMath::Abs(Area) < .0001f)
			{
				continue;
			}
			const int32 X0 = FMath::Max(0, FMath::CeilToInt(FMath::Min3(P.X, Q.X, R.X)));
			const int32 Y0 = FMath::Max(0, FMath::CeilToInt(FMath::Min3(P.Y, Q.Y, R.Y)));
			const int32 X1 = FMath::Min(Side - 1, FMath::FloorToInt(FMath::Max3(P.X, Q.X, R.X)));
			const int32 Y1 = FMath::Min(Side - 1, FMath::FloorToInt(FMath::Max3(P.Y, Q.Y, R.Y)));
			for (int32 Y = Y0; Y <= Y1; ++Y)
			{
				for (int32 X = X0; X <= X1; ++X)
				{
					const FVector2f D = FVector2f(X, Y) - P;
					const float S = (D ^ V) / Area, T = (U ^ D) / Area;
					if (S >= 0 && T >= 0 && S + T <= 1.f)
					{
						const float Height = A.Z + S * (B.Z - A.Z) + T * (C.Z - A.Z);
						float& Shade = Ink[Y * Side + X];
						Shade = FMath::Max(Shade, FMath::Exp(-Height / Reach));
					}
				}
			}
		}
		return Ink;
	}

	// 누적합 창을 세 번씩 통과시켜 발끝의 짧은 그늘과 회랑 쪽의 긴 반그림자를 따로 부드럽게 한다.
	void Soften(TArray<float>& Layer, float Radius)
	{
		const int32 R = FMath::RoundToInt(Radius * Density);
		TArray<float> Temp;
		Temp.SetNumUninitialized(Side * Side);
		const auto Pass = [&](const TArray<float>& In, TArray<float>& Out, int32 Step)
		{
			for (int32 I = 0; I < Side; ++I)
			{
				const int32 Base = I * (Step == 1 ? Side : 1);
				float Total = 0;
				for (int32 J = -R; J < Side; ++J)
				{
					if (J + R < Side) Total += In[Base + (J + R) * Step];
					if (J > R) Total -= In[Base + (J - R - 1) * Step];
					if (J >= 0) Out[Base + J * Step] = Total / (2 * R + 1);
				}
			}
		};
		for (int32 K = 0; K < 3; ++K)
		{
			Pass(Layer, Temp, 1);
			Pass(Temp, Layer, Side);
		}
	}
}

UTexture2D* BakeStageShadows()
{
	const UMmoEntityVisuals* Visuals = LoadObject<UMmoEntityVisuals>(nullptr, UMmoEntityVisuals::Path);
	TArray<FColor> Pixels;
	Pixels.Init(FColor::Black, Side * Side);
	for (int32 Key : {UMmoEntityVisuals::KnightKey(), UMmoEntityVisuals::MageKey(), UMmoEntityVisuals::ArcherKey()})
	{
		const FMmoEntityVisual* Row = Visuals ? Visuals->Find(UMmoEntityVisuals::PlayerKind(), Key) : nullptr;
		TArray<FVector3f> Points;
		TArray<uint32> Indices;
		if (!Row || !PoseOnStage(*Row, Points, Indices))
		{
			UE_LOG(LogTemp, Error, TEXT("Could not bake stage shadow for class %d. Run MmoCreateCharacterAssets first."), Key);
			return nullptr;
		}
		TArray<float> Sole = Project(Points, Indices, FVector2f::ZeroVector, 6.f);
		TArray<float> Soft = Project(Points, Indices, FVector2f(-.17f, .32f), 24.f);
		TArray<float> Long = Project(Points, Indices, FVector2f(-.28f, .69f), 56.f);
		Soften(Sole, 1.05f);
		Soften(Soft, 4.f);
		Soften(Long, 8.f);
		const FLinearColor Channel = MmoStage::Channel(Key);
		for (int32 I = 0; I < Pixels.Num(); ++I)
		{
			const float Edge = FMath::Max(FMath::Abs(I % Side - Side / 2), FMath::Abs(I / Side - Side / 2));
			const float Light = (1.f - .91f * Sole[I]) * (1.f - .78f * Soft[I]) * (1.f - .76f * Long[I]);
			const float Alpha = (1.f - Light) * (1.f - FMath::SmoothStep(.76f, .98f, Edge * (2.f / Side)));
			Pixels[I] += (Channel * Alpha).ToFColor(false);
		}
	}
	const FString Path = TEXT("/Game/UI/Art/T_StageShadows");
	UPackage* Package = CreatePackage(*Path);
	Package->FullyLoad();
	UTexture2D* Texture = FindObject<UTexture2D>(Package, TEXT("T_StageShadows"));
	if (!Texture)
	{
		Texture = NewObject<UTexture2D>(Package, TEXT("T_StageShadows"), RF_Public | RF_Standalone);
		FAssetRegistryModule::AssetCreated(Texture);
	}
	Texture->PreEditChange(nullptr);
	Texture->Source.Init(Side, Side, 1, 1, TSF_BGRA8, reinterpret_cast<const uint8*>(Pixels.GetData()));
	Texture->SRGB = false;
	Texture->NeverStream = true;
	Texture->CompressionSettings = TC_BC7;
	Texture->MipGenSettings = TMGS_NoMipmaps;
	Texture->AddressX = Texture->AddressY = TA_Clamp;
	Texture->PostEditChange();
	FSavePackageArgs Args;
	Args.TopLevelFlags = RF_Public | RF_Standalone;
	const FString Filename = FPackageName::LongPackageNameToFilename(Path, FPackageName::GetAssetPackageExtension());
	return UPackage::SavePackage(Package, Texture, *Filename, Args) ? Texture : nullptr;
}

