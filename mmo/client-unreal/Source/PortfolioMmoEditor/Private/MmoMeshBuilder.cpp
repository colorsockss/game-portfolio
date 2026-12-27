#include "MmoMeshBuilder.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "PhysicsEngine/BodySetup.h"
#include "StaticMeshAttributes.h"
#include "StaticMeshOperations.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"

DEFINE_LOG_CATEGORY_STATIC(LogMmoMeshBuilder, Log, All);

namespace
{
	UStaticMesh* Open(const FString& PackageName)
	{
		// 있으면(레벨이 쓰는 중일 수 있음) 그 메시를 고쳐 쓴다. 파일을 먼저 지우면 메모리에 남은 옛 메시가 원본 데이터를 읽지 못한다.
		const FString ShortName = FPackageName::GetShortName(PackageName);
		UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *(PackageName + TEXT(".") + ShortName), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (Mesh)
		{
			Mesh->GetPackage()->FullyLoad();
			Mesh->SetNumSourceModels(0);
			Mesh->GetStaticMaterials().Reset();
			return Mesh;
		}
		return NewObject<UStaticMesh>(CreatePackage(*PackageName), *ShortName, RF_Public | RF_Standalone);
	}

	bool Save(UStaticMesh& Mesh)
	{
		Mesh.Build(true);
		Mesh.PostEditChange();
		FAssetRegistryModule::AssetCreated(&Mesh);
		const FString Filename = FPackageName::LongPackageNameToFilename(Mesh.GetPackage()->GetName(), FPackageName::GetAssetPackageExtension());
		FSavePackageArgs Args;
		Args.TopLevelFlags = RF_Public | RF_Standalone;
		if (!UPackage::SavePackage(Mesh.GetPackage(), &Mesh, *Filename, Args))
		{
			UE_LOG(LogMmoMeshBuilder, Error, TEXT("Could not save %s."), *Filename);
			return false;
		}
		return true;
	}
}

UStaticMesh* MmoMeshBuilder::Create(const FString& PackageName, const TArray<FVector3f>& Positions, const TArray<FVector2f>& UVs, const TArray<int32>& Triangles,
	UMaterialInterface* Material, bool bCollision, TConstArrayView<FVector3f> Normals, TConstArrayView<FColor> Colors)
{
	check(Normals.IsEmpty() || Normals.Num() == Positions.Num());
	check(Colors.IsEmpty() || Colors.Num() == Positions.Num());
	check(Positions.Num() == UVs.Num() && Triangles.Num() % 3 == 0);
	UStaticMesh* Mesh = Open(PackageName);

	FMeshDescription Description;
	FStaticMeshAttributes Attributes(Description);
	Attributes.Register();
	TVertexAttributesRef<FVector3f> VertexPositions = Attributes.GetVertexPositions();
	TVertexInstanceAttributesRef<FVector2f> InstanceUVs = Attributes.GetVertexInstanceUVs();
	Description.ReserveNewVertices(Positions.Num());
	Description.ReserveNewVertexInstances(Positions.Num());
	Description.ReserveNewTriangles(Triangles.Num() / 3);
	TArray<FVertexInstanceID> Instances;
	Instances.Reserve(Positions.Num());
	for (int32 Index = 0; Index < Positions.Num(); ++Index)
	{
		const FVertexID Vertex = Description.CreateVertex();
		VertexPositions[Vertex] = Positions[Index];
		const FVertexInstanceID Instance = Description.CreateVertexInstance(Vertex);
		InstanceUVs.Set(Instance, 0, UVs[Index]);
		if (!Normals.IsEmpty())
		{
			Attributes.GetVertexInstanceNormals()[Instance] = Normals[Index];
		}
		if (!Colors.IsEmpty())
		{
			// 메시를 만들 때 sRGB로 바뀌므로 미리 풀어 둔다.
			Attributes.GetVertexInstanceColors()[Instance] = FVector4f(FLinearColor(Colors[Index]));
		}
		Instances.Add(Instance);
	}
	const FPolygonGroupID Group = Description.CreatePolygonGroup();
	Attributes.GetPolygonGroupMaterialSlotNames()[Group] = TEXT("Material");
	for (int32 Index = 0; Index < Triangles.Num(); Index += 3)
	{
		Description.CreateTriangle(Group, { Instances[Triangles[Index]], Instances[Triangles[Index + 1]], Instances[Triangles[Index + 2]] });
	}

	FStaticMeshSourceModel& Source = Mesh->AddSourceModel();
	Source.BuildSettings.bRecomputeNormals = Normals.IsEmpty();
	Source.BuildSettings.bRecomputeTangents = true;
	Source.BuildSettings.bGenerateLightmapUVs = false;
	Mesh->CreateMeshDescription(0, MoveTemp(Description));
	Mesh->CommitMeshDescription(0);
	Mesh->GetStaticMaterials().Add(FStaticMaterial(Material, TEXT("Material"), TEXT("Material")));
	if (bCollision)
	{
		Mesh->CreateBodySetup();
		Mesh->GetBodySetup()->CollisionTraceFlag = CTF_UseComplexAsSimple;
	}
	return Save(*Mesh) ? Mesh : nullptr;
}

UStaticMesh* MmoMeshBuilder::Slice(const UStaticMesh& Source, const FString& PackageName, TFunctionRef<bool(FName, const FVector3f&, const FVector2f&)> Keep, const FVector& Margin)
{
	const FMeshDescription* Whole = Source.GetMeshDescription(0);
	if (!Whole)
	{
		return nullptr;
	}
	FMeshDescription Kept = *Whole;
	const FStaticMeshAttributes Attributes(Kept);
	const auto Positions = Attributes.GetVertexPositions();
	const auto UVs = Attributes.GetVertexInstanceUVs();
	TArray<FPolygonID> Rest;
	for (const FPolygonID Polygon : Kept.Polygons().GetElementIDs())
	{
		const FTriangleID Triangle = Kept.GetPolygonTriangles(Polygon)[0];
		FVector3f Center = FVector3f::ZeroVector;
		for (const FVertexID Vertex : Kept.GetTriangleVertices(Triangle))
		{
			Center += Positions[Vertex] / 3.f;
		}
		if (!Keep(Attributes.GetPolygonGroupMaterialSlotNames()[Kept.GetTrianglePolygonGroup(Triangle)], Center, UVs.Get(Kept.GetTriangleVertexInstances(Triangle)[0], 0)))
		{
			Rest.Add(Polygon);
		}
	}
	if (Rest.Num() == Kept.Polygons().Num())
	{
		return nullptr;
	}
	Kept.DeletePolygons(Rest);
	FElementIDRemappings Remappings;
	Kept.Compact(Remappings);
	// 지운 뒤에도 속성 배열은 원본 크기로 남아 파일이 커진다. 남은 것만 새 배열에 옮긴다.
	FMeshDescription Description;
	FStaticMeshAttributes(Description).Register();
	// 두 번째 UV는 낙엽과 꽃잎이 도는 중심이다. 채널 수를 맞춰 두지 않으면 옮길 때 빠진다.
	FStaticMeshAttributes(Description).GetVertexInstanceUVs().SetNumChannels(UVs.GetNumChannels());
	FStaticMeshOperations::AppendMeshDescription(Kept, Description, FStaticMeshOperations::FAppendSettings());

	UStaticMesh* Mesh = Open(PackageName);
	Mesh->AddSourceModel().BuildSettings = Source.GetSourceModel(0).BuildSettings;
	for (const FPolygonGroupID Group : Description.PolygonGroups().GetElementIDs())
	{
		const FName Slot = FStaticMeshConstAttributes(Description).GetPolygonGroupMaterialSlotNames()[Group];
		const FStaticMaterial* Material = Source.GetStaticMaterials().FindByPredicate([Slot](const FStaticMaterial& One) { return One.ImportedMaterialSlotName == Slot; });
		if (!Material)
		{
			UE_LOG(LogMmoMeshBuilder, Error, TEXT("%s has no material slot named %s."), *Source.GetName(), *Slot.ToString());
			return nullptr;
		}
		Mesh->GetStaticMaterials().Add(*Material);
	}
	Mesh->CreateMeshDescription(0, MoveTemp(Description));
	Mesh->CommitMeshDescription(0);
	Mesh->SetPositiveBoundsExtension(Margin);
	Mesh->SetNegativeBoundsExtension(Margin);
	return Save(*Mesh) ? Mesh : nullptr;
}
