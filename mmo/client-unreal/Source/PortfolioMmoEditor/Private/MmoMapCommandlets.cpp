#include "MmoMapCommandlets.h"

#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/LocalFogVolumeComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/LocalFogVolume.h"
#include "MmoBattleLighting.h"
#include "Game/MmoFieldLayout.h"
#include "Editor.h"
#include "EditorLevelUtils.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/LevelStreamingAlwaysLoaded.h"
#include "Engine/PointLight.h"
#include "Components/PointLightComponent.h"
#include "Misc/PackageName.h"
#include "EngineUtils.h"
#include "Components/SphereReflectionCaptureComponent.h"
#include "Engine/Level.h"
#include "Engine/MapBuildDataRegistry.h"
#include "Engine/SphereReflectionCapture.h"
#include "Engine/StaticMesh.h"
#include "FileHelpers.h"
#include "HAL/FileManager.h"
#include "MeshDescription.h"
#include "Game/MmoMapObject.h"
#include "Game/MmoTerrain.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "MmoMapDecoration.h"
#include "MmoTownGround.h"
#include "MmoMapChart.h"
#include "MmoMeshBuilder.h"
#include "StaticMeshResources.h"

DEFINE_LOG_CATEGORY_STATIC(LogMmoMap, Log, All);

namespace
{
	const TCHAR* const Level = TEXT("/Game/Maps/Field");
	const TCHAR* const PlaceholderMaterial = TEXT("/Game/Materials/M_Placeholder.M_Placeholder");

	/** 맵 생성기의 목록(생성물)과 놓인 것의 원본. */
	FString MapListPath() { return FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("../shared/data/files/Map.tsv")); }
	FString SourcePath() { return FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("../data/MapObjects.tsv")); }

	/** 메시가 아직 없는 키의 자리 표시: 엔진 기본 도형(지름·한 변 1 m, 가운데가 원점), 높이(m), 차지하는 칸에 대한 너비 비율, 색. */
	struct FPlaceholder
	{
		const TCHAR* Shape;
		double Height;
		double Fill;
		FLinearColor Color;
	};

	const FPlaceholder& PlaceholderOf(const FString& MeshKey)
	{
		static const TMap<FString, FPlaceholder> Table = {
			{ TEXT("house_small"), { TEXT("Cube"), 4.0, 1.0, FLinearColor(0.55f, 0.36f, 0.20f) } },
			{ TEXT("house_large"), { TEXT("Cube"), 5.5, 1.0, FLinearColor(0.48f, 0.30f, 0.18f) } },
			{ TEXT("tree"), { TEXT("Cone"), 4.5, 1.0, FLinearColor(0.12f, 0.38f, 0.12f) } },
			{ TEXT("rock"), { TEXT("Sphere"), 1.2, 1.0, FLinearColor(0.42f, 0.42f, 0.40f) } },
			{ TEXT("rock_large"), { TEXT("Sphere"), 2.2, 1.0, FLinearColor(0.36f, 0.36f, 0.35f) } },
			{ TEXT("fence"), { TEXT("Cube"), 1.1, 0.5, FLinearColor(0.40f, 0.27f, 0.14f) } },
			{ TEXT("mountain"), { TEXT("Cone"), 14.0, 1.4, FLinearColor(0.30f, 0.28f, 0.25f) } },
			{ TEXT("grass"), { TEXT("Cone"), 0.35, 0.6, FLinearColor(0.25f, 0.50f, 0.18f) } },
			{ TEXT("flower"), { TEXT("Sphere"), 0.3, 0.4, FLinearColor(0.90f, 0.70f, 0.20f) } },
		};
		static const FPlaceholder Unknown = { TEXT("Cube"), 1.0, 1.0, FLinearColor(1.0f, 0.0f, 1.0f) };
		const FPlaceholder* Found = Table.Find(MeshKey);
		return Found ? *Found : Unknown;
	}

	/** 맵 생성기의 kind 줄과 같은 형식. */
	FString KindLine(const FMmoMapObjectKind& Kind)
	{
		return FString::Printf(TEXT("kind\t%d\t%d\t%d\t%d\t%d\t%s"), Kind.Id, Kind.Width, Kind.Depth, Kind.bBlocks ? 1 : 0, Kind.bBlocksCamera ? 1 : 0, *Kind.MeshKey);
	}

	using MmoMapChart::FPlaced;

	/** Map.tsv를 읽는다. 종류는 번호로, 놓인 줄은 파일의 차례로. */
	bool ReadMapList(TMap<int32, FMmoMapObjectKind>& Kinds, TArray<FPlaced>& Objects)
	{
		TArray<FString> Lines;
		if (!FFileHelper::LoadFileToStringArray(Lines, *MapListPath()))
		{
			UE_LOG(LogMmoMap, Error, TEXT("Could not read %s. Run npm run generate -- mmo."), *MapListPath());
			return false;
		}

		for (const FString& Line : Lines)
		{
			TArray<FString> Fields;
			Line.ParseIntoArray(Fields, TEXT("\t"), false);
			if (Fields.Num() == 7 && Fields[0] == TEXT("kind"))
			{
				FMmoMapObjectKind Kind;
				Kind.Id = FCString::Atoi(*Fields[1]);
				Kind.Width = FCString::Atoi(*Fields[2]);
				Kind.Depth = FCString::Atoi(*Fields[3]);
				Kind.bBlocks = Fields[4] == TEXT("1");
				Kind.bBlocksCamera = Fields[5] == TEXT("1");
				Kind.MeshKey = Fields[6];
				Kinds.Add(Kind.Id, Kind);
			}
			else if (Fields.Num() == 5 && Fields[0] == TEXT("object"))
			{
				Objects.Add({ FCString::Atoi(*Fields[1]), FCString::Atoi(*Fields[2]), FCString::Atoi(*Fields[3]), FCString::Atoi(*Fields[4]) });
			}
		}

		return true;
	}

	// 충돌 상자와 서버 배치는 그대로 두고 자연물의 보이는 밑동만 비탈에 맞춘다.
	void SeatMesh(AMmoMapObject& Object, const AMmoTerrain& Terrain)
	{
		const FString& Key = Object.Kind().MeshKey;
		UStaticMeshComponent& Component = Object.Mesh();
		UStaticMesh* Asset = Component.GetStaticMesh();
		if (!Asset || !MmoMapDecoration::Jitters(Key))
		{
			return;
		}
		const FVector Center = Object.GetActorLocation();
		const bool bTree = Key == TEXT("tree");
		if (!bTree && Key != TEXT("mountain") && Key != TEXT("hay"))
		{
			const FQuat Tilt = FQuat::FindBetweenNormals(FVector::UpVector, Terrain.NormalAt(Center.X, Center.Y));
			Component.SetWorldRotation(Tilt * Component.GetComponentQuat());
		}

		// 발자국의 가장 낮은 모서리 대신 실제 뿌리와 암반 가장자리의 접점을 읽는다.
		const FMeshDescription* Mesh = Asset->GetMeshDescription(0);
		if (!Mesh)
		{
			return;
		}
		const FTransform Transform = Component.GetComponentTransform();
		const double Bottom = Asset->GetBoundingBox().Min.Z;
		const double Band = Asset->GetBoundingBox().GetSize().Z * .04;
		double Gap = -DBL_MAX;
		for (const FVertexID Id : Mesh->Vertices().GetElementIDs())
		{
			const FVector Local(Mesh->GetVertexPosition(Id));
			if (Local.Z <= Bottom + Band)
			{
				const FVector P = Transform.TransformPosition(Local);
				Gap = FMath::Max(Gap, P.Z - (Local.Z - Bottom) * Transform.GetScale3D().Z - Terrain.HeightAt(P.X, P.Y));
			}
		}
		if (Gap > -DBL_MAX)
		{
			const double Sink = bTree ? 3. : 1.5;
			Component.AddWorldOffset(FVector(0., 0., -Gap - Sink));
		}
	}

	/**
	 * 메시의 키로 메시를 고른다(102: 나무·바위 등은 그 칸의 해시와 구역의 종류로 변형, 방향, 크기도 고름). 진짜 메시가 없으면 자리 표시
	 * 도형에 크기와 색(커스텀 프리미티브 데이터 0–2)을 입힌다.
	 */
	void ApplyMesh(AMmoMapObject& Object, UMaterialInterface* Placeholder, const FMmoFieldLayout& Layout, const FPlaced& Placed)
	{
		const FMmoMapObjectKind& Kind = Object.Kind();
		UStaticMeshComponent& Mesh = Object.Mesh();
		const FVector Center = Object.GetActorLocation() / 100.0;
		// 건물은 자연물과 다른 시드로 외형을 나눈다.
		const bool bJitter = MmoMapDecoration::Jitters(Kind.MeshKey);
		uint32 Value = MmoMapDecoration::Hash(Placed.X, Placed.Z, bJitter ? 1 : 70);
		if (Kind.MeshKey == TEXT("rock_large"))
		{
			// 같은 폭만큼 이어지는 암벽은 층진 바위와 둥근 바위를 교대로 놓는다.
			const int32 Column = FMath::FloorToInt(double(Placed.X) / Kind.Width);
			const int32 Row = FMath::FloorToInt(double(Placed.Z) / Kind.Depth);
			Value = (Value & ~1u) | (uint32(Column + Row) & 1u);
		}
		if (UStaticMesh* Real = MmoMapDecoration::VariantOf(Kind.MeshKey, Layout.KindAt(FMath::FloorToInt32(Center.Y), FMath::FloorToInt32(Center.X)), Value))
		{
			Mesh.SetStaticMesh(Real);
			double Height = 1.0;
			if (bJitter)
			{
				// 정사각형 발자국은 아무 방향, 길쭉하면 뒤집기와 조금만(메시가 발자국을 크게 벗어나지 않음). 산은 높이를 더 흔든다.
				const double Roll = (MmoMapDecoration::Hash(Placed.X, Placed.Z, 2) & 0xFFFF) / 65536.0;
				const double Yaw = Kind.Width == Kind.Depth ? Roll * 360.0 : ((Value >> 16) & 1) * 180.0 + (Roll - 0.5) * 16.0;
				const double Seed = (MmoMapDecoration::Hash(Placed.X, Placed.Z, 3) & 0xFFFF) / 65536.0;
				// 건초는 세 단이 이웃하는 자리에서도 한 칸 밖으로 밑동을 내밀지 않는다.
				const bool bSheaf = Kind.MeshKey == TEXT("hay");
				const double Scale = bSheaf ? .92 + .12 * Seed : .88 + .27 * Seed;
				Height = Kind.MeshKey == TEXT("mountain") ? 0.75 + 0.7 * Roll : Scale;
				if (bSheaf)
				{
					Height = .79 + .27 * Roll;
				}
				if (Kind.MeshKey == TEXT("rock_large"))
				{
					// 길쭉한 바위는 방향에 제약이 있어 높이도 독립적으로 바꾼다.
					Height *= .76 + .43 * Roll;
				}
				Mesh.SetRelativeRotation(FRotator(0.0, Yaw, 0.0));
				Mesh.SetRelativeScale3D(FVector(Scale, Scale, Height));
			}
			Object.SetHeight(Real->GetBoundingBox().Max.Z * Height / 100.0);
			return;
		}

		const FPlaceholder& Shape = PlaceholderOf(Kind.MeshKey);
		Mesh.SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), Shape.Shape, Shape.Shape)));
		Mesh.SetMaterial(0, Placeholder);
		// 액터의 로컬 X가 세로(depth), Y가 가로(width)다. 기본 도형은 1 m이고 가운데가 원점이라 높이의 절반만큼 올린다.
		Mesh.SetRelativeScale3D(FVector(Kind.Depth * Shape.Fill, Kind.Width * Shape.Fill, Shape.Height));
		Mesh.SetRelativeLocation(FVector(0.0, 0.0, Shape.Height * 50.0));
		Mesh.SetDefaultCustomPrimitiveDataVector4(0, FVector4(Shape.Color.R, Shape.Color.G, Shape.Color.B, 1.0));
		Object.SetHeight(Shape.Height);
	}

	// 서버의 좌표를 그대로 쓰도록 별도 레벨의 원점을 옮기지 않는다.
	ULevel* BattleLevel(UWorld& World, int32 Number)
	{
		const FString Package = FString::Printf(TEXT("/Game/Maps/Battle%02d"), Number);
		for (ULevelStreaming* Sub : World.GetStreamingLevels())
		{
			if (Sub && Sub->GetWorldAssetPackageName() == Package)
			{
				return Sub->GetLoadedLevel();
			}
		}
		const FString Filename = FPackageName::LongPackageNameToFilename(Package, FPackageName::GetMapPackageExtension());
		ULevelStreaming* Sub = FPackageName::DoesPackageExist(Package)
			? UEditorLevelUtils::AddLevelToWorld(&World, *Package, ULevelStreamingAlwaysLoaded::StaticClass())
			: UEditorLevelUtils::CreateNewStreamingLevelForWorld(World, ULevelStreamingAlwaysLoaded::StaticClass(), Filename, false, nullptr, false);
		World.SetCurrentLevel(World.PersistentLevel);
		return Sub ? Sub->GetLoadedLevel() : nullptr;
	}

	const FName BattleTag(TEXT("MmoBattleDecor"));
	const FName AirTag(TEXT("MmoBattleAir"));
	const TCHAR* BattleFrame = TEXT("/Game/Environment/Battles/SM_BattleFrame.SM_BattleFrame");

	void AddFurnaceGlow(UWorld& World, const FMmoFieldLayout::FZone& Zone, ULevel* Sub);
	void AddMist(UWorld& World, const FMmoFieldLayout::FZone& Zone, ULevel* Sub);
	bool AddAir(UWorld& World, const FMmoFieldLayout::FZone& Zone, ULevel* Sub);

	/**
	 * 60 m 바닥을 가운데 38 m와 테두리로 나눈다. 잘라 내는 재질은 휴대폰이 뒤에 가려진 땅을 미리 버리지 못하므로, 들쭉날쭉한 테두리에만 쓴다.
	 * 19 m는 import_props.py의 battle_ground()가 언제나 땅으로 두는 거리다.
	 */
	bool ShapeBattleSurface(AStaticMeshActor& Floor, int32 Battle)
	{
		constexpr double Core = 38. / 60.;
		const FString Name = FString::Printf(TEXT("/Game/Environment/Battles/MI_Battle%02d"), Battle);
		auto* Edge = LoadObject<UMaterialInterface>(nullptr, *Name);
		auto* Solid = LoadObject<UMaterialInterface>(nullptr, *(Name + TEXT("_Solid")));
		auto* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
		auto* Frame = LoadObject<UStaticMesh>(nullptr, BattleFrame, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Frame)
		{
			// 엔진 평면과 같은 UV와 앞면을 쓴다. 안쪽은 가운데 판과 2 cm 겹쳐 틈이 보이지 않게 한다.
			const float Hole = 50.f * (Core - .04 / 60.);
			TArray<FVector3f> Points;
			TArray<FVector2f> UVs;
			TArray<int32> Triangles;
			for (const float R : { 50.f, Hole })
			{
				for (const FVector2f& Corner : { FVector2f(-R, -R), FVector2f(R, -R), FVector2f(R, R), FVector2f(-R, R) })
				{
					Points.Add(FVector3f(Corner, 0.f));
					UVs.Add(Corner / 100.f + .5f);
				}
			}
			for (int32 I = 0; I < 4; ++I)
			{
				const int32 J = (I + 1) % 4;
				Triangles.Append({ I, 4 + I, J, J, 4 + I, 4 + J });
			}
			TArray<FVector3f> Normals;
			Normals.Init(FVector3f::UpVector, Points.Num());
			Frame = MmoMeshBuilder::Create(FPackageName::ObjectPathToPackageName(FString(BattleFrame)), Points, UVs, Triangles, Edge, false, Normals);
		}
		if (!Edge || !Solid || !Plane || !Frame)
		{
			return false;
		}
		auto* Rim = Floor.GetStaticMeshComponent();
		Rim->SetStaticMesh(Frame);
		Rim->SetMaterial(0, Edge);
		auto* Inner = FindObject<UStaticMeshComponent>(&Floor, TEXT("Core"));
		if (!Inner)
		{
			Inner = NewObject<UStaticMeshComponent>(&Floor, TEXT("Core"));
			Inner->SetMobility(Rim->Mobility);
			Inner->SetupAttachment(Rim);
			Floor.AddInstanceComponent(Inner);
			Inner->RegisterComponent();
		}
		Inner->SetStaticMesh(Plane);
		Inner->SetMaterial(0, Solid);
		Inner->SetRelativeScale3D(FVector(Core, Core, 1.));
		Inner->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Inner->SetCastShadow(false);
		return true;
	}

	/**
	 * 구역 하나의 장식(SM_DetailXX, 삼각형 최대 10만 개)을 바둑판 칸으로 나눠 화면 밖의 칸을 그리지 않게 한다. 카메라에는 구역의 3분의 1쯤만 보인다.
	 * 화로의 불꽃과 불티, 고목림의 반딧불이는 재질이 달라 한 메시에 모은다. 재질이 월드 좌표만 써서 나눠도 그림은 같다.
	 * 메시에 함께 든 꽃잎·눈·떠도는 빛은 버리고 AddAir가 같은 움직임에 구역의 모양을 입혀 그린다. 바다의 빛과 사막의 모래알은 어색해서 두지 않는다.
	 */
	bool ShapeBattleDetails(AStaticMeshActor& Dressing, int32 Battle)
	{
		constexpr int32 Side = 5;
		constexpr float Cell = 6000.f / Side;
		const FString Name = FString::Printf(TEXT("SM_Detail%02d"), Battle);
		auto* Whole = LoadObject<UStaticMesh>(nullptr, *(TEXT("/Game/Environment/Battles/") + Name));
		if (!Whole)
		{
			return false;
		}
		// details.py의 fleck이 넣은 표시값. 불꽃 슬롯에서 2는 떠도는 빛(고목림에서는 반딧불이), 4는 불티, 5는 화로의 불꽃이고, 나머지 슬롯에서 3은 떨어지는 조각, 3.5는 모래알이다.
		const auto Floats = [Battle](FName Slot, const FVector2f& UV) { return Slot == TEXT("Flame") ? UV.X < 3.f && Battle != 2 : FMath::IsNearlyEqual(UV.X, 3.f, .01f) || FMath::IsNearlyEqual(UV.X, 3.5f, .01f); };
		// 재질 M_FieldDetails가 흔드는 풀·꽃·연잎의 표시값이다(import_props.py의 battle_details).
		const auto Sways = [](float Kind) { return (Kind > .1f && Kind < 1.5f) || (Kind > 1.51f && Kind < 1.93f) || (Kind > 2.16f && Kind < 2.84f); };
		auto* Still = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Environment/Battles/MI_FieldStill.MI_FieldStill"));
		TArray<UStaticMesh*> Parts;
		TSet<const UStaticMesh*> Calm;
		int32 Dropped = 0;
		for (int32 Index = 0; Index <= Side * Side; ++Index)
		{
			bool bMoves = Index == Side * Side;
			const bool bFire = Index == Side * Side;
			const FString Package = FString::Printf(TEXT("/Game/Environment/Battles/Details/%s_%02d"), *Name, Index);
			const auto Keep = [&](FName Slot, const FVector3f& Center, const FVector2f& UV)
			{
				const int32 Column = FMath::Clamp(FMath::FloorToInt32((Center.X + 3000.f) / Cell), 0, Side - 1);
				const int32 Row = FMath::Clamp(FMath::FloorToInt32((Center.Y + 3000.f) / Cell), 0, Side - 1);
				const bool bFloats = Floats(Slot, UV), bFlame = Slot == TEXT("Flame");
				Dropped += bFire && bFloats;
				const bool bKept = !bFloats && (bFire ? bFlame : !bFlame && Row * Side + Column == Index);
				bMoves |= bKept && Slot == TEXT("Field") && Sways(UV.X);
				return bKept;
			};
			if (UStaticMesh* Part = MmoMeshBuilder::Slice(*Whole, Package, Keep, bFire ? FVector(350., 350., 150.) : FVector(60.)))
			{
				Parts.Add(Part);
				if (!bMoves)
				{
					Calm.Add(Part);
				}
			}
		}
		if (Parts.IsEmpty() || !Still)
		{
			return false;
		}
		auto* Root = Dressing.GetStaticMeshComponent();
		TArray<UStaticMeshComponent*> Old;
		Dressing.GetComponents(Old);
		for (UStaticMeshComponent* One : Old)
		{
			if (One != Root)
			{
				Dressing.RemoveInstanceComponent(One);
				One->DestroyComponent();
			}
		}
		int32 Triangles = 0;
		for (int32 Index = 0; Index < Parts.Num(); ++Index)
		{
			UStaticMeshComponent* Target = Root;
			if (Index)
			{
				Target = NewObject<UStaticMeshComponent>(&Dressing, *Parts[Index]->GetName());
				Target->SetMobility(Root->Mobility);
				Target->SetupAttachment(Root);
				Dressing.AddInstanceComponent(Target);
				Target->RegisterComponent();
			}
			Target->SetStaticMesh(Parts[Index]);
			Target->EmptyOverrideMaterials();
			const int32 Field = Parts[Index]->GetMaterialIndex(TEXT("Field"));
			if (Calm.Contains(Parts[Index]) && Field != INDEX_NONE)
			{
				Target->SetMaterial(Field, Still);
			}
			Target->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Target->SetCullDistance(10200.f);
			Triangles += Parts[Index]->GetNumTriangles(0);
		}
		UE_LOG(LogMmoMap, Display, TEXT("Split %s into %d parts (%d still), %d of %d triangles, %d floating ones dropped."), *Name, Parts.Num(), Calm.Num(), Triangles, Whole->GetNumTriangles(0), Dropped);
		return Triangles + Dropped == Whole->GetNumTriangles(0);
	}

	bool AddBattleSurface(UWorld& World, const FMmoFieldLayout::FZone& Zone, ULevel* Sub)
	{
		const FVector Center((Zone.Rect.Min.Y + Zone.Rect.Max.Y) * 50., (Zone.Rect.Min.X + Zone.Rect.Max.X) * 50., 1.);
		FActorSpawnParameters Spawn;
		Spawn.OverrideLevel = Sub;
		auto* Floor = World.SpawnActor<AStaticMeshActor>(Center, FRotator::ZeroRotator, Spawn);
		Floor->Tags.Add(BattleTag);
		Floor->SetActorLabel(FString::Printf(TEXT("Battle%02d_Surface"), Zone.Battle));
		auto* Mesh = Floor->GetStaticMeshComponent();
		if (!ShapeBattleSurface(*Floor, Zone.Battle))
		{
			return false;
		}
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCastShadow(false);
		Floor->SetActorScale3D(FVector(Zone.Rect.Height(), Zone.Rect.Width(), 1.));
		MmoBattleLighting::Apply(*Floor, Zone.Battle);
		if (Zone.Battle == 9)
		{
			AddFurnaceGlow(World, Zone, Sub);
		}
		AddMist(World, Zone, Sub);
		if (!AddAir(World, Zone, Sub))
		{
			return false;
		}
		const FString DressingPath = FString::Printf(TEXT("/Game/Environment/Battles/SM_Detail%02d"), Zone.Battle);
		if (FPackageName::DoesPackageExist(DressingPath))
		{
			auto* Dressing = World.SpawnActor<AStaticMeshActor>(Center, FRotator::ZeroRotator, Spawn);
			Dressing->Tags.Add(BattleTag);
			Dressing->SetActorLabel(FString::Printf(TEXT("Battle%02d_Details"), Zone.Battle));
			return ShapeBattleDetails(*Dressing, Zone.Battle);
		}
		return true;
	}

	/** 빛을 내는 소품과 그 빛. Up은 바닥에서의 높이, Forward는 물체 앞쪽으로 내미는 거리(cm)다. */
	struct FPropGlow
	{
		const TCHAR* Key;
		FLinearColor Color;
		float Intensity;
		float Radius;
		double Up;
		double Forward = 0.;
	};

	void AddGlow(UWorld& World, ULevel* Sub, const FVector& Position, const FLinearColor& Color, float Intensity, float Radius)
	{
		FActorSpawnParameters Spawn;
		Spawn.OverrideLevel = Sub;
		auto* Actor = World.SpawnActor<APointLight>(Position, FRotator::ZeroRotator, Spawn);
		Actor->Tags.Add(BattleTag);
		auto* Lamp = CastChecked<UPointLightComponent>(Actor->GetLightComponent());
		Lamp->SetMobility(EComponentMobility::Movable);
		Lamp->SetCastShadows(false);
		Lamp->SetAttenuationRadius(Radius);
		Lamp->SetSoftSourceRadius(24.f);
		Lamp->SetLightColor(Color);
		Lamp->SetIntensity(Intensity);
		Lamp->SetMaxDrawDistance(6400.f);
		Lamp->SetMaxDistanceFadeRange(900.f);
	}

	/** 공기에 떠 있는 것의 모양. 차례는 MmoZoneAir.inl의 cells와 같다. */
	enum EAir : uint8 { Glow, Petal, Leaf, Seed, Chip, Wisp, Snow, Star };

	/** 이펙트 생성기(MmoPlayerVfx.inl)가 만든 되풀이하는 불꽃·불티·빛 알갱이·안개를 놓는다. Color의 알파는 세기다. */
	AStaticMeshActor* AddAmbient(UWorld& World, ULevel* Sub, const TCHAR* Surface, const FVector& Position, const FLinearColor& Color, double Size = 1., EAir Air = Glow)
	{
		// 연기의 그림은 투명한 자리를 잘라 낸 판에 그린다(MmoPlayerVfx.inl의 BuildPuffs).
		const FString Kind(Surface);
		auto* Shape = LoadObject<UStaticMesh>(nullptr, Kind == TEXT("Mist") || Kind == TEXT("Smoke") ? TEXT("/Game/Effects/SM_VfxSmoke") : TEXT("/Game/Effects/SM_VfxDots"));
		auto* Material = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Effects/M_Vfx%s"), Surface));
		if (!Shape || !Material)
		{
			UE_LOG(LogMmoMap, Error, TEXT("Missing ambient effect %s: run MmoCreateEffectAssets first."), Surface);
			return nullptr;
		}
		FActorSpawnParameters Spawn;
		Spawn.OverrideLevel = Sub;
		auto* Actor = World.SpawnActor<AStaticMeshActor>(Position, FRotator::ZeroRotator, Spawn);
		Actor->Tags.Add(BattleTag);
		Actor->SetActorScale3D(FVector(Size));
		auto* Mesh = Actor->GetStaticMeshComponent();
		Mesh->SetMobility(EComponentMobility::Movable);
		Mesh->SetStaticMesh(Shape);
		Mesh->SetMaterial(0, Material);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCastShadow(false);
		Mesh->SetCullDistance(6400.f);
		Mesh->SetDefaultCustomPrimitiveDataVector4(0, FVector4(Color.R, Color.G, Color.B, Color.A));
		Mesh->SetDefaultCustomPrimitiveDataFloat(4, static_cast<float>(Air + FMath::Frac(Position.X * .00131 + Position.Y * .00227)));
		return Actor;
	}

	/** 바둑판이 드러나지 않게 칸마다 어긋나게 놓는 아홉 자리. */
	FVector Scatter(int32 I)
	{
		return FVector((I % 3 - 1) * 1700. + 520. * FMath::Sin(I * 2.4), (I / 3 - 1) * 1700. + 520. * FMath::Cos(I * 3.7), 0.);
	}

	/** 공기 중에 떠 있는 것(MmoZoneAir.inl). 떠오르는 빛 점 다섯 무리와, 구역 전체에 흩어져 떨어지거나 떠도는 조각이다. */
	bool AddAir(UWorld& World, const FMmoFieldLayout::FZone& Zone, ULevel* Sub)
	{
		const struct { FLinearColor Mote; EAir Shape; const TCHAR* Surface; FLinearColor Color; EAir Piece; int32 Count; } Airs[] = {
			{ FLinearColor::Transparent },
			{ { 1.f, .62f, .16f, .5f }, Seed, TEXT("Fall"), { 2.2f, 1.8f, .75f }, Leaf, 2 },
			{ { .26f, 1.f, .22f, .8f }, Leaf },
			{ { 1.f, .50f, .18f, .35f }, Chip },
			{ FLinearColor::Transparent },
			{ { 1.f, .55f, .70f, .6f }, Petal, TEXT("Fall"), { 2.3f, .98f, 1.45f }, Petal, 3 },
			{ { .62f, .30f, 1.f, .8f }, Wisp, TEXT("Drift"), { .57f, 1.f, .06f }, Wisp, 2 },
			{ { .62f, .82f, 1.f, .55f }, Snow, TEXT("Fall"), { 2.6f, 2.8f, 3.f }, Snow, 3 },
			{ { 1.f, .66f, .24f, .5f }, Glow },
			{ { 1.f, .26f, .05f, .8f }, Glow },
			{ { .36f, .56f, 1.f, .8f }, Star, TEXT("Drift"), { .33f, .50f, 1.f }, Star, 2 } };
		const auto& Air = Airs[Zone.Battle];
		const FVector Center((Zone.Rect.Min.Y + Zone.Rect.Max.Y) * 50., (Zone.Rect.Min.X + Zone.Rect.Max.X) * 50., 4.);
		TArray<AStaticMeshActor*> Swarms;
		// 비껴드는 빛줄기. 바닥이 스스로 빛나는 용광로에만 두지 않는다. 들판과 마을의 것은 AddFieldShafts가 놓는다.
		const FLinearColor Shafts[] = {
			FLinearColor::Transparent, { 1.f, .70f, .32f, .22f }, { .62f, 1.f, .72f, .32f }, { 1.f, .50f, .24f, .24f }, { .50f, .90f, .98f, .22f }, { 1.f, .58f, .52f, .30f },
			{ .44f, .74f, .84f, .22f }, { .80f, .90f, 1.f, .22f }, { 1.f, .74f, .34f, .26f }, FLinearColor::Transparent, { .46f, .64f, 1.f, .30f } };
		for (int32 I = 1; I < 9 && Shafts[Zone.Battle].A > 0.f; I += 2)
		{
			Swarms.Add(AddAmbient(World, Sub, TEXT("Shaft"), Center + Scatter(I), Shafts[Zone.Battle], 1.5));
		}
		for (int32 I = 0; I < 9 && Air.Mote.A > 0.f; I += 2)
		{
			const FVector Offset = Scatter(I);
			Swarms.Add(AddAmbient(World, Sub, TEXT("Mote"), Center + FVector(-Offset.Y, Offset.X, 0.), Air.Mote, 2.2, Air.Shape));
		}
		for (int32 I = 0; I < Air.Count; ++I)
		{
			// 무리마다 시차가 달라야 조각이 겹치지 않는다. 시차는 자리에서 나온다.
			Swarms.Add(AddAmbient(World, Sub, Air.Surface, Center + FVector(I * 130., 0., 0.), Air.Color, 1., Air.Piece));
			if (Swarms.Last())
			{
				// 조각은 셰이더가 메시(한 변 4 m)에서 멀리 옮긴다. 상자가 작으면 화면 안의 조각까지 함께 사라진다.
				Swarms.Last()->GetStaticMeshComponent()->SetBoundsScale(10.f);
			}
		}
		for (AStaticMeshActor* Swarm : Swarms)
		{
			if (!Swarm)
			{
				return false;
			}
			Swarm->Tags.Add(AirTag);
		}
		return true;
	}

	/** 전투 구역 밖의 들판과 마을에 비껴드는 빛줄기. 전투 구역처럼 30 m 안팎으로 벌려 한 화면에 한두 무리가 든다. */
	int32 AddFieldShafts(UWorld& World, const FMmoFieldLayout& Layout, const AMmoTerrain& Terrain)
	{
		int32 Placed = 0;
		for (const FMmoFieldLayout::FZone& Zone : Layout.Zones)
		{
			if (Zone.Battle)
			{
				continue;
			}
			// 들판은 밀짚색 볕. 마을은 희미하게 두어 광장의 무늬를 가리지 않는다.
			const FLinearColor Ray = Zone.Kind == 1 ? FLinearColor(.96f, .90f, .80f, .12f) : FLinearColor(.94f, 1.f, .60f, .17f);
			const FIntPoint Cells(FMath::RoundToInt(Zone.Rect.Width() / 30.), FMath::RoundToInt(Zone.Rect.Height() / 30.));
			for (int32 I = 0; I < Cells.X * Cells.Y; ++I)
			{
				const double X = Zone.Rect.Min.X + (I % Cells.X + .5) * Zone.Rect.Width() / Cells.X + 8. * FMath::Sin(I * 2.4);
				const double Z = Zone.Rect.Min.Y + (I / Cells.X + .5) * Zone.Rect.Height() / Cells.Y + 8. * FMath::Cos(I * 3.7);
				// 전투 구역에는 그 구역의 색으로 놓은 빛줄기가 있다.
				const bool bInside = Layout.Zones.ContainsByPredicate([X, Z](const FMmoFieldLayout::FZone& Other)
				{
					return Other.Battle && X > Other.Rect.Min.X - 15 && X < Other.Rect.Max.X + 15 && Z > Other.Rect.Min.Y - 15 && Z < Other.Rect.Max.Y + 15;
				});
				if (bInside)
				{
					continue;
				}
				AStaticMeshActor* Shaft = AddAmbient(World, World.PersistentLevel, TEXT("Shaft"), FVector(Z * 100., X * 100., Terrain.HeightAt(Z * 100., X * 100.) + 4.), Ray, 1.5);
				if (!Shaft)
				{
					return 0;
				}
				// BattleTag가 붙은 것은 전투 구역을 다시 만들 때 지워진다.
				Shaft->Tags = { AirTag };
				++Placed;
			}
		}
		return Placed;
	}

	/** 구역의 바닥을 낮게 흐르는 안개·먼지·연기. 싸우는 자리의 바닥이 보이게 옅게 둔다. */
	void AddMist(UWorld& World, const FMmoFieldLayout::FZone& Zone, ULevel* Sub)
	{
		const FLinearColor Colors[] = {
			{ 0.f, 0.f, 0.f, 0.f }, { .40f, .36f, .24f, .20f }, { .070f, .175f, .135f, .34f }, { .38f, .19f, .075f, .30f }, { .17f, .33f, .40f, .26f }, { .34f, .18f, .25f, .24f },
			{ .20f, .105f, .33f, .44f }, { .36f, .50f, .68f, .34f }, { .38f, .255f, .11f, .30f }, { .15f, .085f, .055f, .50f }, { .12f, .17f, .42f, .42f } };
		const FLinearColor Color = Colors[Zone.Battle];
		const FVector Center((Zone.Rect.Min.Y + Zone.Rect.Max.Y) * 50., (Zone.Rect.Min.X + Zone.Rect.Max.X) * 50., 4.);
		for (int32 I = 0; I < 9; ++I)
		{
			AddAmbient(World, Sub, TEXT("Mist"), Center + Scatter(I), Color, 3.2);
		}
	}

	/** 등불과 별 기둥 둘레를 맴도는 빛 점. */
	bool AddPropMote(UWorld& World, AMmoMapObject& Object)
	{
		const struct { const TCHAR* Key; FLinearColor Color; double Size; EAir Shape; } Motes[] = {
			{ TEXT("SM_BattleWispCage"), { .32f, 1.f, .08f, .8f }, 1.3, Wisp }, { TEXT("SM_BattleGroveShrine"), { .10f, 1.f, .38f, 1.f }, 1.3, Glow },
			{ TEXT("SM_BattleStarColumn"), { .24f, .46f, 1.f, .8f }, 1.1, Star }, { TEXT("SM_BattleOrrery"), { .24f, .46f, 1.f, .8f }, 2., Star } };
		for (const auto& Mote : Motes)
		{
			if (Object.Kind().MeshKey == Mote.Key)
			{
				AStaticMeshActor* Swarm = AddAmbient(World, Object.GetLevel(), TEXT("Mote"), Object.GetActorLocation(), Mote.Color, Mote.Size, Mote.Shape);
				if (Swarm)
				{
					Swarm->Tags.Add(AirTag);
				}
				return Swarm != nullptr;
			}
		}
		return false;
	}

	void AddPropLight(UWorld& World, AMmoMapObject& Object)
	{
		const FLinearColor Fire(1.f, .34f, .075f);
		const FLinearColor Window(1.f, .55f, .20f);
		const FPropGlow Glows[] = {
			{ TEXT("SM_BattleFireBowl"), Fire, 46000.f, 900.f, 165. },
			{ TEXT("bonfire"), Fire, 46000.f, 900.f, 120. },
			{ TEXT("SM_BattleWispCage"), FLinearColor(.26f, 1.f, .10f), 13000.f, 820.f, 150. },
			{ TEXT("SM_BattleCrucible"), Fire, 90000.f, 1350.f, 300., 380. },
			{ TEXT("SM_BattleOrrery"), FLinearColor(.36f, .55f, 1.f), 60000.f, 1400.f, 320. },
			{ TEXT("SM_BattleGroveShrine"), FLinearColor(.30f, 1.f, .56f), 30000.f, 900.f, 230., 210. },
			{ TEXT("SM_BattleTideBeacon"), Window, 60000.f, 1300.f, 420., 230. },
			{ TEXT("SM_BattleRoseCloister"), FLinearColor(1.f, .42f, .50f), 52000.f, 1100.f, 210., 190. },
			{ TEXT("SM_BattleHut"), Window, 11000.f, 800.f, 190., 330. },
			{ TEXT("SM_BattleSunObelisk"), FLinearColor(.10f, .42f, 1.f), 10000.f, 800.f, 150., 260. },
			// 새까만 덩어리로 남던 큰 구조물의 등불.
			{ TEXT("SM_BattleWreck"), Window, 52000.f, 1200.f, 300., 330. },
			{ TEXT("SM_BattleWindmill"), Window, 26000.f, 900.f, 230., 420. },
			{ TEXT("SM_BattleHayBarn"), Window, 26000.f, 850.f, 230., 470. },
			{ TEXT("SM_BattleMinePortal"), Fire, 46000.f, 1000.f, 260., 330. },
			{ TEXT("SM_BattleHoist"), Fire, 24000.f, 800.f, 220., 300. },
			{ TEXT("SM_BattleWolfGate"), Fire, 46000.f, 1050.f, 300., 330. },
			{ TEXT("SM_BattleFrostRampart"), FLinearColor(.30f, .62f, 1.f), 26000.f, 850.f, 220., 260. },
			{ TEXT("SM_BattleSunGate"), Fire, 40000.f, 1050.f, 300., 330. },
			{ TEXT("SM_BattleCherry"), FLinearColor(1.f, .46f, .56f), 26000.f, 850.f, 150., 260. },
			{ TEXT("SM_BattleSeraph"), FLinearColor(1.f, .74f, .36f), 30000.f, 900.f, 260., 330. },
			{ TEXT("bell_tower"), Window, 30000.f, 900.f, 260., 260. },
			{ TEXT("market_stall"), Window, 20000.f, 620.f, 175., 70. },
			{ TEXT("market_stand"), Window, 20000.f, 620.f, 175., 70. },
			{ TEXT("house_small"), Window, 22000.f, 700.f, 190., 290. },
			{ TEXT("house_large"), Window, 30000.f, 850.f, 230., 410. },
		};
		for (const FPropGlow& Glow : Glows)
		{
			if (Object.Kind().MeshKey == Glow.Key)
			{
				// 물체의 앞은 -X다(진입로를 찾는 AddApproach와 같다).
				AddGlow(World, Object.GetLevel(), Object.GetActorLocation() - Object.GetActorForwardVector() * Glow.Forward + FVector(0., 0., Glow.Up),
					Glow.Color, Glow.Intensity, Glow.Radius);
			}
		}
		const FString& Key = Object.Kind().MeshKey;
		const FVector Foot = Object.GetActorLocation();
		const FLinearColor Blaze(1.f, .23f, .025f, 1.f);
		if (Key == TEXT("SM_BattleFireBowl") || Key == TEXT("bonfire"))
		{
			AddAmbient(World, Object.GetLevel(), TEXT("Hearth"), Foot + FVector(0., 0., Key == TEXT("bonfire") ? 34. : 66.), Blaze);
			AddAmbient(World, Object.GetLevel(), TEXT("Cinder"), Foot + FVector(0., 0., 66.), Blaze);
		}
		else if (Key == TEXT("house_small"))
		{
			// 작은 집은 굴뚝이 가장 높다. 메시의 꼭대기 정점들 가운데에서 연기를 낸다.
			const auto* Mesh = Object.FindComponentByClass<UStaticMeshComponent>();
			const UStaticMesh* Shape = Mesh ? Mesh->GetStaticMesh() : nullptr;
			if (Shape && Shape->GetRenderData() && !Shape->GetRenderData()->LODResources.IsEmpty())
			{
				const FPositionVertexBuffer& Points = Shape->GetRenderData()->LODResources[0].VertexBuffers.PositionVertexBuffer;
				const double Crest = Shape->GetBoundingBox().Max.Z - 18.;
				FVector Sum = FVector::ZeroVector;
				int32 Count = 0;
				for (uint32 V = 0; V < Points.GetNumVertices(); ++V)
				{
					const FVector Point(Points.VertexPosition(V));
					if (Point.Z > Crest)
					{
						Sum += Point;
						++Count;
					}
				}
				if (Count > 0)
				{
					AddAmbient(World, Object.GetLevel(), TEXT("Smoke"), Mesh->GetComponentTransform().TransformPosition(Sum / Count), FLinearColor(.42f, .40f, .40f, 1.f));
				}
			}
		}
		else if (Key == TEXT("SM_BattleCrucible"))
		{
			AddAmbient(World, Object.GetLevel(), TEXT("Cinder"), Foot + FVector(0., 0., 520.), Blaze, 1.7);
		}
		AddPropMote(World, Object);
	}

	/** 용광로 바닥의 쇳물 수로(FurnaceFlow.ush와 같은 12 m 간격의 대각선)를 따라 낮은 빛을 놓는다. */
	void AddFurnaceGlow(UWorld& World, const FMmoFieldLayout::FZone& Zone, ULevel* Sub)
	{
		const FVector Center((Zone.Rect.Min.Y + Zone.Rect.Max.Y) * 50., (Zone.Rect.Min.X + Zone.Rect.Max.X) * 50., 70.);
		for (const double Across : { -6., 6. })
		{
			for (double Along = -20.; Along <= 20.; Along += 8.)
			{
				const FVector Offset((Along - Across) * UE_INV_SQRT_2 * 100., (Along + Across) * UE_INV_SQRT_2 * 100., 0.);
				AddGlow(World, Sub, Center + Offset, FLinearColor(1.f, .22f, .03f), 24000.f, 620.f);
			}
		}
	}

	bool VerifyReflections(UWorld& World)
	{
		int32 Count = 0;
		for (TActorIterator<ASphereReflectionCapture> It(&World); It; ++It)
		{
			const FReflectionCaptureMapBuildData* Data = It->GetCaptureComponent()->GetMapBuildData();
			if (!Data || Data->CubemapSize <= 0 || Data->FullHDRCapturedData.IsEmpty() || !(Data->AverageBrightness > 0))
			{
				UE_LOG(LogMmoMap, Error, TEXT("Missing or dark reflection capture: %s."), *It->GetActorLabel());
				return false;
			}
			++Count;
			UE_LOG(LogMmoMap, Display, TEXT("Verified %s: %d px, brightness %.4f."), *It->GetActorLabel(), Data->CubemapSize, Data->AverageBrightness);
		}
		return Count > 0;
	}

	// 지금의 빛으로 반사 환경을 다시 찍어 맵과 별도 패키지에 저장한다. GPU가 필요하다(-AllowCommandletRendering).
	bool BakeReflections(UWorld& World)
	{
		World.SendAllEndOfFrameUpdates();
		GEditor->BuildReflectionCaptures(&World);
		UMapBuildDataRegistry* Data = World.PersistentLevel->MapBuildData;
		if (!Data || !VerifyReflections(World) || !UEditorLoadingAndSavingUtils::SavePackages({ Data->GetOutermost() }, false))
		{
			UE_LOG(LogMmoMap, Error, TEXT("Could not save reflection captures for %s."), *World.GetName());
			return false;
		}
		return true;
	}

	// 지면을 굽는 도구에는 배치와 스케일을 적용한 뒤 수면에서 12 cm 이내인 밑면만 넘긴다.
	// 같은 바위도 높이, 기울기, 방향이 달라 레벨의 실제 변환을 읽는다.
	bool Waterline(UWorld& World, const FMmoFieldLayout::FZone& Area, const FString& Directory)
	{
		const FVector2D Center((Area.Rect.Min.X + Area.Rect.Max.X) * .5, (Area.Rect.Min.Y + Area.Rect.Max.Y) * .5);
		int32 Count = 0;
		TArray<FVector2f> Points;
		for (TActorIterator<AMmoMapObject> It(&World); It; ++It)
		{
			const UStaticMeshComponent& Component = It->Mesh();
			const FTransform& Transform = Component.GetComponentTransform();
			const FVector Origin = Transform.GetLocation();
			if (!Area.Rect.Contains(FIntPoint(FMath::FloorToInt32(Origin.Y * .01), FMath::FloorToInt32(Origin.X * .01))))
			{
				continue;
			}
			const UStaticMesh* Asset = Component.GetStaticMesh();
			const FMeshDescription* Mesh = Asset ? Asset->GetMeshDescription(0) : nullptr;
			if (!Mesh)
			{
				UE_LOG(LogMmoMap, Error, TEXT("Missing waterline mesh: %s"), *It->GetName());
				return false;
			}
			++Count;
			constexpr double Cut = 13.;
			for (const FTriangleID Id : Mesh->Triangles().GetElementIDs())
			{
				const auto Indices = Mesh->GetTriangleVertices(Id);
				FVector Prev = Transform.TransformPosition(FVector(Mesh->GetVertexPosition(Indices[2])));
				TArray<FVector, TInlineAllocator<4>> Clipped;
				for (FVertexID Vertex : Indices)
				{
					const FVector P = Transform.TransformPosition(FVector(Mesh->GetVertexPosition(Vertex)));
					if ((P.Z <= Cut) != (Prev.Z <= Cut))
					{
						Clipped.Add(FMath::Lerp(Prev, P, (Cut - Prev.Z) / (P.Z - Prev.Z)));
					}
					if (P.Z <= Cut)
					{
						Clipped.Add(P);
					}
					Prev = P;
				}
				for (int32 I = 2; I < Clipped.Num(); ++I)
				{
					for (int32 K : { 0, I - 1, I })
					{
						const FVector& P = Clipped[K];
						Points.Emplace(P.Y * .01 - Center.X, Center.Y - P.X * .01);
					}
				}
			}
		}
		const FString Folder = Directory / FString::Printf(TEXT("%02d"), Area.Battle);
		const FString Path = Folder / TEXT("water.bin");
		const FString Temp = FPaths::CreateTempFilename(*Folder, TEXT("Shore_"));
		const TArrayView<const uint8> Bytes(reinterpret_cast<const uint8*>(Points.GetData()), Points.Num() * sizeof(FVector2f));
		if (Points.IsEmpty() || !IFileManager::Get().MakeDirectory(*Folder, true)
			|| !FFileHelper::SaveArrayToFile(Bytes, *Temp) || !IFileManager::Get().Move(*Path, *Temp, true))
		{
			UE_LOG(LogMmoMap, Error, TEXT("Could not write waterline data: %s"), *Path);
			return false;
		}
		UE_LOG(LogMmoMap, Display, TEXT("Waterline %02d: %d objects, %d triangles."), Area.Battle, Count, Points.Num() / 3);
		return true;
	}

	/** 마을의 노출 상자와 안개를 새로 놓는다. 이미 있으면 바꾼다. */
	bool PlaceTownGrade(UWorld& World, const FMmoFieldLayout& Layout)
	{
		const FName Tag(TEXT("MmoTownGrade"));
		TArray<AActor*> Old;
		UGameplayStatics::GetAllActorsWithTag(&World, Tag, Old);
		for (AActor* Actor : Old)
		{
			World.DestroyActor(Actor);
		}
		const auto* Town = Layout.Zones.FindByPredicate([](const FMmoFieldLayout::FZone& Zone) { return Zone.Kind == 1; });
		if (!Town)
		{
			UE_LOG(LogMmoMap, Error, TEXT("Missing town zone"));
			return false;
		}
		FActorSpawnParameters Spawn;
		Spawn.OverrideLevel = World.PersistentLevel;
		AActor* Grade = World.SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity, Spawn);
		Grade->Tags.Add(Tag);
		Grade->SetActorLabel(TEXT("TownGrade"));
		MmoBattleLighting::ApplyTown(*Grade, FVector(Town->Rect.Height() * 50., Town->Rect.Width() * 50., 6000.));
		Grade->SetActorLocation(FVector((Town->Rect.Min.Y + Town->Rect.Max.Y) * 50., (Town->Rect.Min.X + Town->Rect.Max.X) * 50., 0.) + MmoBattleLighting::CameraOffset);
		// 들판의 안개와 같은 높이에 중심을 두어 같은 두께로 가라앉는다. 마을의 땅은 높이가 0이다.
		auto* Mist = World.SpawnActor<ALocalFogVolume>(Grade->GetActorLocation() - MmoBattleLighting::CameraOffset + FVector(0., 0., 240.), FRotator::ZeroRotator, Spawn);
		Mist->Tags.Add(Tag);
		Mist->SetActorLabel(TEXT("TownMist"));
		Mist->SetActorScale3D(FVector(5500. / ULocalFogVolumeComponent::GetBaseVolumeSize()));
		MmoBattleLighting::ApplyMist(*Mist->GetComponent(), MmoBattleLighting::TownMist);
		Mist->GetComponent()->MarkRenderStateDirty();
		return true;
	}

	/** 기존 배치와 반사 캡처는 유지하고 구역별 후처리만 검사하거나 다시 저장한다. */
	bool CheckBattleGrades(UWorld& World, bool bUpdate, bool bLighting)
	{
		TSet<ULevel*> Levels;
		TSet<ULevel*> MistLevels;
		if (bLighting)
		{
			// 전투 구역의 안개는 아래에서 구역의 값으로 다시 맞춘다.
			for (TActorIterator<ALocalFogVolume> Fog(&World); Fog; ++Fog)
			{
				MmoBattleLighting::ApplyMist(*Fog->GetComponent(), Fog->ActorHasTag(TEXT("MmoTownGrade")) ? MmoBattleLighting::TownMist : MmoBattleLighting::FieldMist);
				Fog->GetComponent()->MarkRenderStateDirty();
				MistLevels.Add(Fog->GetLevel());
			}
		}
		for (TActorIterator<AStaticMeshActor> It(&World); It; ++It)
		{
			UPostProcessComponent* Grade = It->FindComponentByClass<UPostProcessComponent>();
			if (!Grade || Grade->GetFName() != TEXT("FieldGrade"))
			{
				continue;
			}
			UBoxComponent* Box = Cast<UBoxComponent>(Grade->GetAttachParent());
			ULevel* Sub = It->GetLevel();
			const FString Name = FPackageName::GetShortName(Sub->GetOutermost());
			const int32 Index = FCString::Atoi(*Name.Right(2));
			if (!Box || Index < 1 || Index > 10 || Name != FString::Printf(TEXT("Battle%02d"), Index) || Levels.Contains(Sub))
			{
				UE_LOG(LogMmoMap, Error, TEXT("Unexpected grade parent or level: %s"), *Name);
				return false;
			}
			if (bUpdate)
			{
				MmoBattleLighting::ConfigureGrade(*Grade, *Box, Index);
			}
			if (bLighting)
			{
				// 안개는 공용 필드에, 보조광은 각 전투 구역의 바닥에 저장된다.
				auto* Fill = It->FindComponentByClass<USpotLightComponent>();
				ALocalFogVolume* Mist = nullptr;
				for (TActorIterator<ALocalFogVolume> Fog(&World); Fog; ++Fog)
				{
					if (FVector::DistSquared2D(Fog->GetActorLocation(), It->GetActorLocation()) < 1800. * 1800.)
					{
						if (Mist)
						{
							UE_LOG(LogMmoMap, Error, TEXT("Ambiguous battle fog in %s"), *Name);
							return false;
						}
						Mist = *Fog;
					}
					else
					{
						MmoBattleLighting::KeepMistOut(**Fog, It->GetActorLocation());
					}
				}
				if (!Fill || Fill->GetFName() != TEXT("FieldFill") || !Mist)
				{
					UE_LOG(LogMmoMap, Error, TEXT("Missing battle lighting in %s"), *Name);
					return false;
				}
				MmoBattleLighting::ConfigureFill(*Fill, Index);
				MmoBattleLighting::ApplyMist(*Mist->GetComponent(), Index);
				Mist->GetComponent()->MarkRenderStateDirty();
			}
			const FVector Center = It->GetActorLocation() + MmoBattleLighting::CameraOffset + FVector(0., 0., 2100.);
			float Middle = -1.f;
			float Edge = -1.f;
			Grade->EncompassesPoint(Center, 0.f, &Middle);
			Grade->EncompassesPoint(Center + FVector(Box->GetScaledBoxExtent().X + Grade->BlendRadius * .5, 0., 0.), 0.f, &Edge);
			UE_LOG(LogMmoMap, Display, TEXT("%s grade distances: center %.1f, transition %.1f cm"), *Name, Middle, Edge);
			if (Box->GetCollisionEnabled() != ECollisionEnabled::QueryOnly || Box->GetGenerateOverlapEvents() ||
				Box->GetCollisionResponseToChannels() != FCollisionResponseContainer(ECR_Ignore) ||
				!Grade->bEnabled || Grade->bUnbound || Grade->BlendWeight != 1.f || Grade->BlendRadius <= 0.f ||
				!FMath::IsNearlyZero(Middle) || !FMath::IsNearlyEqual(Edge, Grade->BlendRadius * .5f, 1.f))
			{
				UE_LOG(LogMmoMap, Error, TEXT("Invalid post process volume: %s"), *Name);
				return false;
			}
			Levels.Add(Sub);
		}
		if (Levels.Num() != 10)
		{
			UE_LOG(LogMmoMap, Error, TEXT("Expected 10 battle grades, found %d"), Levels.Num());
			return false;
		}
		if (bUpdate)
		{
			Levels.Append(MistLevels);
			for (ULevel* Sub : Levels)
			{
				if (!FEditorFileUtils::SaveLevel(Sub))
				{
					UE_LOG(LogMmoMap, Error, TEXT("Could not save %s"), *Sub->GetPathName());
					return false;
				}
			}
		}
		return true;
	}

	UWorld* LoadField()
	{
		UWorld* World = UEditorLoadingAndSavingUtils::LoadMap(Level);
		if (!World)
		{
			UE_LOG(LogMmoMap, Error, TEXT("Could not load %s. Run Scripts/create_content.py first."), Level);
		}
		return World;
	}
}

UMmoBuildMapCommandlet::UMmoBuildMapCommandlet()
{
	// 클라이언트 렌더링 장면이 있어야 반사 캡처의 큐브맵을 읽어 올 수 있다.
	IsClient = true;
	IsEditor = true;
	IsServer = false;
	LogToConsole = true;
}

int32 UMmoBuildMapCommandlet::Main(const FString& Params)
{
	// 같은 종류의 장식만 다시 맞출 때도 맵 전체 생성과 같은 해시와 접지 규칙을 거친다.
	FString Variant;
	if (FParse::Value(*Params, TEXT("RefreshVariant="), Variant))
	{
		const auto Layout = FMmoFieldLayout::Load();
		UWorld* World = LoadField();
		if (!Layout || !World || !MmoMapDecoration::Jitters(Variant))
		{
			return 1;
		}
		TActorIterator<AMmoTerrain> Terrain(World);
		if (!Terrain)
		{
			return 1;
		}
		TSet<ULevel*> Levels;
		int32 Updated = 0;
		for (TActorIterator<AMmoMapObject> It(World); It; ++It)
		{
			if (It->Kind().MeshKey != Variant)
			{
				continue;
			}
			FPlaced Item;
			FString Error;
			if (!It->ReadPlacement(Item.X, Item.Z, Item.Rotation, Error))
			{
				UE_LOG(LogMmoMap, Error, TEXT("Invalid placement of %s: %s"), *It->GetActorLabel(), *Error);
				return 1;
			}
			Item.Kind = It->Kind().Id;
			It->Mesh().SetRelativeLocation(FVector::ZeroVector);
			ApplyMesh(**It, nullptr, *Layout, Item);
			UStaticMesh* Asset = It->Mesh().GetStaticMesh();
			if (!Asset || !Asset->GetPathName().StartsWith(TEXT("/Game/Environment/")))
			{
				return 1;
			}
			SeatMesh(**It, **Terrain);
			It->MarkPackageDirty();
			Levels.Add(It->GetLevel());
			++Updated;
		}
		for (ULevel* Part : Levels)
		{
			if (!FEditorFileUtils::SaveLevel(Part))
			{
				return 1;
			}
		}
		UE_LOG(LogMmoMap, Display, TEXT("Refreshed %d %s actors in %d levels"), Updated, *Variant, Levels.Num());
		return Updated > 0 ? 0 : 1;
	}
	const bool bGradeOnly = FParse::Param(*Params, TEXT("GradeOnly"));
	const bool bLightingOnly = FParse::Param(*Params, TEXT("LightingOnly"));
	if (bGradeOnly || bLightingOnly || FParse::Param(*Params, TEXT("CheckGrades")))
	{
		UWorld* World = LoadField();
		const auto Map = FMmoFieldLayout::Load();
		return World && Map && (!bLightingOnly || PlaceTownGrade(*World, *Map))
			&& CheckBattleGrades(*World, bGradeOnly || bLightingOnly, bLightingOnly)
			&& (!FParse::Param(*Params, TEXT("Reflections")) || BakeReflections(*World)) ? 0 : 1;
	}
	if (FParse::Param(*Params, TEXT("FloorsOnly")))
	{
		UWorld* World = LoadField();
		int32 Shaped = 0;
		for (TActorIterator<AStaticMeshActor> It(World); World && It; ++It)
		{
			const FString Label = It->GetActorLabel();
			const bool bDetails = Label.EndsWith(TEXT("_Details"));
			if (!It->ActorHasTag(BattleTag) || !(bDetails || Label.EndsWith(TEXT("_Surface"))))
			{
				continue;
			}
			const int32 Battle = FCString::Atoi(*Label.Mid(6, 2));
			if (!(bDetails ? ShapeBattleDetails(**It, Battle) : ShapeBattleSurface(**It, Battle)) || !FEditorFileUtils::SaveLevel(It->GetLevel()))
			{
				UE_LOG(LogMmoMap, Error, TEXT("Could not shape %s."), *Label);
				return 1;
			}
			++Shaped;
		}
		UE_LOG(LogMmoMap, Display, TEXT("Shaped %d battle floors and details."), Shaped);
		return Shaped == 20 ? 0 : 1;
	}
	if (FParse::Param(*Params, TEXT("AirOnly")))
	{
		UWorld* World = LoadField();
		const auto Map = FMmoFieldLayout::Load();
		TSet<ULevel*> Levels;
		TArray<AStaticMeshActor*> Old;
		TArray<AMmoMapObject*> Props;
		for (TActorIterator<AStaticMeshActor> It(World); World && It; ++It)
		{
			const UMaterialInterface* Surface = It->GetStaticMeshComponent()->GetMaterial(0);
			if (It->ActorHasTag(AirTag) || (Surface && Surface->GetName() == TEXT("M_VfxShaft")))
			{
				Old.Add(*It);
			}
		}
		for (AStaticMeshActor* Actor : Old)
		{
			Levels.Add(Actor->GetLevel());
			World->EditorDestroyActor(Actor, true);
		}
		for (TActorIterator<AMmoMapObject> It(World); World && It; ++It)
		{
			Props.Add(*It);
		}
		int32 Motes = 0;
		for (AMmoMapObject* Prop : Props)
		{
			if (AddPropMote(*World, *Prop))
			{
				Levels.Add(Prop->GetLevel());
				++Motes;
			}
		}
		int32 Filled = 0;
		for (int32 I = 0; World && Map && I < Map->Zones.Num(); ++I)
		{
			const FMmoFieldLayout::FZone& Zone = Map->Zones[I];
			ULevel* Sub = Zone.Battle ? BattleLevel(*World, Zone.Battle) : nullptr;
			if (Sub && AddAir(*World, Zone, Sub))
			{
				Levels.Add(Sub);
				++Filled;
			}
		}
		TActorIterator<AMmoTerrain> Terrain(World);
		const int32 Shafts = World && Map && Terrain ? AddFieldShafts(*World, *Map, **Terrain) : 0;
		if (!Shafts)
		{
			return 1;
		}
		Levels.Add(World->PersistentLevel);
		for (ULevel* Part : Levels)
		{
			UE_LOG(LogMmoMap, Display, TEXT("Saving the air of %s."), *Part->GetOutermost()->GetName());
			if (!FEditorFileUtils::SaveLevel(Part))
			{
				return 1;
			}
		}
		UE_LOG(LogMmoMap, Display, TEXT("Replaced %d swarms: %d prop motes, %d zones, %d field shafts."), Old.Num(), Motes, Filled, Shafts);
		return Filled == 10 ? 0 : 1;
	}
	if (FParse::Param(*Params, TEXT("TerrainOnly")))
	{
		UWorld* World = LoadField();
		const auto Map = FMmoFieldLayout::Load();
		return World && Map && MmoMapDecoration::RefreshTerrain(*World, *Map) ? 0 : 1;
	}
	if (FParse::Param(*Params, TEXT("FoliageOnly")))
	{
		UWorld* World = LoadField();
		const auto Map = FMmoFieldLayout::Load();
		return World && Map && MmoMapDecoration::RefreshFoliage(*World, *Map) ? 0 : 1;
	}
	if (FParse::Param(*Params, TEXT("ZoneSoilOnly")))
	{
		const auto Map = FMmoFieldLayout::Load();
		return Map && MmoMapDecoration::RefreshZoneSoil(*Map) ? 0 : 1;
	}
	if (FParse::Param(*Params, TEXT("TownGroundOnly")))
	{
		return MmoTownGround::Bake() ? 0 : 1;
	}
	const bool bFieldContacts = FParse::Param(*Params, TEXT("FieldContactsOnly"));
	if (bFieldContacts || FParse::Param(*Params, TEXT("TownContactsOnly")))
	{
		UWorld* World = LoadField();
		const auto Map = FMmoFieldLayout::Load();
		return World && Map && (bFieldContacts ? MmoMapDecoration::RefreshFieldContacts(*World, *Map)
			: MmoMapDecoration::RefreshTownContacts(*World, *Map)) && MmoTownGround::Bake() ? 0 : 1;
	}
	FString WaterDirectory;
	if (FParse::Value(*Params, TEXT("Waterline="), WaterDirectory))
	{
		UWorld* World = LoadField();
		const auto Map = FMmoFieldLayout::Load();
		if (!Map || !World || WaterDirectory.IsEmpty())
		{
			return 1;
		}
		int32 Written = 0;
		for (const auto& Area : Map->Zones)
		{
			if (Area.Battle == 4 || Area.Battle == 6)
			{
				if (!Waterline(*World, Area, WaterDirectory))
				{
					return 1;
				}
				++Written;
			}
		}
		return Written == 2 ? 0 : 1;
	}
	if (FParse::Param(*Params, TEXT("ChartOnly")))
	{
		UWorld* World = LoadField();
		const auto Map = FMmoFieldLayout::Load();
		return World && Map && MmoMapChart::Bake(*World, *Map) ? 0 : 1;
	}
	if (!IsAllowCommandletRendering() || !FApp::CanEverRender() || !GIsClient)
	{
		UE_LOG(LogMmoMap, Error, TEXT("MmoBuildMap needs -AllowCommandletRendering without -nullrhi for reflection captures."));
		return 1;
	}
	TMap<int32, FMmoMapObjectKind> Kinds;
	TArray<FPlaced> Objects;
	UMaterialInterface* Placeholder = LoadObject<UMaterialInterface>(nullptr, PlaceholderMaterial);
	UWorld* World = LoadField();
	const TOptional<FMmoFieldLayout> Layout = FMmoFieldLayout::Load();
	if (!ReadMapList(Kinds, Objects) || !World || !Placeholder || !Layout)
	{
		UE_LOG(LogMmoMap, Error, TEXT("Need Map.tsv and the data files (npm run generate -- mmo), the Field level and %s (Scripts/create_content.py)."), PlaceholderMaterial);
		return 1;
	}

	int32 Removed = 0;
	for (TActorIterator<AMmoMapObject> It(World); It; ++It)
	{
		World->EditorDestroyActor(*It, true);
		++Removed;
	}

	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (It->ActorHasTag(BattleTag))
		{
			World->EditorDestroyActor(*It, true);
		}
	}
	TMap<int32, ULevel*> Battles;
	for (const auto& Zone : Layout->Zones)
	{
		if (!Zone.Battle)
		{
			continue;
		}
		ULevel* Sub = BattleLevel(*World, Zone.Battle);
		if (Zone.Battle < 1 || Zone.Battle > 10 || !Sub || Battles.Contains(Zone.Battle) || !AddBattleSurface(*World, Zone, Sub))
		{
			UE_LOG(LogMmoMap, Error, TEXT("Could not prepare battle map %d."), Zone.Battle);
			return 1;
		}
		Battles.Add(Zone.Battle, Sub);
	}

	// 땅의 높낮이(106): 자연의 막는 것이 놓인 칸은 솟을 수 있다(집·울타리·소품의 칸은 낮은 땅이라 바닥이 평평함).
	TArray<bool> Natural;
	Natural.SetNumZeroed(Layout->Size * Layout->Size);
	for (const FPlaced& Placed : Objects)
	{
		const FMmoMapObjectKind* Kind = Kinds.Find(Placed.Kind);
		if (!Kind)
		{
			UE_LOG(LogMmoMap, Error, TEXT("Map.tsv places kind %d without its kind line."), Placed.Kind);
			return 1;
		}
		if (Kind->MeshKey != TEXT("mountain") && Kind->MeshKey != TEXT("rock_large") && Kind->MeshKey != TEXT("rock") && Kind->MeshKey != TEXT("tree"))
		{
			continue;
		}
		const FIntPoint Size = AMmoMapObject::Footprint(*Kind, Placed.Rotation);
		for (int32 Z = Placed.Z; Z < Placed.Z + Size.Y; ++Z)
		{
			for (int32 X = Placed.X; X < Placed.X + Size.X; ++X)
			{
				const int32 Column = X - Layout->Min;
				const int32 Row = Z - Layout->Min;
				if (Column >= 0 && Row >= 0 && Column < Layout->Size && Row < Layout->Size)
				{
					Natural[Row * Layout->Size + Column] = true;
				}
			}
		}
	}
	AMmoTerrain* Terrain = MmoMapDecoration::BuildTerrain(*World, *Layout, Natural);
	if (!Terrain)
	{
		return 1;
	}

	// 선로가 지나는 칸에 배치된 광차만 레일 상단에 안착시킨다.
	TSet<FIntPoint> Track;
	for (const FPlaced& Placed : Objects)
	{
		const FMmoMapObjectKind& Kind = Kinds.FindChecked(Placed.Kind);
		if (Kind.MeshKey == TEXT("SM_BattleRails"))
		{
			const FIntPoint Size = AMmoMapObject::Footprint(Kind, Placed.Rotation);
			for (int32 I = 0; I < Size.Y; ++I)
			{
				for (int32 J = 0; J < Size.X; ++J)
				{
					Track.Add(FIntPoint(Placed.X + J, Placed.Z + I));
				}
			}
		}
	}

	TArray<MmoMapDecoration::FTreeSpot> Trees;
	for (const FPlaced& Placed : Objects)
	{
		const FMmoMapObjectKind* Kind = Kinds.Find(Placed.Kind);
		FActorSpawnParameters Spawn;
		Spawn.OverrideLevel = Battles.FindRef(Layout->BattleAt(Placed.X, Placed.Z));
		AMmoMapObject* Object = World->SpawnActor<AMmoMapObject>(Spawn);
		Object->Place(*Kind, Placed.X, Placed.Z, Placed.Rotation);
		// 차지하는 사각형의 네 모서리와 가운데 중 가장 낮은 땅에 조금 묻는다(비탈에서 한쪽이 뜨지 않게).
		const FIntPoint Size = AMmoMapObject::Footprint(*Kind, Placed.Rotation);
		double Lowest = TNumericLimits<double>::Max();
		for (const FVector2D Corner : { FVector2D(0.0, 0.0), FVector2D(1.0, 0.0), FVector2D(0.0, 1.0), FVector2D(1.0, 1.0), FVector2D(0.5, 0.5) })
		{
			Lowest = FMath::Min(Lowest, Terrain->HeightAt((Placed.Z + Size.Y * Corner.Y) * 100.0, (Placed.X + Size.X * Corner.X) * 100.0));
		}
		// 평지에 쓰는 건물은 기초만 묻고 첫 단과 문지방은 지면 위로 남긴다.
		const bool bBuilding = Kind->MeshKey == TEXT("house_small") || Kind->MeshKey == TEXT("house_large") || Kind->MeshKey == TEXT("bell_tower");
		Object->SetActorLocation(Object->GetActorLocation() + FVector(0.0, 0.0, Lowest - (bBuilding ? 2.0 : 5.0)));
		if (Kind->MeshKey.StartsWith(TEXT("SM_Battle")))
		{
			const FString Path = TEXT("/Game/Environment/Tripo/") + Kind->MeshKey;
			UStaticMesh* Asset = LoadObject<UStaticMesh>(nullptr, *Path);
			if (!Asset || !Spawn.OverrideLevel)
			{
				UE_LOG(LogMmoMap, Error, TEXT("Missing battle mesh or placement outside battle: %s"), *Path);
				return 1;
			}
			Object->Mesh().SetStaticMesh(Asset);
			Object->SetHeight(Asset->GetBoundingBox().Max.Z / 100.);
			// 장미창 벽의 뒷면은 장식 없는 돌판이다. 카메라의 방향은 고정이므로 뒤가 보이는 벽은 그림만 돌려 앞면을 보인다(서버와 함께 쓰는 방향은 그대로).
			if (Kind->MeshKey == TEXT("SM_BattleRoseWall") && Placed.Rotation >= 180)
			{
				Object->Mesh().SetRelativeRotation(FRotator(0.0, 180.0, 0.0));
			}
			const bool bOnRails = Kind->MeshKey == TEXT("SM_BattleOreCart") && Track.Contains(FIntPoint(Placed.X, Placed.Z));
			Object->AddActorWorldOffset(FVector(0., 0., bOnRails ? 24. : Kind->bBlocks ? 4. : 5.));
			AddPropLight(*World, *Object);
		}
		else
		{
			ApplyMesh(*Object, Placeholder, *Layout, Placed);
			SeatMesh(*Object, *Terrain);
			AddPropLight(*World, *Object);
		}
		Object->SetActorLabel(FString::Printf(TEXT("%s_%d_%d"), *Kind->MeshKey, Placed.X, Placed.Z));
		Object->SetFolderPath(TEXT("Map"));
		if (Kind->MeshKey == TEXT("tree"))
		{
			Trees.Add({ Object->GetActorLocation().Y / 100.0, Object->GetActorLocation().X / 100.0 });
		}
	}

	if (!PlaceTownGrade(*World, *Layout) || !MmoMapDecoration::Decorate(*World, *Layout, Trees, *Terrain) || !AddFieldShafts(*World, *Layout, *Terrain))
	{
		return 1;
	}

	// 앞에서 구운 지면과 식생을 포함해 반사 환경을 저장한다.
	if (!BakeReflections(*World))
	{
		return 1;
	}

	for (const auto& Pair : Battles)
	{
		if (!FEditorFileUtils::SaveLevel(Pair.Value))
		{
			UE_LOG(LogMmoMap, Error, TEXT("Could not save Battle%02d"), Pair.Key);
			return 1;
		}
	}

	if (!UEditorLoadingAndSavingUtils::SaveMap(World, Level))
	{
		UE_LOG(LogMmoMap, Error, TEXT("Could not save %s."), Level);
		return 1;
	}
	if (!MmoMapChart::Bake(*World, *Layout) || !MmoTownGround::Bake())
	{
		return 1;
	}

	UE_LOG(LogMmoMap, Display, TEXT("Rebuilt %s: removed %d and placed %d map objects."), Level, Removed, Objects.Num());
	return 0;
}

UMmoExportMapCommandlet::UMmoExportMapCommandlet()
{
	IsClient = false;
	IsEditor = true;
	IsServer = false;
	LogToConsole = true;
}

int32 UMmoExportMapCommandlet::Main(const FString& Params)
{
	const bool bCheck = FParse::Param(*Params, TEXT("Check"));
	UWorld* World = LoadField();
	if (!World || (FParse::Param(*Params, TEXT("CheckReflections")) && !VerifyReflections(*World)))
	{
		return 1;
	}

	TArray<FPlaced> Placed;
	TMap<int32, FMmoMapObjectKind> Kinds;
	TArray<FString> Errors;
	for (TActorIterator<AMmoMapObject> It(World); It; ++It)
	{
		FPlaced Line;
		FString Error;
		if (!It->ReadPlacement(Line.X, Line.Z, Line.Rotation, Error))
		{
			Errors.Add(FString::Printf(TEXT("%s: %s"), *It->GetActorLabel(), *Error));
			continue;
		}
		Line.Kind = It->Kind().Id;
		Kinds.Add(Line.Kind, It->Kind());
		Placed.Add(Line);
	}

	if (!Errors.IsEmpty())
	{
		for (const FString& Error : Errors)
		{
			UE_LOG(LogMmoMap, Error, TEXT("%s"), *Error);
		}
		UE_LOG(LogMmoMap, Error, TEXT("%d map object(s) are off the 1 m / 90 degree grid. Nothing was written."), Errors.Num());
		return 1;
	}

	Placed.Sort();
	if (bCheck)
	{
		// 놓인 줄은 차례 없이, 종류의 줄은 놓인 것이 쓰는 것끼리 견준다. 놓이지 않은 종류의 줄은 Map.tsv에도 없다.
		TMap<int32, FMmoMapObjectKind> ListKinds;
		TArray<FPlaced> ListObjects;
		if (!ReadMapList(ListKinds, ListObjects))
		{
			return 1;
		}
		ListObjects.Sort();

		TArray<FString> Differences;
		ListKinds.KeySort(TLess<int32>());
		Kinds.KeySort(TLess<int32>());
		TArray<FString> LevelKinds, FileKinds;
		for (const TPair<int32, FMmoMapObjectKind>& Kind : Kinds) LevelKinds.Add(KindLine(Kind.Value));
		for (const TPair<int32, FMmoMapObjectKind>& Kind : ListKinds) FileKinds.Add(KindLine(Kind.Value));
		if (LevelKinds != FileKinds)
		{
			Differences.Add(FString::Printf(TEXT("kind lines: level [%s] / Map.tsv [%s]"), *FString::Join(LevelKinds, TEXT("; ")), *FString::Join(FileKinds, TEXT("; "))));
		}
		const int32 Count = FMath::Min(Placed.Num(), ListObjects.Num());
		for (int32 Index = 0; Index < Count && Differences.Num() < 5; ++Index)
		{
			const FPlaced& A = Placed[Index];
			const FPlaced& B = ListObjects[Index];
			if (A < B || B < A)
			{
				Differences.Add(FString::Printf(TEXT("object %d: level (%d, %d, %d, %d) / Map.tsv (%d, %d, %d, %d)"),
					Index, A.Kind, A.X, A.Z, A.Rotation, B.Kind, B.X, B.Z, B.Rotation));
			}
		}
		if (Placed.Num() != ListObjects.Num())
		{
			Differences.Add(FString::Printf(TEXT("the level places %d objects and Map.tsv %d"), Placed.Num(), ListObjects.Num()));
		}

		if (!Differences.IsEmpty())
		{
			for (const FString& Difference : Differences)
			{
				UE_LOG(LogMmoMap, Error, TEXT("%s"), *Difference);
			}
			UE_LOG(LogMmoMap, Error, TEXT("The Field level is out of date with Map.tsv. Rebuild it (MmoBuildMap) or export the level (MmoExportMap) and run npm run generate -- mmo."));
			return 1;
		}

		UE_LOG(LogMmoMap, Display, TEXT("The Field level matches Map.tsv (%d objects, %d kinds)."), Placed.Num(), Kinds.Num());
		return 0;
	}

	TArray<FString> Lines = {
		TEXT("# 맵에 놓인 것. 줄마다 종류(MapObjectKinds의 id), 위치 x, z(m, 정수), 방향(0·90·180·270도)이고 탭으로 나눈다."),
		TEXT("# 위치는 방향대로 돌린 뒤 차지하는 사각형의 작은 모서리다. #으로 시작하는 줄과 빈 줄은 건너뛴다."),
		TEXT("# Unreal 에디터의 MmoExportMap이 Field 레벨에서 내보낸다(줄은 종류, z, x, 방향의 차례). 손으로 고쳐도 되지만 MmoBuildMap으로 레벨도 다시 만든다."),
	};
	for (const FPlaced& Line : Placed)
	{
		Lines.Add(FString::Printf(TEXT("%d\t%d\t%d\t%d"), Line.Kind, Line.X, Line.Z, Line.Rotation));
	}

	const FString Text = FString::Join(Lines, TEXT("\n")) + TEXT("\n");
	if (!FFileHelper::SaveStringToFile(Text, *SourcePath(), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		UE_LOG(LogMmoMap, Error, TEXT("Could not write %s."), *SourcePath());
		return 1;
	}

	UE_LOG(LogMmoMap, Display, TEXT("Exported %d map objects to %s. Run npm run generate -- mmo."), Placed.Num(), *SourcePath());
	return 0;
}
