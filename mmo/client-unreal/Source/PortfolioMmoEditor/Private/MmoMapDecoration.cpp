#include "MmoMapDecoration.h"
#include "MmoBattleLighting.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Async/ParallelFor.h"
#include "FileHelpers.h"
#include "TextureCompiler.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/LocalFogVolumeComponent.h"
#include "Components/SphereReflectionCaptureComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/LocalFogVolume.h"
#include "Engine/SphereReflectionCapture.h"
#include "Game/MmoMapObject.h"
#include "MeshDescription.h"
#include "Game/MmoFieldLayout.h"
#include "Game/MmoTerrain.h"
#include "MmoMeshBuilder.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/Texture2D.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceConstant.h"
#include "Misc/PackageName.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"

DEFINE_LOG_CATEGORY_STATIC(LogMmoMapDecoration, Log, All);

namespace MmoMapDecoration
{
	namespace
	{
		/** 마스크의 한 변 픽셀 수(필드 600 m면 칸마다 1.7 픽셀). */
		/** 폭 30 cm의 바퀴 자국이 그려지도록 한 픽셀을 29 cm로 둔다. */
		constexpr int32 MaskResolution = 2048;
		const FName FoliageTag(TEXT("MmoFoliage"));

		// ZoneKind의 값.
		constexpr int32 Town = 1;
		constexpr int32 Hunting = 2;
		constexpr int32 Gathering = 3;
		constexpr int32 Boss = 4;

		double Hash01(int32 X, int32 Z, uint32 Salt)
		{
			return (Hash(X, Z, Salt) & 0xFFFFFF) / 16777216.0;
		}

		double SmoothStep(double A, double B, double X)
		{
			const double T = FMath::Clamp((X - A) / (B - A), 0.0, 1.0);
			return T * T * (3.0 - 2.0 * T);
		}

		/** 칸의 해시를 부드럽게 이은 0–1의 값 노이즈. */
		double Noise(double X, double Z, uint32 Salt)
		{
			const int32 IX = FMath::FloorToInt32(X);
			const int32 IZ = FMath::FloorToInt32(Z);
			const double SX = SmoothStep(0.0, 1.0, X - IX);
			const double SZ = SmoothStep(0.0, 1.0, Z - IZ);
			const double A = FMath::Lerp(Hash01(IX, IZ, Salt), Hash01(IX + 1, IZ, Salt), SX);
			const double B = FMath::Lerp(Hash01(IX, IZ + 1, Salt), Hash01(IX + 1, IZ + 1, Salt), SX);
			return FMath::Lerp(A, B, SZ);
		}

		/** 세 옥타브의 0–1 노이즈. 무늬 하나가 Scale m쯤이다. */
		double Fbm(double X, double Z, double Scale, uint32 Salt)
		{
			return 0.55 * Noise(X / Scale, Z / Scale, Salt) + 0.3 * Noise(X / Scale * 2.03, Z / Scale * 2.03, Salt + 1)
				+ 0.15 * Noise(X / Scale * 4.1, Z / Scale * 4.1, Salt + 2);
		}

		FVector2D Middle(const FIntRect& Rect)
		{
			return FVector2D((Rect.Min.X + Rect.Max.X) * 0.5, (Rect.Min.Y + Rect.Max.Y) * 0.5);
		}

		/** 땅의 무게(0–1). 아무것도 아니면 풀밭이다. */
		struct FWeights
		{
			double Dirt = 0.0;
			double Rut = 0.0;
			/** 마스크에 그리는 바퀴 자국. 군데군데 끊긴다. */
			double Track = 0.0;
			double Cobble = 0.0;
			double Scorched = 0.0;
			double Forest = 0.0;
		};

		double Bilinear(const TArray<double>& Values, int32 N, double U, double V);

		/** 현관에서 나와 큰길이나 광장에 합류하는 자갈길. 좌표는 맵의 (x, z) 미터다. */
		struct FApproach
		{
			TArray<FVector2D> Points;
			FBox2D Bounds{ ForceInit };
			FVector2D Door;
		};

		class FGround
		{
		public:
			FGround(UWorld& World, const FMmoFieldLayout& InLayout, const TArray<FTreeSpot>& Trees)
				: Layout(InLayout)
			{
				for (const FMmoFieldLayout::FZone& Zone : Layout.Zones)
				{
					if (Zone.Kind == Town)
					{
						TownRect = Zone.Rect;
						break;
					}
				}
				for (const FMmoFieldLayout::FZone& Zone : Layout.Zones)
				{
					if (Zone.Kind != Town)
					{
						Roads.Add({ Middle(TownRect), Middle(Zone.Rect) });
					}
				}

				for (TActorIterator<AMmoMapObject> It(&World); It; ++It)
				{
					const FString& Key = It->Kind().MeshKey;
					if (Key == TEXT("house_small") || Key == TEXT("house_large") || Key == TEXT("bell_tower"))
					{
						AddApproach(**It);
					}
				}

				// 나무마다 반지름 7 m의 가우스를 더한 칸마다의 밀도.
				Density.SetNumZeroed(Layout.Size * Layout.Size);
				for (const FTreeSpot& Tree : Trees)
				{
					for (int32 DZ = -7; DZ <= 7; ++DZ)
					{
						for (int32 DX = -7; DX <= 7; ++DX)
						{
							const int32 Column = FMath::FloorToInt32(Tree.X) + DX - Layout.Min;
							const int32 Row = FMath::FloorToInt32(Tree.Z) + DZ - Layout.Min;
							if (Column < 0 || Row < 0 || Column >= Layout.Size || Row >= Layout.Size)
							{
								continue;
							}
							const double Distance = FVector2D::Distance(FVector2D(Column + Layout.Min + 0.5, Row + Layout.Min + 0.5), FVector2D(Tree.X, Tree.Z));
							Density[Row * Layout.Size + Column] += FMath::Exp(-Distance * Distance / 18.0);
						}
					}
				}
			}

			FWeights At(double X, double Z) const
			{
				FWeights Weights;
				// 출입구에서 길의 중심을 울타리 틈에 맞추고 돌에서 흙으로 몇 m에 걸쳐 바꾼다.
				const double InsideTown = FMath::Min(FMath::Min(X - TownRect.Min.X, TownRect.Max.X - X),
					FMath::Min(Z - TownRect.Min.Y, TownRect.Max.Y - Z));
				const double TownWeight = SmoothStep(-3.5, 4.5, InsideTown + (Fbm(X, Z, 3.7, 18) - .5) * 4.5);
				// 자리를 노이즈로 흔들어 길과 광장의 가장자리가 굽게 보인다.
				const double BendScale = 1.0 + 4.0 * SmoothStep(1., 11., FMath::Abs(InsideTown));
				const FVector2D Bent = FVector2D(X, Z) + BendScale * FVector2D(Noise(X / 23., Z / 23., 11) - .5, Noise(X / 23., Z / 23., 12) - .5);
				double Road = 0.0;
				// 길섶은 넓은 굴곡과 풀 포기만 한 결로 파고들어 자로 그은 선이 되지 않는다.
				const double Width = (1. - TownWeight) * ((Noise(X / 9., Z / 9., 56) - .5) * 1.6 + (Fbm(X, Z, 2.3, 58) - .5) * 2.1 + (Noise(X / .7, Z / .7, 59) - .5) * .5 - .15);
				double Crown = 0.;
				for (const TPair<FVector2D, FVector2D>& Line : Roads)
				{
					const FVector2D Along = Line.Value - Line.Key;
					const double T = FMath::Clamp(FVector2D::DotProduct(Bent - Line.Key, Along) / Along.SizeSquared(), 0.0, 1.0);
					const double Distance = FVector2D::Distance(Bent, Line.Key + Along * T);
					// 너비 4–5 m. 구역의 가운데에 가까워지면 흐려진다.
					const double Strength = 1.0 - SmoothStep(0.55, 0.95, T);
					Road = FMath::Max(Road, (1.0 - SmoothStep(1.64 + Width, 3.0 + Width, Distance)) * Strength);
					// 두 바퀴의 간격은 유지하고 녹지와 돌길에 가까울수록 자국을 줄인다.
					const double Rut = 1. - SmoothStep(.04, .31, FMath::Abs(Distance - .83));
					Weights.Rut = FMath::Max(Weights.Rut, Rut * Strength * (1. - TownWeight));
					// 바퀴가 닿지 않는 가운데에는 풀이 띠로 남고, 발길이 잦은 곳에서는 끊긴다.
					Crown = FMath::Max(Crown, (1. - SmoothStep(.12, .52, Distance)) * SmoothStep(.44, .60, Fbm(X, Z, 5.2, 61)) * Strength * (1. - TownWeight));
				}

				if (TownWeight > 0.)
				{
					const double Radius = PlazaRadius();
					const double Plaza = 1.0 - SmoothStep(Radius - 1.0, Radius + .55, FVector2D::Distance(FVector2D(X, Z), Middle(TownRect)));
					Weights.Cobble = FMath::Max(Road, Plaza);
					Weights.Dirt = SmoothStep(0.5, 0.75, Fbm(X, Z, 9.0, 21)) * 0.6;
					const FVector2D Point(X, Z);
					for (const FApproach& Path : Paths)
					{
						if (!Path.Bounds.IsInside(Point))
						{
							continue;
						}
						double DistanceSq = 100.;
						for (int32 I = 1; I < Path.Points.Num(); ++I)
						{
							const FVector2D Delta = Point - Path.Points[I - 1];
							const FVector2D Segment = Path.Points[I] - Path.Points[I - 1];
							const double T = FMath::Clamp((Delta | Segment) / FMath::Max(.001, Segment.SizeSquared()), 0., 1.);
							DistanceSq = FMath::Min(DistanceSq, (Delta - T * Segment).SizeSquared());
						}
						const double Blend = SmoothStep(1., 3.5, (Point - Path.Door).Size());
						const double Edge = (Noise(X / 6., Z / 6., 95) - .5) * .52 * Blend;
						const double D = FMath::Sqrt(DistanceSq) - .54 * (1. - Blend) + Edge;
						Weights.Cobble = FMath::Max(Weights.Cobble, .84 * (1. - SmoothStep(.55, 1.38, D)));
						Weights.Dirt = FMath::Max(Weights.Dirt, .66 * (1. - SmoothStep(.9, 1.93, D)));
					}
				}
				if (TownWeight < 1.)
				{
					const double Grove = Bilinear(Density, Layout.Size, X - Layout.Min, Z - Layout.Min);
					// 큰 얼룩을 2–3 m의 결로 끊어 풀이 흙 안으로 파고들게 한다.
					const double Bare = SmoothStep(.49, .69, Fbm(X, Z, 8., 31) * .74 + Fbm(X, Z, 2.7, 33) * .26);
					Weights.Cobble *= TownWeight;
					// 흙은 .84까지만 쓰고 그 위는 바퀴 자국의 깊이다(create_content.py의 Rutted).
					Weights.Track = Weights.Rut * SmoothStep(.30, .56, Fbm(X, Z, 6.3, 63)) * Road;
					const double Trodden = FMath::Max(Road * .84 * (1. - .72 * Crown), Bare * .74);
					Weights.Dirt = FMath::Lerp(FMath::Lerp(Trodden, 1., Weights.Track), Weights.Dirt, TownWeight);
					Weights.Forest = (1. - TownWeight) * SmoothStep(.27, 1.23, Grove + (Fbm(X, Z, 9., 51) - .5) * .95);
				}

				for (const FMmoFieldLayout::FZone& Zone : Layout.Zones)
				{
					if (Zone.Kind == Boss)
					{
						const double Inside = FMath::Min(FMath::Min(X - Zone.Rect.Min.X, Zone.Rect.Max.X - X), FMath::Min(Z - Zone.Rect.Min.Y, Zone.Rect.Max.Y - Z));
						Weights.Scorched = FMath::Max(Weights.Scorched, SmoothStep(-6.0, 8.0, Inside + (Fbm(X, Z, 7.0, 41) - 0.5) * 10.0));
					}
				}
				return Weights;
			}

			double PlazaRadius() const { return FMath::Min(TownRect.Width(), TownRect.Height()) * .21; }
			FVector2D PlazaCenter() const { return Middle(TownRect); }

			bool HasClearApproaches() const { return bClear; }

		private:
			void AddApproach(const AMmoMapObject& Building)
			{
				const FVector Pos = Building.GetActorLocation();
				const FVector Out = -Building.GetActorForwardVector();
				const FVector2D Forward(Out.Y, Out.X);
				const FString& Key = Building.Kind().MeshKey;
				const bool bManor = Key == TEXT("house_large");
				const bool bTower = Key == TEXT("bell_tower");
				FApproach& Path = Paths.AddDefaulted_GetRef();
				FVector2D Door = FVector2D(Pos.Y, Pos.X) * .01 + Forward * (Building.Kind().Depth * .5);
				// 집은 맨 앞 30 cm의 낮은 돌계단 양 끝으로 진입로 중심을 찾는다.
				// 광장의 종탑은 양쪽 부벽이 계단보다 앞으로 나와 있어 중앙을 유지한다.
				const UStaticMesh* Asset = Building.Mesh().GetStaticMesh();
				if (const FMeshDescription* Mesh = !bTower && Asset ? Asset->GetMeshDescription(0) : nullptr)
				{
					const FBox Bounds = Asset->GetBoundingBox();
					FBox Step(ForceInit);
					for (const FVertexID Id : Mesh->Vertices().GetElementIDs())
					{
						const FVector V(Mesh->GetVertexPosition(Id));
						if (V.X <= Bounds.Min.X + 30. && V.Z <= Bounds.Min.Z + 20.)
						{
							Step += V;
						}
					}
					if (Step.IsValid)
					{
						const FVector Right = Building.Mesh().GetComponentTransform().TransformVector(FVector(0., Step.GetCenter().Y, 0.));
						Door += FVector2D(Right.Y, Right.X) * .01;
					}
				}
				Path.Door = Door;
				// 처마와 모서리 탑보다 들어간 계단까지 바닥을 잇는다.
				Path.Points.Add(Door - Forward * (bManor ? 1.65 : .5));
				const FVector2D Center = PlazaCenter();
				const FVector2D Offset = Door - Center;
				const double Ahead = -(Offset | Forward);
				const FVector2D CrossStreet = Offset + Forward * Ahead;
				// 작은 집은 가까운 대로에 합류하고 저택은 광장 가장자리를 향한다.
				const FVector2D End = bTower ? Door + Forward * 1.5 :
					bManor ? Center + Offset.GetSafeNormal() * (PlazaRadius() - 1.4) :
					Center + CrossStreet * .83;
				const double Lead = ((End - Door) | Forward) * .42;
				const FVector2D Control = Door + Forward * Lead;
				const int32 Count = FMath::Max(2, FMath::CeilToInt((End - Door).Size()));
				for (int32 I = 0; I <= Count; ++I)
				{
					const double T = double(I) / Count;
					Path.Points.Add(FMath::Square(1. - T) * Door + 2. * T * (1. - T) * Control + T * T * End);
				}
				for (const FVector2D& Point : Path.Points)
				{
					Path.Bounds += Point;
				}
				Path.Bounds = Path.Bounds.ExpandBy(3.);
				// 건물 안으로 들어간 첫 구간을 빼고 사람 한 명이 다닐 폭을 서버 격자와 대조한다.
				for (int32 I = 2; I < Path.Points.Num(); ++I)
				{
					const FVector2D A = Path.Points[I - 1];
					const FVector2D B = Path.Points[I];
					const FVector2D Tangent = (B - A).GetSafeNormal();
					const FVector2D Right(-Tangent.Y, Tangent.X);
					for (int32 J = 1; J <= 5; ++J)
					{
						for (double Side : { -.45, 0., .45 })
						{
							const FVector2D P = FMath::Lerp(A, B, J * .2) + Side * Right;
							if (!Layout.IsOpen(FMath::FloorToInt(P.X), FMath::FloorToInt(P.Y)))
							{
								UE_LOG(LogMmoMapDecoration, Error, TEXT("Blocked path from %s at %.2f, %.2f"), *Building.GetActorLabel(), P.X, P.Y);
								bClear = false;
								return;
							}
						}
					}
				}
			}

			bool bClear = true;
			const FMmoFieldLayout& Layout;
			FIntRect TownRect;
			TArray<TPair<FVector2D, FVector2D>> Roads;
			TArray<FApproach> Paths;
			TArray<double> Density;
		};

		/** N×N 격자를 반지름 Radius 칸의 상자로 흐린다(가로, 세로를 차례로. 밖은 가장자리 값). */
		TArray<double> Blur(const TArray<double>& Values, int32 N, int32 Radius)
		{
			TArray<double> Across;
			Across.SetNumUninitialized(N * N);
			TArray<double> Out;
			Out.SetNumUninitialized(N * N);
			for (int32 Pass = 0; Pass < 2; ++Pass)
			{
				const TArray<double>& From = Pass == 0 ? Values : Across;
				TArray<double>& To = Pass == 0 ? Across : Out;
				ParallelFor(N, [&](int32 Line)
				{
					for (int32 Index = 0; Index < N; ++Index)
					{
						double Sum = 0.0;
						for (int32 Offset = -Radius; Offset <= Radius; ++Offset)
						{
							const int32 Other = FMath::Clamp(Index + Offset, 0, N - 1);
							Sum += Pass == 0 ? From[Line * N + Other] : From[Other * N + Line];
						}
						(Pass == 0 ? To[Line * N + Index] : To[Index * N + Line]) = Sum / (Radius * 2 + 1);
					}
				});
			}
			return Out;
		}

		/** N×N 격자(칸의 가운데가 정수 + 0.5)의 값을 (U, V)(칸)에서 이어 읽는다. */
		double Bilinear(const TArray<double>& Values, int32 N, double U, double V)
		{
			const double X = FMath::Clamp(U - 0.5, 0.0, N - 1.0);
			const double Y = FMath::Clamp(V - 0.5, 0.0, N - 1.0);
			const int32 X0 = FMath::Min(FMath::FloorToInt32(X), N - 2);
			const int32 Y0 = FMath::Min(FMath::FloorToInt32(Y), N - 2);
			const double A = X - X0;
			const double B = Y - Y0;
			return FMath::Lerp(FMath::Lerp(Values[Y0 * N + X0], Values[Y0 * N + X0 + 1], A), FMath::Lerp(Values[(Y0 + 1) * N + X0], Values[(Y0 + 1) * N + X0 + 1], A), B);
		}

		/** 같은 맵을 다시 구울 때도 렌더러가 참조 중인 에셋을 유지한다. 저장이 끝날 때까지 기존 파일을 지우지 않는다. */
		template <typename T>
		T* GroundAsset(const TCHAR* Name, FString& Filename)
		{
			const FString Path = FString(TEXT("/Game/Environment/")) + Name;
			Filename = FPackageName::LongPackageNameToFilename(Path, FPackageName::GetAssetPackageExtension());
			if (FPackageName::DoesPackageExist(Path))
			{
				T* Asset = LoadObject<T>(nullptr, *(Path + TEXT(".") + Name));
				if (Asset)
				{
					if constexpr (std::is_same_v<T, UTexture2D>)
					{
						FTextureCompilingManager::Get().FinishCompilation({ Asset });
					}
					Asset->PreEditChange(nullptr);
				}
				return Asset;
			}
			return NewObject<T>(CreatePackage(*Path), Name, RF_Public | RF_Standalone);
		}

		bool Save(UObject* Asset, const FString& Filename)
		{
			UPackage* Package = Asset->GetOutermost();
			if (Package->HasAnyPackageFlags(PKG_NewlyCreated))
			{
				FAssetRegistryModule::AssetCreated(Asset);
			}
			FSavePackageArgs Args;
			Args.TopLevelFlags = RF_Public | RF_Standalone;
			if (!UPackage::SavePackage(Package, Asset, *Filename, Args))
			{
				UE_LOG(LogMmoMapDecoration, Error, TEXT("Could not save %s."), *Filename);
				return false;
			}
			return true;
		}

		/** 마스크를 굽는다: R 흙, G 돌길, B 그을린 땅, A 숲 바닥. 행이 z, 열이 x이고 텍스처 좌표 (0, 0)이 필드의 작은 모서리다. */
		UTexture2D* BakeMask(const FGround& Ground, const FMmoFieldLayout& Layout, AMmoTerrain& Terrain)
		{
			TArray<uint8> Pixels;
			Pixels.SetNumUninitialized(MaskResolution * MaskResolution * 4);
			const double Step = static_cast<double>(Layout.Size) / MaskResolution;
			ParallelFor(MaskResolution, [&](int32 Row)
			{
				for (int32 Column = 0; Column < MaskResolution; ++Column)
				{
					const FWeights Weights = Ground.At(Layout.Min + (Column + 0.5) * Step, Layout.Min + (Row + 0.5) * Step);
					uint8* Pixel = &Pixels[(Row * MaskResolution + Column) * 4];
					// TSF_BGRA8의 바이트 차례.
					Pixel[0] = static_cast<uint8>(FMath::RoundToInt32(Weights.Scorched * 255.0));
					Pixel[1] = static_cast<uint8>(FMath::RoundToInt32(Weights.Cobble * 255.0));
					Pixel[2] = static_cast<uint8>(FMath::RoundToInt32(Weights.Dirt * 255.0));
					Pixel[3] = static_cast<uint8>(FMath::RoundToInt32(Weights.Forest * 255.0));
				}
			});

			// 월드 지도와 미니맵에서 같은 길을 보이도록 북쪽이 위인 1 m 격자로 줄인다.
			TArray<int8> Relief;
			Relief.SetNumUninitialized(Layout.Size * Layout.Size);
			for (int32 Row = 0; Row < Layout.Size; ++Row)
			{
				const int32 V = MaskResolution - 1 - FMath::FloorToInt((Row + .5) / Step);
				for (int32 Column = 0; Column < Layout.Size; ++Column)
				{
					const int32 U = FMath::FloorToInt((Column + .5) / Step);
					const uint8* Pixel = &Pixels[(V * MaskResolution + U) * 4];
					Relief[Row * Layout.Size + Column] = (Pixel[1] * 36 + Pixel[2] * 18 - Pixel[3] * 19) / 255;
				}
			}
			Terrain.SetMapRelief(MoveTemp(Relief));

			FString Filename;
			UTexture2D* Texture = GroundAsset<UTexture2D>(TEXT("T_GroundMask"), Filename);
			if (!Texture)
			{
				UE_LOG(LogMmoMapDecoration, Error, TEXT("Could not load %s."), *Filename);
				return nullptr;
			}
			Texture->Source.Init(MaskResolution, MaskResolution, 1, 1, TSF_BGRA8, Pixels.GetData());
			Texture->SRGB = false;
			Texture->CompressionSettings = TC_Default;
			Texture->AddressX = TA_Clamp;
			Texture->AddressY = TA_Clamp;
			Texture->LODGroup = TEXTUREGROUP_World;
			Texture->PostEditChange();
			FTextureCompilingManager::Get().FinishCompilation({ Texture });
			return Save(Texture, Filename) ? Texture : nullptr;
		}

		constexpr int32 OcclusionSize = 2048;

		int32 ProjectBases(UWorld& World, const AMmoTerrain& Terrain, const FVector2D& Origin, double Step, double Ceiling,
			bool bTown, TArray<float>& Heights)
		{
			constexpr int32 N = OcclusionSize;
			Heights.SetNumZeroed(N * N);
			int32 Count = 0;
			for (TActorIterator<AMmoMapObject> It(&World); It; ++It)
			{
				if (!It->Kind().bBlocks)
				{
					continue;
				}
				const UStaticMeshComponent& Component = It->Mesh();
				if (bTown)
				{
					const FBox Box = Component.Bounds.GetBox();
					if (Box.Max.X < Origin.Y || Box.Min.X > Origin.Y + Step * N ||
						Box.Max.Y < Origin.X || Box.Min.Y > Origin.X + Step * N)
					{
						continue;
					}
				}
				const FMeshDescription* Mesh = Component.GetStaticMesh() ? Component.GetStaticMesh()->GetMeshDescription(0) : nullptr;
				if (!Mesh)
				{
					UE_LOG(LogMmoMapDecoration, Error, TEXT("No LOD0 geometry for %s."), *It->GetActorLabel());
					return -1;
				}
				++Count;
				const FTransform Transform = Component.GetComponentTransform();
				const auto Point = [&](FVertexID Id)
				{
					return Transform.TransformPosition(FVector(Mesh->GetVertexPosition(Id)));
				};
				// 위에서 보아 폭이 없는 벽과 가느다란 줄기도 찍히도록 반 칸 간격으로 면을 표본화한다.
				for (const FTriangleID Id : Mesh->Triangles().GetElementIDs())
				{
					const auto Vertices = Mesh->GetTriangleVertices(Id);
					const FVector A = Point(Vertices[0]);
					const FVector B = Point(Vertices[1]);
					const FVector C = Point(Vertices[2]);
					const double Base = Transform.GetLocation().Z;
					if (FMath::Min3(A.Z, B.Z, C.Z) > Base + Ceiling)
					{
						continue;
					}
					const double Span = FMath::Max3(FVector::Dist2D(A, B), FVector::Dist2D(B, C), FVector::Dist2D(C, A));
					const int32 Segments = FMath::Max(1, FMath::CeilToInt(2.0 * Span / Step));
					for (int32 I = 0; I <= Segments; ++I)
					{
						for (int32 J = 0; J <= Segments - I; ++J)
						{
							const FVector P = A + ((B - A) * I + (C - A) * J) / Segments;
							const int32 X = FMath::FloorToInt((P.Y - Origin.X) / Step);
							const int32 Z = FMath::FloorToInt((P.X - Origin.Y) / Step);
							if (X >= 0 && X < N && Z >= 0 && Z < N && (!bTown || P.Z <= Base + Ceiling))
							{
								const float Height = FMath::Min(Ceiling, P.Z - Terrain.HeightAt(P.X, P.Y));
								Heights[Z * N + X] = FMath::Max(Heights[Z * N + X], Height);
							}
						}
					}
				}
			}

			return Count;
		}

		// 600 m 필드에서 기둥이나 첫 계단은 기존 가림 지도의 한 픽셀보다 작을 수 있다.
		// 같은 텍스처의 알파에 광장 중심 80 m만 따로 굽는다. 값 1은 추가 가림이 없다는 뜻이다.
		bool TownOcclusion(UWorld& World, const AMmoTerrain& Terrain, const FVector2D& Center, TArray64<uint8>& Pixels)
		{
			constexpr int32 N = OcclusionSize;
			constexpr double Step = 8000. / N;
			TArray<float> Samples;
			const FVector2D Start = Center * 100. - FVector2D(4000.);
			const int32 Count = ProjectBases(World, Terrain, Start, Step, 78., true, Samples);
			if (Count <= 0 || Pixels.Num() != N * N * 4)
			{
				UE_LOG(LogMmoMapDecoration, Error, TEXT("Invalid town contact mask: %d meshes."), Count);
				return false;
			}
			// 아주 낮은 단 위에 높은 기둥만큼 짙은 그늘이 생기지 않게 한다.
			for (float& Value : Samples)
			{
				Value = FMath::Sqrt(FMath::Min(1.f, Value / 37.f));
			}
			// 두 방향으로 나눠 계산한다. 짧은 접점과 넓고 얕은 그늘을 각각 남긴다.
			TArray<float> Rows;
			Rows.SetNumUninitialized(N * N);
			const auto Shade = [](const float* X, int32 Stride)
			{
				float Result = X[0];
				for (int32 K = 1; K <= 12; ++K)
				{
					const float Kernel = 1.f - K / 13.f;
					Result = FMath::Max(Result, FMath::Max(X[-K * Stride], X[K * Stride]) * Kernel * Kernel);
				}
				return Result;
			};
			ParallelFor(N, [&](int32 Z)
			{
				const int32 Offset = Z * N;
				for (int32 X = 0; X < N; ++X)
				{
					Rows[Offset + X] = X < 12 || X >= N - 12 ? 0.f : Shade(&Samples[Offset + X], 1);
				}
			});
			ParallelFor(N, [&](int32 Z)
			{
				for (int32 X = 0; X < N; ++X)
				{
					const int32 I = Z * N + X;
					const float Weight = Z < 12 || Z >= N - 12 ? 0.f : Shade(&Rows[I], N);
					Pixels[I * 4 + 3] = FMath::RoundToInt(255.f * (1.f - .86f * Weight));
				}
			});
			UE_LOG(LogMmoMapDecoration, Display, TEXT("Baked town contacts from %d objects at %.2f cm."), Count, Step);
			return true;
		}

		// 가림 텍스처의 안 쓰던 두 채널에 지역 번호와 경계까지의 거리를 굽는다.
		// R은 필드 접지, A는 마을 전용이다. 번호는 농도가 0이 된 뒤에만 바뀌게 한다.
		void ZoneSoil(const FMmoFieldLayout& Layout, TArray64<uint8>& Pixels)
		{
			const double Step = static_cast<double>(Layout.Size) / OcclusionSize;
			ParallelFor(OcclusionSize, [&](int32 Row)
			{
				const double Z = Layout.Min + (Row + .5) * Step;
				uint8* Line = &Pixels[Row * OcclusionSize * 4];
				for (int32 Column = 0; Column < OcclusionSize; ++Column)
				{
					Line[Column * 4] = Line[Column * 4 + 1] = 0;
				}
				for (const auto& Zone : Layout.Zones)
				{
					if (!Zone.Battle || Z < Zone.Rect.Min.Y - 15. || Z > Zone.Rect.Max.Y + 15.)
					{
						continue;
					}
					const int32 Begin = FMath::Max(0, FMath::FloorToInt((Zone.Rect.Min.X - Layout.Min - 15.) / Step));
					const int32 End = FMath::Min(OcclusionSize, FMath::CeilToInt((Zone.Rect.Max.X - Layout.Min + 15.) / Step));
					for (int32 Column = Begin; Column < End; ++Column)
					{
						const double X = Layout.Min + (Column + .5) * Step;
						const double Dx = FMath::Max(Zone.Rect.Min.X - X, X - Zone.Rect.Max.X);
						const double Dz = FMath::Max(Zone.Rect.Min.Y - Z, Z - Zone.Rect.Max.Y);
						// 모퉁이 반지름 6 m인 사각형의 바깥쪽을 양수로 잡는다.
						const double Corner = FMath::Sqrt(FMath::Square(FMath::Max(Dx + 6., 0.)) + FMath::Square(FMath::Max(Dz + 6., 0.)));
						const double Distance = FMath::Min(FMath::Max(Dx, Dz) + 6., 0.) + Corner - 6.;
						const uint8 Amount = FMath::RoundToInt(FMath::Clamp(.5 - Distance / 24., 0., 1.) * 255.);
						uint8* Pixel = &Line[Column * 4];
						if (Pixel[0] <= Amount)
						{
							Pixel[0] = Amount;
							Pixel[1] = Zone.Battle * 22;
						}
					}
				}
			});
		}

		UTexture2D* SaveOcclusion(TArray64<uint8>& Pixels)
		{
			FString Filename;
			UTexture2D* Texture = GroundAsset<UTexture2D>(TEXT("T_GroundOcclusion"), Filename);
			if (!Texture)
			{
				return nullptr;
			}
			Texture->Source.Init(OcclusionSize, OcclusionSize, 1, 1, TSF_BGRA8, Pixels.GetData());
			Texture->SRGB = false;
			Texture->CompressionNoAlpha = false;
			Texture->CompressionSettings = TC_BC7;
			Texture->AddressX = Texture->AddressY = TA_Clamp;
			// Android에서 1024로 줄이지 않는 무리(DefaultDeviceProfiles.ini).
			Texture->LODGroup = TEXTUREGROUP_Project01;
			Texture->PostEditChange();
			FTextureCompilingManager::Get().FinishCompilation({ Texture });
			return Save(Texture, Filename) ? Texture : nullptr;
		}

		/** 실제 배치된 메시의 아래쪽 2 m를 높이 격자에 투영한다. 지붕과 수관은 지면을 검게 덮지 않는다. */
		UTexture2D* BakeGroundOcclusion(UWorld& World, const FMmoFieldLayout& Layout, const AMmoTerrain& Terrain, const FGround& Ground)
		{
			constexpr int32 N = OcclusionSize;
			const double Step = Layout.Size * 100.0 / N;
			const double Origin = Layout.Min * 100.0;
			TArray<float> Heights;
			const int32 Count = ProjectBases(World, Terrain, FVector2D(Origin, Origin), Step, 200., false, Heights);
			if (Count < 0)
			{
				return nullptr;
			}

			// 여덟 방향에서 주변 물체가 가리는 가장 큰 각도를 구한다. 먼 물체일수록 기여를 줄인다.
			TArray64<uint8> Pixels;
			Pixels.SetNumUninitialized(N * N * 4);
			ParallelFor(N, [&](int32 Z)
			{
				for (int32 X = 0; X < N; ++X)
				{
					const int32 Index = Z * N + X;
					float Sum = 0.0f;
					for (const FIntPoint D : { FIntPoint(1, 0), FIntPoint(1, 1), FIntPoint(0, 1), FIntPoint(-1, 1),
						FIntPoint(-1, 0), FIntPoint(-1, -1), FIntPoint(0, -1), FIntPoint(1, -1) })
					{
						const float Stride = Step * (D.X && D.Y ? 1.414214f : 1.0f);
						float Peak = 0.0f;
						for (int32 K = 1; K <= 7; ++K)
						{
							const int32 U = X + K * D.X;
							const int32 V = Z + K * D.Y;
							if (U < 0 || U >= N || V < 0 || V >= N)
							{
								break;
							}
							const float H = Heights[V * N + U];
							if (H > 0)
							{
								const float Distance = K * Stride;
								const float Weight = FMath::Max(0.0f, 1.0f - Distance / 220.0f);
								Peak = FMath::Max(Peak, Weight * H / FMath::Sqrt(H * H + Distance * Distance));
							}
						}
						Sum += Peak;
					}
					const float Contact = FMath::Min(1.0f, Heights[Index] / 55.0f);
					// 별도 텍스처 없이 길의 얕은 홈도 지면 가림에 포함한다.
					const double PX = (Origin + (X + .5) * Step) * .01;
					const double PZ = (Origin + (Z + .5) * Step) * .01;
					const double Rut = Ground.At(PX, PZ).Rut;
					const double Track = Rut * (.15 + .42 * Noise(PX / 3., PZ / 3., 57));
					const uint8 Value = FMath::RoundToInt(255. * FMath::Min(.74, Sum / 7.0 + .31 * Contact + Track));
					uint8* Pixel = &Pixels[Index * 4];
					Pixel[0] = Pixel[1] = Pixel[2] = Value;
					Pixel[3] = 255;
				}
			});

			UE_LOG(LogMmoMapDecoration, Display, TEXT("Baked %dx%d ground occlusion from %d meshes."), N, N, Count);
			ZoneSoil(Layout, Pixels);
			return TownOcclusion(World, Terrain, Ground.PlazaCenter(), Pixels) ? SaveOcclusion(Pixels) : nullptr;
		}

		/** 구역 중심 근처의 열린 칸에서 주변을 찍는다. 마을 안은 작은 반사 구를 하나 더 써서 건물 가까이의 반사를 구분한다. */
		void PlaceAtmosphere(UWorld& World, const FMmoFieldLayout& Layout, const AMmoTerrain& Terrain)
		{
			const FName Tag(TEXT("MmoFieldLighting"));
			for (TActorIterator<AActor> It(&World); It; ++It)
			{
				if (It->ActorHasTag(Tag))
				{
					World.EditorDestroyActor(*It, true);
				}
			}
			const auto Identify = [&](AActor* Actor, const TCHAR* Name, int32 Index)
			{
				Actor->Tags.Add(Tag);
				Actor->SetActorLabel(FString::Printf(TEXT("%s_%02d"), Name, Index));
				Actor->SetFolderPath(TEXT("Map/Lighting"));
			};
			const auto Location = [&](const FVector2D& Target)
			{
				FVector2D Best = Target;
				double Nearest = DBL_MAX;
				for (int32 Z = -12; Z <= 12; ++Z)
				{
					for (int32 X = -12; X <= 12; ++X)
					{
						const int32 I = FMath::FloorToInt(Target.X) + X;
						const int32 J = FMath::FloorToInt(Target.Y) + Z;
						const FVector2D Center(I + 0.5, J + 0.5);
						const double Distance = FVector2D::DistSquared(Target, Center);
						if (Distance < Nearest && Layout.IsOpen(I, J))
						{
							Nearest = Distance;
							Best = Center;
						}
					}
				}
				return FVector(Best.Y * 100, Best.X * 100, Terrain.HeightAt(Best.Y * 100, Best.X * 100) + 240);
			};
			int32 Captures = 0;
			const auto Capture = [&](const FVector& Center, float Radius)
			{
				auto* Actor = World.SpawnActor<ASphereReflectionCapture>(Center, FRotator::ZeroRotator);
				Identify(Actor, TEXT("FieldReflection"), ++Captures);
				auto* Probe = CastChecked<USphereReflectionCaptureComponent>(Actor->GetCaptureComponent());
				Probe->InfluenceRadius = Radius;
				Probe->MarkRenderStateDirty();
			};
			int32 Volumes = 0;
			for (const FMmoFieldLayout::FZone& Zone : Layout.Zones)
			{
				const FVector2D Center = Middle(Zone.Rect);
				const FVector Position = Location(Center);
				const float Width = FMath::Min(Zone.Rect.Width(), Zone.Rect.Height()) * 100.0f;
				Capture(Position, Width * (Zone.Kind == Boss ? 0.60f : 0.65f));
				if (Zone.Kind == Town)
				{
					Capture(Location(Center + FVector2D(Zone.Rect.Width() * .29, Zone.Rect.Height() * .26)), Width * .22f);
					continue;
				}

				auto* Mist = World.SpawnActor<ALocalFogVolume>(Position, FRotator::ZeroRotator);
				Identify(Mist, TEXT("FieldMist"), ++Volumes);
				// 구역 둘레의 길까지 덮되, 전투 구역이 가까우면 구역의 안쪽만 덮는다.
				double Reach = Width * .60;
				for (const FMmoFieldLayout::FZone& Other : Layout.Zones)
				{
					Reach = Other.Battle && &Other != &Zone ? FMath::Min(Reach, FVector::Dist2D(Position, Location(Middle(Other.Rect))) - 3000.) : Reach;
				}
				Mist->SetActorScale3D(FVector((Zone.Battle ? Width * .46 : FMath::Max(Reach, Width * .46)) / ULocalFogVolumeComponent::GetBaseVolumeSize()));
				ULocalFogVolumeComponent* Fog = Mist->GetComponent();
				Fog->FogAlbedo = Zone.Kind == Boss ? FLinearColor(.84f, .57f, .46f)
					: Zone.Kind == Gathering ? FLinearColor(.61f, .80f, .71f) : FLinearColor(.65f, .76f, .89f);
				MmoBattleLighting::ApplyMist(*Fog, Zone.Battle);
				Fog->MarkRenderStateDirty();
			}
			for (const FMmoFieldLayout::FZone& Zone : Layout.Zones)
			{
				for (TActorIterator<ALocalFogVolume> Fog(&World); Zone.Battle && Fog; ++Fog)
				{
					const FVector Center = Location(Middle(Zone.Rect));
					if (FVector::Dist2D(Fog->GetActorLocation(), Center) > 1800.)
					{
						MmoBattleLighting::KeepMistOut(**Fog, Center);
					}
				}
			}
		}

		/** 땅 머티리얼(M_Ground. Scripts/create_content.py)의 인스턴스에 마스크와 필드의 범위를 끼운다. */
		UMaterialInstanceConstant* GroundInstance(UTexture2D* Mask, UTexture2D* Occlusion, const FMmoFieldLayout& Layout, const FGround& Ground)
		{
			UMaterialInterface* Parent = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Ground.M_Ground"));
			if (!Parent)
			{
				UE_LOG(LogMmoMapDecoration, Error, TEXT("/Game/Materials/M_Ground is missing. Run Scripts/create_content.py first."));
				return nullptr;
			}
			FString Filename;
			UMaterialInstanceConstant* Instance = GroundAsset<UMaterialInstanceConstant>(TEXT("MI_Ground"), Filename);
			if (!Instance)
			{
				UE_LOG(LogMmoMapDecoration, Error, TEXT("Could not load %s."), *Filename);
				return nullptr;
			}
			Instance->SetParentEditorOnly(Parent);
			Instance->SetTextureParameterValueEditorOnly(FMaterialParameterInfo(TEXT("GroundMask")), Mask);
			Instance->SetTextureParameterValueEditorOnly(FMaterialParameterInfo(TEXT("GroundOcclusion")), Occlusion);
			Instance->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("FieldMin")), Layout.Min);
			Instance->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("FieldSize")), Layout.Size);
			// 월드 X, Y 순서로 광장의 중심을 넘기고 세 번째 성분에 반경(m)을 넣는다.
			Instance->SetVectorParameterValueEditorOnly(FMaterialParameterInfo(TEXT("PlazaCenter")), FLinearColor(Ground.PlazaCenter().Y, Ground.PlazaCenter().X, Ground.PlazaRadius(), 1.0f));
			for (const auto& Zone : Layout.Zones)
			{
				if (Zone.Kind == Boss)
				{
					const FVector2D Center = Middle(Zone.Rect);
					Instance->SetVectorParameterValueEditorOnly(FMaterialParameterInfo(TEXT("ArenaCenter")), FLinearColor(Center.Y, Center.X, 0.f));
					break;
				}
			}
			Instance->PostEditChange();
			return Save(Instance, Filename) ? Instance : nullptr;
		}

		/** 흩는 메시. 크기는 가져온 크기(Scripts/import_props.py)에 곱한다. Cull은 그리지 않는 거리(cm). */
		struct FScatterMesh
		{
			const TCHAR* Name;
			double MinScale;
			double MaxScale;
			bool bShadow;
			float Cull;
			/** 둘레 3×3 칸이 모두 열려야 놓는다(큰 것). */
			bool bWide;
		};

		const FScatterMesh ScatterMeshes[] = {
			{ TEXT("grass"), 0.8, 1.3, false, 5000.0f, false },
			{ TEXT("grass_2"), 0.8, 1.2, false, 5000.0f, false },
			{ TEXT("grass_3"), 0.9, 1.5, false, 5000.0f, false },
			{ TEXT("flower"), 0.8, 1.2, false, 5000.0f, false },
			{ TEXT("flower_2"), 0.8, 1.2, false, 5000.0f, false },
			{ TEXT("Foliage/plant_1"), 0.8, 1.2, false, 6000.0f, false },
			{ TEXT("Foliage/plant_3"), 0.8, 1.2, false, 6000.0f, false },
			{ TEXT("Foliage/plant_4"), 0.8, 1.2, false, 6000.0f, false },
			{ TEXT("Foliage/bush_1"), 0.8, 1.25, true, 8000.0f, true },
			{ TEXT("Foliage/bush_2"), 0.8, 1.25, true, 8000.0f, true },
			{ TEXT("Foliage/berries"), 0.8, 1.2, true, 8000.0f, true },
			{ TEXT("Foliage/stump"), 0.8, 1.2, true, 8000.0f, true },
			{ TEXT("Tripo/SM_FieldLog"), 0.9, 1.1, true, 8000.0f, true },
			{ TEXT("Foliage/pebble"), 0.6, 1.5, false, 6000.0f, false },
			{ TEXT("Foliage/twig"), 0.8, 1.3, false, 6000.0f, false },
			{ TEXT("Foliage/wheat"), 0.8, 1.2, false, 5000.0f, false },
			{ TEXT("Foliage/meadow"), 0.85, 1.47, false, 5800.0f, false },
			{ TEXT("rock_3"), 0.4, 0.8, true, 7000.0f, false },
			// 땅을 빈틈없이 덮는 풀밭 조각과 길가의 잔돌(Scripts/import_turf.py). 칸마다 고르지 않고 Carpet이 따로 깐다.
			{ TEXT("Turf/SM_Turf1"), 0.8, 1.25, false, 6400.0f, false },
			{ TEXT("Turf/SM_Turf2"), 0.8, 1.25, false, 6400.0f, false },
			{ TEXT("Turf/SM_Turf3"), 0.8, 1.2, false, 6400.0f, false },
			{ TEXT("Turf/SM_Rubble1"), 0.7, 1.3, false, 6400.0f, false },
			{ TEXT("Turf/SM_Rubble2"), 0.7, 1.3, false, 6400.0f, false },
			{ TEXT("Turf/SM_Turf4"), 0.75, 1.25, true, 6400.0f, false },
			{ TEXT("Turf/SM_Turf5"), 0.75, 1.3, true, 6400.0f, false },
		};
		constexpr int32 SmallRock = 17;
		constexpr int32 FirstTurf = 18;

		/** 구역의 종류마다 칸에 하나를 놓을 확률(뭉침을 곱하기 전)과 메시(ScatterMeshes의 번호)의 무게. */
		struct FScatterMix
		{
			double Density;
			TArray<TPair<int32, double>> Weights;
		};

		const FScatterMix& MixOf(int32 ZoneKind)
		{
			static const FScatterMix Wild = { 0.075, { { 16, 26 }, { 3, 4 }, { 4, 2 }, { 5, 5 }, { 6, 4 }, { 7, 3 }, { 8, 5 }, { 9, 4 }, { 10, 1 }, { 11, 1.5 }, { 12, 0.8 }, { 13, 4 } } };
			static const FScatterMix TownMix = { 0.34, { { 16, 48 }, { 2, 29 }, { 3, 15 }, { 4, 16 }, { 5, 21 }, { 7, 11 }, { 9, 7 }, { 13, 8 } } };
			static const FScatterMix GatheringMix = { 0.09, { { 16, 13 }, { 3, 14 }, { 4, 8 }, { 5, 4 }, { 6, 4 }, { 8, 3 }, { 10, 4 }, { 13, 2 }, { 15, 8 } } };
			static const FScatterMix BossMix = { 0.04, { { 14, 45 }, { 13, 40 }, { 2, 15 } } };
			return ZoneKind == Town ? TownMix : ZoneKind == Gathering ? GatheringMix : ZoneKind == Boss ? BossMix : Wild;
		}

		int32 Pick(const FScatterMix& Mix, double Roll)
		{
			double Total = 0.0;
			for (const TPair<int32, double>& Weight : Mix.Weights)
			{
				Total += Weight.Value;
			}
			Roll *= Total;
			for (const TPair<int32, double>& Weight : Mix.Weights)
			{
				if ((Roll -= Weight.Value) < 0.0)
				{
					return Weight.Key;
				}
			}
			return Mix.Weights.Last().Key;
		}

		/** 들판의 작은 무리: 초원에는 들꽃이 색깔별로 모여 피고, 맨흙의 가장자리에는 긴 풀과 돌무더기가 선다. */
		void Verge(TArray<TArray<FTransform>>& Instances, const FGround& Ground, const FMmoFieldLayout& Layout, const AMmoTerrain& Terrain, int32 X, int32 Z)
		{
			const double Bloom = SmoothStep(.56, .70, Fbm(X, Z, 15., 221));
			const bool bWhite = Fbm(X, Z, 31., 222) > .5;
			for (uint32 I = 0; I < 5; ++I)
			{
				const double PX = X + 2. * Hash01(X, Z, 230 + I * 5);
				const double PZ = Z + 2. * Hash01(X, Z, 231 + I * 5);
				const double Roll = Hash01(X, Z, 232 + I * 5);
				if (!Layout.IsOpen(FMath::FloorToInt(PX), FMath::FloorToInt(PZ)))
				{
					continue;
				}
				const FWeights Spot = Ground.At(PX, PZ);
				if (Spot.Cobble > .1 || Spot.Rut > .3 || Spot.Scorched > .1)
				{
					continue;
				}
				int32 Mesh = INDEX_NONE;
				double Size = .7 + .6 * Hash01(X, Z, 233 + I * 5);
				if (Spot.Dirt < .2 && Roll < Bloom * .62)
				{
					Mesh = Roll < Bloom * .17 ? 16 : bWhite ? 3 : 4;
				}
				else if (Spot.Dirt > .24 && Spot.Dirt < .62 && Roll < .46)
				{
					Mesh = Roll < .05 ? SmallRock : Roll < .14 ? 13 : FirstTurf + (Roll < .32 ? 5 : 2);
					Size *= Mesh == SmallRock ? .52 : 1.;
				}
				if (Mesh == INDEX_NONE)
				{
					continue;
				}
				const FVector Foot(PZ * 100., PX * 100., Terrain.HeightAt(PZ * 100., PX * 100.) - 2.);
				Instances[Mesh].Emplace(FRotator(0., Hash01(X, Z, 234 + I * 5) * 360., 0.), Foot, FVector(Size));
			}
		}

		/**
		 * 풀밭에는 2 m마다 잔디 조각을 빈틈없이 심고, 풀과 길이 만나는 띠에는 잔돌을 깐다. 길에 닿은 잎은 셰이더(M_Turf)가 땅속으로 숨기므로 띠까지 심는다.
		 * 바람결 구릉도 같은 잔디로 덮는다. NPC 자리는 비운다.
		 */
		void Carpet(TArray<TArray<FTransform>>& Instances, const FGround& Ground, const FMmoFieldLayout& Layout, const AMmoTerrain& Terrain)
		{
			constexpr int32 Pitch = 2;
			for (int32 Z = Layout.Min; Z < Layout.Min + Layout.Size; Z += Pitch)
			{
				for (int32 X = Layout.Min; X < Layout.Min + Layout.Size; X += Pitch)
				{
					const double PX = X + Pitch * Hash01(X, Z, 201);
					const double PZ = Z + Pitch * Hash01(X, Z, 202);
					const int32 CX = FMath::FloorToInt(PX), CZ = FMath::FloorToInt(PZ);
					const int32 Battle = Layout.BattleAt(CX, CZ);
					if (!Layout.IsOpen(CX, CZ) || Battle > 1)
					{
						continue;
					}
					bool bClear = true;
					for (const FIntPoint& Npc : Layout.Npcs)
					{
						bClear = bClear && (FMath::Abs(Npc.X - CX) > 2 || FMath::Abs(Npc.Y - CZ) > 2);
					}
					if (!bClear)
					{
						continue;
					}
					// 구릉의 길은 그 구역의 지도에만 있어 여기서는 모두 풀밭으로 본다.
					const FWeights Weights = Battle ? FWeights() : Ground.At(PX, PZ);
					const int32 Zone = Layout.KindAt(CX, CZ);
					const FVector Foot(PZ * 100., PX * 100., FMath::Max(Terrain.HeightAt(PZ * 100., PX * 100.), Battle ? 1. : -UE_BIG_NUMBER));
					const FQuat Tilt = FQuat::FindBetweenNormals(FVector::UpVector, Terrain.NormalAt(Foot.X, Foot.Y));
					const auto Put = [&](int32 Offset, uint32 Salt)
					{
						const FScatterMesh& Mesh = ScatterMeshes[FirstTurf + Offset];
						const double Scale = FMath::Lerp(Mesh.MinScale, Mesh.MaxScale, Hash01(X, Z, Salt)) * (Zone == Town ? .7 : 1.);
						Instances[FirstTurf + Offset].Emplace(Tilt * FQuat(FVector::UpVector, Hash01(X, Z, Salt + 1) * 2. * UE_PI), Foot, FVector(Scale));
					};
					const bool bMeadow = Weights.Dirt < .34 && Weights.Cobble < .12 && Weights.Scorched < .2;
					if (!bMeadow && Weights.Cobble < .5 && Hash01(X, Z, 205) < (Zone == Town ? .08 : .20))
					{
						Put(3 + (Hash01(X, Z, 206) < .6 ? 1 : 0), 207);
					}
					else if (Weights.Dirt < .62 && Weights.Cobble < .24 && Weights.Scorched < .3 && Hash01(X, Z, 203) < 1. - .72 * Weights.Forest)
					{
						const bool bDry = Hash01(X, Z, 204) < .02 + .16 * SmoothStep(.55, .8, Fbm(X, Z, 21., 212));
						Put(bDry ? 2 : Fbm(X, Z, 9., 211) > .47 ? 0 : 1, 207);
						// 키 큰 풀과 넓은 잎은 몇 미터짜리 무더기로 모아 고른 잔디와 번갈아 솟게 한다.
						if (bMeadow && Zone != Town && Hash01(X, Z, 241) < .46 * SmoothStep(.48, .62, Fbm(X, Z, 11., 242)))
						{
							Put(Fbm(X, Z, 7., 243) > .54 ? 6 : 5, 244);
						}
					}
					else
					{
						continue;
					}
					if (!Battle && Zone != Town && Zone != Boss)
					{
						Verge(Instances, Ground, Layout, Terrain, X, Z);
					}
				}
			}
		}

		/** 들판의 돌무리: 반쯤 묻힌 낮은 바위와 잔돌, 그 사이에서 자란 긴 풀을 한데 모아 빈 풀밭을 끊는다. 이동을 막지 않게 무릎 아래로 둔다. */
		void Outcrops(TArray<TArray<FTransform>>& Instances, const FGround& Ground, const FMmoFieldLayout& Layout, const AMmoTerrain& Terrain)
		{
			constexpr int32 Pitch = 10;
			for (int32 Z = Layout.Min; Z < Layout.Min + Layout.Size; Z += Pitch)
			{
				for (int32 X = Layout.Min; X < Layout.Min + Layout.Size; X += Pitch)
				{
					if (Hash01(X, Z, 301) > .52)
					{
						continue;
					}
					const FVector2D Center(X + Pitch * Hash01(X, Z, 302), Z + Pitch * Hash01(X, Z, 303));
					const int32 Count = 11 + FMath::FloorToInt(8. * Hash01(X, Z, 304));
					const double Lean = 2. * UE_PI * Hash01(X, Z, 305);
					for (int32 I = 0; I < Count; ++I)
					{
						const uint32 Salt = 310 + I * 5;
						const double Angle = 2. * UE_PI * Hash01(X, Z, Salt);
						const double Reach = 1.9 * FMath::Sqrt(Hash01(X, Z, Salt + 1));
						// 한쪽으로 길게 늘어선 무리라야 뿌려 놓은 것처럼 보이지 않는다.
						const FVector2D Point = Center + FVector2D(1.5 * Reach * FMath::Cos(Angle), .62 * Reach * FMath::Sin(Angle)).GetRotated(FMath::RadiansToDegrees(Lean));
						const int32 CX = FMath::FloorToInt(Point.X), CZ = FMath::FloorToInt(Point.Y);
						if (!Layout.IsOpen(CX, CZ) || Layout.BattleAt(CX, CZ) > 0 || Layout.KindAt(CX, CZ) == Town || Layout.KindAt(CX, CZ) == Boss)
						{
							continue;
						}
						const FWeights Spot = Ground.At(Point.X, Point.Y);
						if (Spot.Cobble > .05 || Spot.Rut > .2)
						{
							continue;
						}
						const int32 Mesh = I < 4 ? SmallRock : I < 8 ? 13 : FirstTurf + (I % 2 ? 5 : 1);
						const double Size = Mesh == SmallRock ? .30 + .62 * FMath::Square(Hash01(X, Z, Salt + 2)) : .7 + .6 * Hash01(X, Z, Salt + 2);
						const FVector Foot(Point.Y * 100., Point.X * 100., Terrain.HeightAt(Point.Y * 100., Point.X * 100.) - (Mesh == SmallRock ? 14. * Size : 1.5));
						Instances[Mesh].Emplace(FRotator(0., 360. * Hash01(X, Z, Salt + 3), 0.), Foot, FVector(Size, Size, Mesh == SmallRock ? Size * .72 : Size));
					}
				}
			}
		}

		/** 들판의 나무와 바위 둘레에 덤불, 고사리, 긴 풀, 쓰러진 나무를 한 덩어리로 두른다. 이미 막힌 칸의 곁에만 두어 지나다니는 자리와 몬스터를 가리지 않는다. */
		void Thickets(TArray<TArray<FTransform>>& Instances, const FGround& Ground, const FMmoFieldLayout& Layout, const AMmoTerrain& Terrain)
		{
			for (int32 Z = Layout.Min; Z < Layout.Min + Layout.Size; ++Z)
			{
				for (int32 X = Layout.Min; X < Layout.Min + Layout.Size; ++X)
				{
					const int32 Zone = Layout.KindAt(X, Z);
					if (Layout.IsOpen(X, Z) || Layout.BattleAt(X, Z) > 0 || (Zone != Hunting && Zone != Gathering)
						|| Hash01(X, Z, 401) > .10 + .22 * SmoothStep(.42, .62, Fbm(X, Z, 23., 402)))
					{
						continue;
					}
					// 한 그루의 한쪽에만 몰려야 자란 것처럼 보인다. 앞의 셋이 덤불, 그다음은 고사리와 긴 풀이다.
					const double Side = 2. * UE_PI * Hash01(X, Z, 403);
					const int32 Count = 8 + FMath::FloorToInt(6. * Hash01(X, Z, 404));
					for (int32 I = 0; I < Count; ++I)
					{
						const uint32 Salt = 410 + I * 5;
						const double Angle = Side + (Hash01(X, Z, Salt) - .5) * (I < 3 ? 1.9 : 2.8);
						const double Reach = (I < 3 ? 1.1 : 1.5) + (I < 3 ? .9 : 1.7) * Hash01(X, Z, Salt + 1);
						const double PX = X + .5 + Reach * FMath::Cos(Angle), PZ = Z + .5 + Reach * FMath::Sin(Angle);
						const int32 CX = FMath::FloorToInt(PX), CZ = FMath::FloorToInt(PZ);
						if (!Layout.IsOpen(CX, CZ) || Layout.KindAt(CX, CZ) != Zone || Layout.BattleAt(CX, CZ) > 0)
						{
							continue;
						}
						const FWeights Spot = Ground.At(PX, PZ);
						if (Spot.Cobble > .05 || Spot.Rut > .15 || Spot.Dirt > (I < 3 ? .5 : .62))
						{
							continue;
						}
						const double Roll = Hash01(X, Z, Salt + 2);
						const int32 Mesh = I == 3 && Roll < .22 ? 12 : I == 3 && Roll < .40 ? 11 : I < 3 ? (Roll < .46 ? 8 : Roll < .86 ? 9 : 10)
							: Roll < .28 ? 5 : Roll < .40 ? 7 : Roll < .52 ? 6 : FirstTurf + (Roll < .78 ? 6 : 5);
						const double Size = I == 0 ? 1.25 + .5 * Hash01(X, Z, Salt + 3) : I < 3 ? .75 + .55 * Hash01(X, Z, Salt + 3) : .9 + .55 * Hash01(X, Z, Salt + 3);
						const FVector Foot(PZ * 100., PX * 100., Terrain.HeightAt(PZ * 100., PX * 100.) - 4.);
						Instances[Mesh].Emplace(FRotator(0., 360. * Hash01(X, Z, Salt + 4), 0.), Foot, FVector(Size));
					}
				}
			}
		}

		/** 마을의 뜰: 집과 울타리를 따라 꽃밭과 산울타리를, 빈 잔디에는 이랑을 맞춘 텃밭을 놓는다. 밟고 지나가는 것만 두어 막힌 칸과 보이는 것이 어긋나지 않는다. */
		void Yards(TArray<TArray<FTransform>>& Instances, const FGround& Ground, const FMmoFieldLayout& Layout, const AMmoTerrain& Terrain)
		{
			constexpr int32 Red = 3, Lavender = 4, Fern = 5, Pink = 6, Bush = 8, Berries = 10, Pebble = 13, Wheat = 15;
			const auto Lawn = [&](int32 X, int32 Z)
			{
				return Layout.IsOpen(X, Z) && Layout.KindAt(X, Z) == Town && Ground.At(X + .5, Z + .5).Cobble < .05;
			};
			const auto Plant = [&](int32 Mesh, double PX, double PZ, double Size, double Turn, double Sink)
			{
				Instances[Mesh].Emplace(FRotator(0., 360. * Turn, 0.), FVector(PZ * 100., PX * 100., Terrain.HeightAt(PZ * 100., PX * 100.) - Sink), FVector(Size));
			};
			for (int32 Z = Layout.Min; Z < Layout.Min + Layout.Size; ++Z)
			{
				for (int32 X = Layout.Min; X < Layout.Min + Layout.Size; ++X)
				{
					if (!Lawn(X, Z))
					{
						continue;
					}
					// 막힌 칸(집, 울타리)과 맞닿은 칸이 꽃밭이다. 여섯 걸음쯤마다 꽃의 종류가 바뀌고 군데군데 비운다.
					const int32 WX = int32(!Layout.IsOpen(X + 1, Z)) - int32(!Layout.IsOpen(X - 1, Z));
					const int32 WZ = int32(!Layout.IsOpen(X, Z + 1)) - int32(!Layout.IsOpen(X, Z - 1));
					if ((WX || WZ) && Fbm(X, Z, 7., 502) > .43)
					{
						const double Kind = Hash01(FMath::DivideAndRoundDown(X, 6), FMath::DivideAndRoundDown(Z, 6), 501);
						const int32 Flower = Kind < .30 ? Lavender : Kind < .55 ? Pink : Kind < .80 ? Red : Fern;
						const bool bHedge = Hash01(X, Z, 503) < .20;
						for (int32 I = 0; I < 5; ++I)
						{
							const uint32 Salt = 510 + I * 4;
							const double Off = .5 + .42 * WX - .5 * WX * Hash01(X, Z, Salt), Side = .5 + .42 * WZ - .5 * WZ * Hash01(X, Z, Salt);
							const double PX = X + (WX ? Off : (I + Hash01(X, Z, Salt + 1)) * .2), PZ = Z + (WZ ? Side : (I + Hash01(X, Z, Salt + 1)) * .2);
							const bool bShrub = bHedge && I == 2;
							Plant(bShrub ? (Kind < .5 ? Bush : Berries) : Flower, PX, PZ, bShrub ? .85 + .35 * Hash01(X, Z, Salt + 2) : .85 + .5 * Hash01(X, Z, Salt + 2), Hash01(X, Z, Salt + 3), 2.);
						}
					}
				}
			}
			constexpr int32 Wide = 6, Deep = 4;
			TArray<FIntPoint> Plots;
			for (int32 Z = Layout.Min; Z < Layout.Min + Layout.Size; ++Z)
			{
				for (int32 X = Layout.Min; X < Layout.Min + Layout.Size; ++X)
				{
					// 텃밭끼리는 떨어뜨려 잔디가 남게 한다.
					bool bFree = Hash01(X, Z, 540) < .35 && !Plots.ContainsByPredicate([X, Z](const FIntPoint& P) { return FMath::Max(FMath::Abs(P.X - X), FMath::Abs(P.Y - Z)) < 13; });
					for (int32 I = -1; bFree && I <= Wide; ++I)
					{
						for (int32 J = -1; bFree && J <= Deep; ++J)
						{
							bFree = Lawn(X + I, Z + J);
						}
					}
					if (!bFree)
					{
						continue;
					}
					UE_LOG(LogMmoMapDecoration, Display, TEXT("Vegetable plot at (%d, %d)"), X, Z);
					// 잎채소는 풀에 묻혀 보이지 않으므로 색이 도드라지는 밀과 꽃을 심는다.
					const int32 Mesh = Plots.Num() % 3 == 1 ? Lavender : Plots.Num() % 3 == 2 ? Pink : Wheat;
					Plots.Add({ X, Z });
					for (int32 Row = 0; Row < Deep; ++Row)
					{
						for (int32 I = 0; I < 2 * Wide; ++I)
						{
							const uint32 Salt = 550 + (Row * 2 * Wide + I) * 3;
							Plant(Mesh, X + .25 + .5 * I + .10 * Hash01(X, Z, Salt), Z + .5 + Row + .10 * Hash01(X, Z, Salt + 1), (Mesh == Wheat ? .62 : .95) + .22 * Hash01(X, Z, Salt + 2), Hash01(X, Z, Salt + 2) * 7., 3.);
						}
					}
					for (int32 I = 0; I < 2 * (Wide + Deep) * 2; ++I)
					{
						// 텃밭의 둘레에 잔돌을 한 줄로 두른다.
						const double T = I * .5, W = Wide, D = Deep;
						const FVector2D P = T < W ? FVector2D(T, 0.) : T < W + D ? FVector2D(W, T - W) : T < 2. * W + D ? FVector2D(2. * W + D - T, D) : FVector2D(0., 2. * (W + D) - T);
						Plant(Pebble, X + P.X, Z + P.Y, 1.1 + .6 * Hash01(X, Z, 700 + I), Hash01(X, Z, 750 + I), 1.);
					}
				}
			}
		}

		/** 바람결 구릉의 물결: 바람이 부는 쪽으로 길게 눕는 띠를 이루어 누런 곡식과 들꽃이 자란다. 길과 마당은 구역의 지도에서 풀색이 아닌 곳이라 비운다. */
		void Drifts(TArray<TArray<FTransform>>& Instances, const FMmoFieldLayout& Layout, const AMmoTerrain& Terrain)
		{
			constexpr int32 Lavender = 4, Pink = 6, Wheat = 15, Side = 60;
			UTexture2D* Map = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Environment/Battles/Battle01/BaseColor.BaseColor"));
			TArray64<uint8> Pixels;
			if (!Map || Map->Source.GetFormat() != TSF_BGRA8 || !Map->Source.GetMipData(Pixels, 0))
			{
				UE_LOG(LogMmoMapDecoration, Error, TEXT("Cannot read the map of the windy hill."));
				return;
			}
			const int32 Across = Map->Source.GetSizeX(), Down = Map->Source.GetSizeY();
			FIntPoint Corner(MAX_int32, MAX_int32);
			for (int32 Z = Layout.Min; Z < Layout.Min + Layout.Size; ++Z)
			{
				for (int32 X = Layout.Min; X < Layout.Min + Layout.Size; ++X)
				{
					if (Layout.BattleAt(X, Z) == 1)
					{
						Corner = FIntPoint(FMath::Min(Corner.X, X), FMath::Min(Corner.Y, Z));
					}
				}
			}
			for (int32 Z = Corner.Y; Z < Corner.Y + Side; ++Z)
			{
				for (int32 X = Corner.X; X < Corner.X + Side; ++X)
				{
					for (int32 I = 0; I < 6; ++I)
					{
						const uint32 Salt = 600 + I * 5;
						const double PX = X + (I % 2 + Hash01(X, Z, Salt)) * .5, PZ = Z + (I / 2 + Hash01(X, Z, Salt + 1)) / 3.;
						const double Along = .86 * PX + .51 * PZ, Off = .86 * PZ - .51 * PX;
						const double Grain = Fbm(Along * .34, Off, 5.5, 601), Bloom = Fbm(Along * .5, Off, 5., 602);
						const bool bGrain = Hash01(X, Z, Salt + 2) < .92 * SmoothStep(.585, .66, Grain);
						if (!Layout.IsOpen(X, Z) || (!bGrain && Hash01(X, Z, Salt + 2) > .7 * SmoothStep(.57, .66, Bloom)))
						{
							continue;
						}
						// 지도의 세로는 북쪽이 위라 Z를 뒤집는다. 둘레 반 걸음까지 풀색이어야 길가에 걸치지 않는다.
						bool bGrass = true;
						for (const FVector2D& Step : { FVector2D(0., 0.), FVector2D(.7, 0.), FVector2D(-.7, 0.), FVector2D(0., .7), FVector2D(0., -.7) })
						{
							const int32 U = FMath::Clamp(FMath::FloorToInt((PX + Step.X - Corner.X) / Side * Across), 0, Across - 1);
							const int32 V = FMath::Clamp(FMath::FloorToInt((1. - (PZ + Step.Y - Corner.Y) / Side) * Down), 0, Down - 1);
							const FLinearColor Tint(reinterpret_cast<const FColor*>(Pixels.GetData())[int64(V) * Across + U]);
							bGrass = bGrass && Tint.G - Tint.R > .02;
						}
						if (!bGrass)
						{
							continue;
						}
						const int32 Mesh = bGrain ? Wheat : Fbm(PX, PZ, 12., 603) > .5 ? Lavender : Pink;
						const double Size = (bGrain ? .36 : .72) + .30 * Hash01(X, Z, Salt + 3);
						Instances[Mesh].Emplace(FRotator(0., 360. * Hash01(X, Z, Salt + 4), 0.), FVector(PZ * 100., PX * 100., FMath::Max(Terrain.HeightAt(PZ * 100., PX * 100.), 1.) - 3.), FVector(Size));
					}
				}
			}
		}

		/** 전투 구역의 바닥: 고목림에는 풀과 고사리 무더기를, 돌바닥 구역에는 부서진 돌 부스러기를 모아 놓는다. */
		void Litter(TArray<TArray<FTransform>>& Instances, const FMmoFieldLayout& Layout, const AMmoTerrain& Terrain)
		{
			constexpr int32 Pitch = 2;
			for (int32 Z = Layout.Min; Z < Layout.Min + Layout.Size; Z += Pitch)
			{
				for (int32 X = Layout.Min; X < Layout.Min + Layout.Size; X += Pitch)
				{
					const double PX = X + Pitch * Hash01(X, Z, 251);
					const double PZ = Z + Pitch * Hash01(X, Z, 252);
					const int32 CX = FMath::FloorToInt(PX), CZ = FMath::FloorToInt(PZ);
					if (!Layout.IsOpen(CX, CZ))
					{
						continue;
					}
					const int32 Battle = Layout.BattleAt(CX, CZ);
					const bool bForest = Battle == 2;
					const double Most = bForest ? 1. : Battle == 3 ? .62 : Battle == 8 ? .22 : Battle == 9 ? .30 : 0.;
					const double Roll = Hash01(X, Z, 253);
					// 고목림은 숲 바닥이라 빈터를 남기고 대부분을 덮는다.
					if (Roll >= Most * SmoothStep(bForest ? .26 : .40, bForest ? .50 : .62, Fbm(X, Z, 9., 254)))
					{
						continue;
					}
					const double Kind = Hash01(X, Z, 255);
					const int32 Mesh = FirstTurf + (bForest ? (Kind < .38 ? 0 : Kind < .64 ? 1 : Kind < .84 ? 6 : 5) : Kind < .45 ? 3 : 4);
					const FVector Foot(PZ * 100., PX * 100., FMath::Max(Terrain.HeightAt(PZ * 100., PX * 100.), 1.));
					const double Size = FMath::Lerp(ScatterMeshes[Mesh].MinScale, ScatterMeshes[Mesh].MaxScale, Hash01(X, Z, 256)) * (Battle == 3 ? 1.35 : 1.);
					Instances[Mesh].Emplace(FRotator(0., Hash01(X, Z, 257) * 360., 0.), Foot, FVector(Size));
				}
			}
		}

		/** 폐허의 전투 구역에서 기둥과 벽, 바위의 밑동에 무너진 돌조각을 쌓는다. 지나갈 수 있는 칸에 발목 높이로만 둔다. 채석장(3), 용광로(9), 상좌궁(10)만이다. 눈과 모래, 밝은 돌길에서는 잔돌이 검은 얼룩으로 보인다. */
		void Ruins(TArray<TArray<FTransform>>& Instances, const FMmoFieldLayout& Layout, const AMmoTerrain& Terrain)
		{
			constexpr int32 Pebble = 13, Rock = 17;
			for (int32 Z = Layout.Min; Z < Layout.Min + Layout.Size; ++Z)
			{
				for (int32 X = Layout.Min; X < Layout.Min + Layout.Size; ++X)
				{
					const int32 Battle = Layout.BattleAt(X, Z);
					if ((Battle != 3 && Battle != 9 && Battle != 10) || !Layout.IsOpen(X, Z))
					{
						continue;
					}
					FVector2D Wall = FVector2D::ZeroVector;
					for (int32 K = 0; K < 9; ++K)
					{
						const int32 DX = K % 3 - 1, DZ = K / 3 - 1;
						Wall += Layout.IsOpen(X + DX, Z + DZ) || Layout.BattleAt(X + DX, Z + DZ) != Battle ? FVector2D::ZeroVector : FVector2D(DX, DZ);
					}
					// 밑동마다 고르게 두르면 화단처럼 보이므로 몇 미터 크기의 무더기로 끊는다.
					if (Wall.IsNearlyZero() || Hash01(X, Z, 701) > .85 * SmoothStep(.38, .58, Fbm(X, Z, 6., 702)))
					{
						continue;
					}
					Wall.Normalize();
					const int32 Count = 3 + static_cast<int32>(4. * Hash01(X, Z, 703));
					for (int32 I = 0; I < Count; ++I)
					{
						const uint32 Salt = 710 + I * 6;
						const bool bRock = I == 0;
						const double Near = bRock ? .40 : .45 - .75 * Hash01(X, Z, Salt), Side = (bRock ? .3 : .95) * (Hash01(X, Z, Salt + 1) - .5);
						const double PX = X + .5 + Wall.X * Near - Wall.Y * Side, PZ = Z + .5 + Wall.Y * Near + Wall.X * Side;
						const int32 Mesh = bRock ? Rock : Pebble;
						const double Size = bRock ? .20 + .22 * Hash01(X, Z, Salt + 2) : .55 + .75 * FMath::Square(Hash01(X, Z, Salt + 2));
						const FRotator Turn(24. * (Hash01(X, Z, Salt + 3) - .5), 360. * Hash01(X, Z, Salt + 4), 24. * (Hash01(X, Z, Salt + 5) - .5));
						Instances[Mesh].Emplace(Turn, FVector(PZ * 100., PX * 100., FMath::Max(Terrain.HeightAt(PZ * 100., PX * 100.), 1.) - (bRock ? 9. : 1.)), FVector(Size));
					}
				}
			}
		}

		/** 풀과 덤불의 액터를 다시 만든다. 메시마다 인스턴스 메시 하나이고 충돌이 없다. 땅의 높이에 놓는다(106). */
		bool Scatter(UWorld& World, const FGround& Ground, const FMmoFieldLayout& Layout, const AMmoTerrain& Terrain)
		{
			TArray<TArray<FTransform>> Instances;
			Instances.SetNum(UE_ARRAY_COUNT(ScatterMeshes));
			for (int32 Z = Layout.Min; Z < Layout.Min + Layout.Size; ++Z)
			{
				for (int32 X = Layout.Min; X < Layout.Min + Layout.Size; ++X)
				{
					if (!Layout.IsOpen(X, Z) || Layout.BattleAt(X, Z) > 2)
					{
						continue;
					}
					const double PX = X + 0.15 + 0.7 * Hash01(X, Z, 73);
					const double PZ = Z + 0.15 + 0.7 * Hash01(X, Z, 74);
					const FWeights Weights = Ground.At(PX, PZ);
					const int32 Zone = Layout.KindAt(X, Z);
					const FScatterMix& Mix = MixOf(Zone);
					// 뭉치게: 노이즈가 낮은 곳은 드물고 높은 곳은 빽빽하다. 길과 흙에는 덜, 돌길에는 놓지 않는다.
					// 숲의 하층과 마을 길의 바깥쪽에만 낮은 식생을 더한다. 이동을 막는 물체와 NPC 자리는 비운다.
					const double Verge = Zone == Town ? 0.32 * SmoothStep(0.02, 0.35, Weights.Cobble) : 0.19 * Weights.Forest;
					const double Chance = (Mix.Density + Verge) * (0.2 + 1.8 * SmoothStep(0.3, 0.8, Fbm(X, Z, 13.0, 61))) * (1.0 - Weights.Dirt * 0.85) * (1.0 - Weights.Cobble);
					if (Weights.Cobble > .25 || Weights.Dirt > .86 || Hash01(X, Z, 71) >= Chance)
					{
						continue;
					}
					bool bNearNpc = false;
					for (const FIntPoint& Npc : Layout.Npcs)
					{
						bNearNpc |= FMath::Abs(Npc.X - X) <= 2 && FMath::Abs(Npc.Y - Z) <= 2;
					}
					const int32 Mesh = Pick(Mix, Hash01(X, Z, 72));
					bool bRoom = !bNearNpc;
					for (int32 DZ = -1; bRoom && ScatterMeshes[Mesh].bWide && DZ <= 1; ++DZ)
					{
						for (int32 DX = -1; DX <= 1; ++DX)
						{
							bRoom &= Layout.IsOpen(X + DX, Z + DZ);
							if (bRoom)
							{
								const FWeights Nearby = Ground.At(PX + DX, PZ + DZ);
								bRoom = Nearby.Cobble < .25 && Nearby.Dirt < .55;
							}
						}
					}
					if (!bRoom)
					{
						continue;
					}
					// 마을 길가의 초화는 발목 높이로 낮춰 이동 중에도 발밑이 보이게 한다.
					const double Scale = FMath::Lerp(ScatterMeshes[Mesh].MinScale, ScatterMeshes[Mesh].MaxScale, Hash01(X, Z, 75)) * (Zone == Town ? 0.79 : 1.0);
					// 패킷의 z(앞)가 Unreal의 X, x(오른쪽)가 Y다(MmoCoordinates).
					const FVector GroundPoint(PZ * 100., PX * 100., Terrain.HeightAt(PZ * 100., PX * 100.));
					const FQuat Tilt = FQuat::FindBetweenNormals(FVector::UpVector, Terrain.NormalAt(GroundPoint.X, GroundPoint.Y));
					const FQuat Yaw(FVector::UpVector, Hash01(X, Z, 76) * 2. * UE_PI);
					Instances[Mesh].Emplace(Tilt * Yaw, GroundPoint - FVector(0., 0., 3.), FVector(Scale));

					// 풀이 긴 곳에만 낮은 잔풀과 잔돌을 작은 군락으로 묶는다. 포장과 NPC 주변은 계속 비워 둔다.
					if ((Zone == Hunting || Zone == Gathering || Zone == Town) && Weights.Dirt < .48 && Mesh != 13 && Hash01(X, Z, 83) < .53)
					{
						const int32 Count = Zone == Town ? 2 : 3;
						for (int32 I = 0; I < Count; ++I)
						{
							const uint32 Salt = 101 + I * 4;
							const double Angle = Hash01(X, Z, Salt) * 2. * UE_PI;
							const double Reach = .37 + .66 * Hash01(X, Z, Salt + 1);
							const double SX = PX + FMath::Cos(Angle) * Reach;
							const double SZ = PZ + FMath::Sin(Angle) * Reach;
							if (!Layout.IsOpen(FMath::FloorToInt(SX), FMath::FloorToInt(SZ)))
							{
								continue;
							}
							const FWeights Spot = Ground.At(SX, SZ);
							if (Spot.Cobble > .22 || Spot.Dirt > .67)
							{
								continue;
							}
							const int32 Detail = I == 0 ? 16 : Hash01(X, Z, Salt + 2) < .33 ? 13 : FirstTurf + 6;
							const double Size = .46 + .51 * Hash01(X, Z, Salt + 3);
							const FVector Bottom(SZ * 100., SX * 100., Terrain.HeightAt(SZ * 100., SX * 100.) - 1.5);
							Instances[Detail].Emplace(FRotator(0., FMath::RadiansToDegrees(Angle), 0.), Bottom, FVector(Size));
						}
					}
				}
			}

			Carpet(Instances, Ground, Layout, Terrain);
			Outcrops(Instances, Ground, Layout, Terrain);
			Thickets(Instances, Ground, Layout, Terrain);
			Yards(Instances, Ground, Layout, Terrain);
			Drifts(Instances, Layout, Terrain);
			Ruins(Instances, Layout, Terrain);
			Litter(Instances, Layout, Terrain);
			// 원형 석재가 무너져 나온 낮은 조각들. 안쪽과 네 방향의 진입로는 비워 둔다.
			for (const auto& Zone : Layout.Zones)
			{
				if (Zone.Kind != Boss)
				{
					continue;
				}
				const FVector2D Center = Middle(Zone.Rect);
				for (int32 I = 0; I < 16; ++I)
				{
					const double Angle = (I + .5) * UE_DOUBLE_PI / 8.;
					for (int32 J = 0; J < 7; ++J)
					{
						const double A = Angle + (Hash01(I, J, 121) - .5) * .26;
						const double Radius = 7.9 + Hash01(I, J, 122) * 1.65;
						const FVector2D Point = Center + Radius * FVector2D(FMath::Cos(A), FMath::Sin(A));
						if (!Layout.IsOpen(FMath::FloorToInt(Point.X), FMath::FloorToInt(Point.Y)))
						{
							continue;
						}
						const double WX = Point.Y * 100., WY = Point.X * 100.;
						const double Size = .29 + .54 * Hash01(I, J, 123);
						const FVector Foot(WX, WY, Terrain.HeightAt(WX, WY) - 4.);
						const FRotator Rotation(0., 360. * Hash01(I, J, 124), 0.);
						if (J < 3)
						{
							Instances[SmallRock].Emplace(Rotation, Foot, FVector(Size, Size * .82, Size * .45));
						}
						else
						{
							Instances[13].Emplace(Rotation, Foot, FVector(Size * 1.7));
						}
					}
				}
			}
			// 눈밭의 가장자리에는 눈을 맞지 않은 초록 식물이 서지 않는다. 풀 조각과 돌, 마른 가지는 남긴다.
			for (const auto& Zone : Layout.Zones)
			{
				if (Zone.Battle != 7)
				{
					continue;
				}
				for (const int32 Index : { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 15, 16 })
				{
					Instances[Index].RemoveAll([&](const FTransform& Plant)
					{
						const FVector Foot = Plant.GetLocation() * .01;
						const FVector2D Out(FMath::Max3(Zone.Rect.Min.X - Foot.Y, Foot.Y - Zone.Rect.Max.X, 0.), FMath::Max3(Zone.Rect.Min.Y - Foot.X, Foot.X - Zone.Rect.Max.Y, 0.));
						return Out.Size() < 7.;
					});
				}
			}
			for (TActorIterator<AActor> It(&World); It; ++It)
			{
				if (It->Tags.Contains(FoliageTag))
				{
					World.EditorDestroyActor(*It, true);
				}
			}
			AActor* Foliage = World.SpawnActor<AActor>();
			USceneComponent* Root = NewObject<USceneComponent>(Foliage, TEXT("Root"));
			Root->SetMobility(EComponentMobility::Static);
			Foliage->SetRootComponent(Root);
			Foliage->AddInstanceComponent(Root);
			Root->RegisterComponent();
			Foliage->Tags.Add(FoliageTag);
			Foliage->SetActorLabel(TEXT("Foliage"));
			Foliage->SetFolderPath(TEXT("Map"));

			int32 Total = 0;
			for (int32 Index = 0; Index < UE_ARRAY_COUNT(ScatterMeshes); ++Index)
			{
				if (Instances[Index].IsEmpty())
				{
					continue;
				}
				const FString Name = ScatterMeshes[Index].Name;
				const FString Leaf = FPaths::GetCleanFilename(Name);
				UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Environment/%s.%s"), *Name, *Leaf));
				if (!Mesh)
				{
					UE_LOG(LogMmoMapDecoration, Error, TEXT("/Game/Environment/%s is missing. Run Scripts/import_props.py first."), *Name);
					return false;
				}
				UHierarchicalInstancedStaticMeshComponent* Component = NewObject<UHierarchicalInstancedStaticMeshComponent>(Foliage, *FString::Printf(TEXT("Foliage_%s"), *Leaf));
				Component->SetStaticMesh(Mesh);
				Component->SetMobility(EComponentMobility::Static);
				Component->SetupAttachment(Root);
				Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Component->SetCastShadow(ScatterMeshes[Index].bShadow);
				Component->SetCullDistances(ScatterMeshes[Index].Cull * 0.8f, ScatterMeshes[Index].Cull);
				Foliage->AddInstanceComponent(Component);
				Component->RegisterComponent();
				Component->AddInstances(Instances[Index], false, true);
				Total += Instances[Index].Num();
				UE_LOG(LogMmoMapDecoration, Display, TEXT("Foliage %s: %d"), *Leaf, Instances[Index].Num());
			}
			UE_LOG(LogMmoMapDecoration, Display, TEXT("Scattered %d foliage instances."), Total);
			return true;
		}

		struct FVariantSet
		{
			const TCHAR* Key;
			/** 그 구역의 종류에서만 쓴다. -1이면 나머지 모든 곳. */
			int32 ZoneKind;
			TArray<const TCHAR*> Meshes;
			/** 집과 종탑은 외형만 고른다. 출입구 방향과 점유 칸은 고정한다. */
			bool bJitter = true;
		};

		const TArray<FVariantSet>& VariantSets()
		{
			static const TArray<FVariantSet> Sets = {
				{ TEXT("house_small"), -1, { TEXT("Tripo/SM_TownCottage"), TEXT("Tripo/SM_TownLodge") }, false },
				{ TEXT("house_large"), -1, { TEXT("Tripo/SM_TownManor"), TEXT("Tripo/SM_TownHall") }, false },
				{ TEXT("bell_tower"), -1, { TEXT("Tripo/SM_TownBelfry") }, false },
				{ TEXT("tree"), Boss, { TEXT("tree_dead_1"), TEXT("tree_dead_2"), TEXT("tree_dead_3") } },
				{ TEXT("tree"), -1, { TEXT("tree"), TEXT("tree_2"), TEXT("tree_3"), TEXT("tree_4"), TEXT("tree_5"), TEXT("tree_pine_1"), TEXT("tree_pine_2"),
					TEXT("tree_pine_3"), TEXT("tree_birch_1"), TEXT("tree_birch_2") } },
				{ TEXT("rock"), -1, { TEXT("rock"), TEXT("rock_2"), TEXT("rock_3"), TEXT("rock_4"), TEXT("rock_5") } },
				{ TEXT("rock_large"), -1, { TEXT("rock_large"), TEXT("Tripo/SM_FieldCrag"), TEXT("rock_large_3"), TEXT("Tripo/SM_FieldCrag") } },
				{ TEXT("hay"), -1, { TEXT("hay") } },
				{ TEXT("mountain"), -1, { TEXT("mountain"), TEXT("mountain_2"), TEXT("mountain_3") } },
				{ TEXT("grass"), -1, { TEXT("grass"), TEXT("grass_2"), TEXT("grass_3") } },
				// 마을의 고정 꽃은 포장 위에 놓일 수 있으므로 돌 화분을 쓴다.
				{ TEXT("flower"), Town, { TEXT("flower_planter") } },
				{ TEXT("flower"), -1, { TEXT("flower"), TEXT("flower_2") } },
			};
			return Sets;
		}
	}

	bool RefreshZoneSoil(const FMmoFieldLayout& Layout)
	{
		UTexture2D* Texture = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Environment/T_GroundOcclusion.T_GroundOcclusion"));
		TArray64<uint8> Pixels;
		if (!Texture || Texture->Source.GetFormat() != TSF_BGRA8 || Texture->Source.GetSizeX() != OcclusionSize ||
			Texture->Source.GetSizeY() != OcclusionSize || !Texture->Source.GetMipData(Pixels, 0))
		{
			UE_LOG(LogMmoMapDecoration, Error, TEXT("Rebuild the terrain before refreshing zone soil."));
			return false;
		}
		ZoneSoil(Layout, Pixels);
		return SaveOcclusion(Pixels) != nullptr;
	}

	bool RefreshFieldContacts(UWorld& World, const FMmoFieldLayout& Layout)
	{
		TActorIterator<AMmoTerrain> Terrain(&World);
		// 가림에는 길의 수레바퀴 자국만 필요하다. 수목 밀도는 이 채널에 영향을 주지 않는다.
		const FGround Ground(World, Layout, {});
		return Terrain && Ground.HasClearApproaches() && BakeGroundOcclusion(World, Layout, **Terrain, Ground);
	}

	bool RefreshTownContacts(UWorld& World, const FMmoFieldLayout& Layout)
	{
		UTexture2D* Texture = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Environment/T_GroundOcclusion.T_GroundOcclusion"));
		TArray64<uint8> Pixels;
		const auto* Zone = Layout.Zones.FindByPredicate([](const FMmoFieldLayout::FZone& Area) { return Area.Kind == Town; });
		TActorIterator<AMmoTerrain> Terrain(&World);
		if (!Terrain || !Texture || !Zone || Texture->Source.GetFormat() != TSF_BGRA8 ||
			Texture->Source.GetSizeX() != OcclusionSize || Texture->Source.GetSizeY() != OcclusionSize || !Texture->Source.GetMipData(Pixels, 0))
		{
			UE_LOG(LogMmoMapDecoration, Error, TEXT("Rebuild the terrain before refreshing contacts."));
			return false;
		}
		return TownOcclusion(World, **Terrain, Middle(Zone->Rect), Pixels) && SaveOcclusion(Pixels);
	}

	uint32 Hash(int32 X, int32 Z, uint32 Salt)
	{
		uint32 Value = static_cast<uint32>(X) * 0x8DA6B343u ^ static_cast<uint32>(Z) * 0xD8163841u ^ Salt * 0xCB1AB31Fu;
		Value ^= Value >> 13;
		Value *= 0x5BD1E995u;
		Value ^= Value >> 15;
		return Value;
	}

	bool Jitters(const FString& MeshKey)
	{
		return VariantSets().ContainsByPredicate([&MeshKey](const FVariantSet& Set) { return Set.bJitter && MeshKey == Set.Key; });
	}

	UStaticMesh* VariantOf(const FString& MeshKey, int32 ZoneKind, uint32 Value)
	{
		const FVariantSet* Found = nullptr;
		for (const FVariantSet& Set : VariantSets())
		{
			if (MeshKey == Set.Key && (Set.ZoneKind == ZoneKind || (Set.ZoneKind == -1 && !Found)))
			{
				Found = &Set;
			}
		}
		const FString Name = MeshKey == TEXT("well") ? TEXT("Tripo/SM_FieldWell")
			: Found ? FString(Found->Meshes[Value % Found->Meshes.Num()]) : MeshKey;
		UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Environment/%s.%s"), *Name, *FPaths::GetCleanFilename(Name)), nullptr, LOAD_NoWarn | LOAD_Quiet);
		// 변형을 아직 가져오지 않았으면 키의 메시로.
		return Mesh || Name == MeshKey ? Mesh : LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Environment/%s.%s"), *MeshKey, *MeshKey), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	// 땅의 격자: 필드 둘레의 폭(m), 점 사이(m), 한 변의 조각 수. 조각 하나는 60 m라 카메라에 한두 개만 걸린다.
	constexpr int32 Margin = 90;
	constexpr int32 Spacing = 3;
	constexpr int32 ChunksPerSide = 13;

	/** 땅을 한 변 ChunksPerSide개의 조각으로 나눠 메시를 붙인다(카메라가 보는 조각만 그림). 충돌은 삼각형 그대로이고 카메라는 막지 않는다. */
	bool AddChunks(AMmoTerrain& Terrain, int32 ExtMin, int32 Count, TConstArrayView<float> Heights)
	{
		TArray<UStaticMeshComponent*> Old;
		Terrain.GetComponents(Old);
		for (UStaticMeshComponent* Chunk : Old)
		{
			Terrain.RemoveInstanceComponent(Chunk);
			Chunk->DestroyComponent();
		}
		const int32 Quads = Count - 1;
		const int32 PerChunk = FMath::DivideAndRoundUp(Quads, ChunksPerSide);
		// 해(35도)보다 완만한 땅은 어디에도 그림자를 드리우지 못한다. 절벽 위의 평지가 빠지지 않게 이웃 조각까지 본다.
		const auto Casts = [&](int32 CI, int32 CJ)
		{
			const double Steep = Spacing * 100. * FMath::Tan(FMath::DegreesToRadians(30.));
			for (int32 I = FMath::Max(0, (CI - 1) * PerChunk); I < FMath::Min(Quads, (CI + 2) * PerChunk); ++I)
			{
				for (int32 J = FMath::Max(0, (CJ - 1) * PerChunk); J < FMath::Min(Quads, (CJ + 2) * PerChunk); ++J)
				{
					const float Here = Heights[I * Count + J];
					if (FMath::Abs(Heights[(I + 1) * Count + J] - Here) > Steep || FMath::Abs(Heights[I * Count + J + 1] - Here) > Steep)
					{
						return true;
					}
				}
			}
			return false;
		};
		for (int32 CI = 0; CI < ChunksPerSide; ++CI)
		{
			for (int32 CJ = 0; CJ < ChunksPerSide; ++CJ)
			{
				const int32 I0 = CI * PerChunk;
				const int32 J0 = CJ * PerChunk;
				const int32 I1 = FMath::Min(I0 + PerChunk, Quads);
				const int32 J1 = FMath::Min(J0 + PerChunk, Quads);
				const int32 Width = J1 - J0 + 1;
				TArray<FVector3f> Positions;
				TArray<FVector2f> UVs;
				TArray<FVector3f> Normals;
				TArray<int32> Triangles;
				for (int32 I = I0; I <= I1; ++I)
				{
					for (int32 J = J0; J <= J1; ++J)
					{
						const float WX = (ExtMin + I * Spacing) * 100.0f;
						const float WY = (ExtMin + J * Spacing) * 100.0f;
						Positions.Add(FVector3f(WX, WY, Heights[I * Count + J]));
						UVs.Add(FVector2f(WY / 100.0f, WX / 100.0f));
						// 조각을 나누기 전의 높이 격자로 양쪽의 경사를 함께 읽는다.
						Normals.Add(FVector3f(Terrain.NormalAt(WX, WY)));
					}
				}
				for (int32 I = 0; I < I1 - I0; ++I)
				{
					for (int32 J = 0; J < J1 - J0; ++J)
					{
						const int32 V00 = I * Width + J;
						const int32 V10 = V00 + Width;
						const int32 V01 = V00 + 1;
						const int32 V11 = V10 + 1;
						// 대각선은 (I, J)–(I+1, J+1)(AMmoTerrain::HeightAt과 같음). 위에서 볼 때 앞면이 되는 차례.
						Triangles.Append({ V00, V11, V10, V00, V01, V11 });
					}
				}
				const FString Name = FString::Printf(TEXT("/Game/Environment/Terrain/SM_Terrain_%d_%d"), CI, CJ);
				UStaticMesh* Mesh = MmoMeshBuilder::Create(Name, Positions, UVs, Triangles, nullptr, true, Normals);
				if (!Mesh)
				{
					return false;
				}
				UStaticMeshComponent* Component = NewObject<UStaticMeshComponent>(&Terrain, *FString::Printf(TEXT("Chunk_%d_%d"), CI, CJ));
				Component->SetStaticMesh(Mesh);
				Component->SetMobility(EComponentMobility::Static);
				Component->SetupAttachment(Terrain.GetRootComponent());
				Component->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
				Component->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
				Component->SetCastShadow(Casts(CI, CJ));
				Terrain.AddInstanceComponent(Component);
				Component->RegisterComponent();
			}
		}
		return true;
	}

	/**
	 * 조각마다 땅의 재질을 입힌다. 텍스처에 자취가 없는 층(광장, 돌길, 그을린 땅, 전투 구역의 둘레)을 스위치로 끈 자식(Terrain/MI_Ground_<번호>)을
	 * 골라 셰이더에서 그 계산을 뺀다. 꺼진 층은 그 조각에서 어차피 0이라 그림은 같다.
	 */
	bool DressTerrain(AMmoTerrain& Terrain, UMaterialInstanceConstant& Ground, const FMmoFieldLayout& Layout)
	{
		const auto Pixels = [&Ground](const TCHAR* Name, TArray64<uint8>& Out)
		{
			UTexture* Texture = nullptr;
			auto* Map = Ground.GetTextureParameterValue(FMaterialParameterInfo(Name), Texture) ? Cast<UTexture2D>(Texture) : nullptr;
			return Map && Map->Source.GetFormat() == TSF_BGRA8 && Map->Source.GetMipData(Out, 0) ? static_cast<int32>(Map->Source.GetSizeX()) : 0;
		};
		TArray64<uint8> Mask, Occlusion;
		const int32 MaskSize = Pixels(TEXT("GroundMask"), Mask);
		const int32 OcclusionWidth = Pixels(TEXT("GroundOcclusion"), Occlusion);
		FLinearColor Plaza, Arena;
		if (!MaskSize || !OcclusionWidth || !Ground.GetVectorParameterValue(FMaterialParameterInfo(TEXT("PlazaCenter")), Plaza) ||
			!Ground.GetVectorParameterValue(FMaterialParameterInfo(TEXT("ArenaCenter")), Arena))
		{
			UE_LOG(LogMmoMapDecoration, Error, TEXT("MI_Ground has no layer textures. Run MmoBuildMap first."));
			return false;
		}
		const auto Any = [&Layout](const TArray64<uint8>& Texels, int32 Size, int32 Channel, const FBox2D& Area)
		{
			// 이어 읽기와 밉이 이웃 칸을 섞으므로 네 칸 더 본다. 필드 밖은 가장자리의 값이 이어진다.
			const auto Cell = [&](double Meters, int32 Pad) { return FMath::Clamp(FMath::FloorToInt32((Meters - Layout.Min) / Layout.Size * Size) + Pad, 0, Size - 1); };
			for (int64 Row = Cell(Area.Min.X, -4); Row <= Cell(Area.Max.X, 4); ++Row)
			{
				for (int64 Column = Cell(Area.Min.Y, -4); Column <= Cell(Area.Max.Y, 4); ++Column)
				{
					if (Texels[(Row * Size + Column) * 4 + Channel])
					{
						return true;
					}
				}
			}
			return false;
		};
		static const TCHAR* Layers[] = { TEXT("HasTown"), TEXT("HasCobble"), TEXT("HasScorch"), TEXT("HasVerge") };
		TMap<int32, UMaterialInterface*> Made;
		TMap<int32, int32> Used;
		TArray<UStaticMeshComponent*> Chunks;
		Terrain.GetComponents(Chunks);
		for (UStaticMeshComponent* Chunk : Chunks)
		{
			const FBox Box = Chunk->Bounds.GetBox();
			const FBox2D Area(FVector2D(Box.Min) * .01, FVector2D(Box.Max) * .01);
			// M_Ground의 광장 접점은 가운데에서 39 m, 보스의 석환은 9.1 m까지다.
			const auto Near = [&Area](const FLinearColor& Center, double Reach) { return Area.ExpandBy(Reach).IsInside(FVector2D(Center.R, Center.G)); };
			const bool Has[] = { Near(Plaza, 39.), Any(Mask, MaskSize, 1, Area) || Near(Plaza, 39.), Any(Mask, MaskSize, 0, Area) || Near(Arena, 9.1), Any(Occlusion, OcclusionWidth, 0, Area) };
			const int32 Key = Has[0] | Has[1] << 1 | Has[2] << 2 | Has[3] << 3;
			UMaterialInterface*& Material = Made.FindOrAdd(Key);
			if (!Material)
			{
				FString Filename;
				auto* Instance = GroundAsset<UMaterialInstanceConstant>(*FString::Printf(TEXT("Terrain/MI_Ground_%d"), Key), Filename);
				if (!Instance)
				{
					UE_LOG(LogMmoMapDecoration, Error, TEXT("Could not load %s."), *Filename);
					return false;
				}
				Instance->SetParentEditorOnly(&Ground);
				for (int32 Layer = 0; Layer < UE_ARRAY_COUNT(Layers); ++Layer)
				{
					Instance->SetStaticSwitchParameterValueEditorOnly(FMaterialParameterInfo(Layers[Layer]), Has[Layer]);
				}
				Instance->UpdateStaticPermutation();
				Instance->PostEditChange();
				if (!Save(Instance, Filename))
				{
					return false;
				}
				Material = Instance;
			}
			Chunk->SetMaterial(0, Material);
			++Used.FindOrAdd(Key);
		}
		for (const auto& [Key, Count] : Used)
		{
			UE_LOG(LogMmoMapDecoration, Display, TEXT("Ground layers %d%d%d%d (town, cobble, scorch, verge): %d chunks."), Key & 1, Key >> 1 & 1, Key >> 2 & 1, Key >> 3 & 1, Count);
		}
		return true;
	}

	bool RefreshTerrain(UWorld& World, const FMmoFieldLayout& Layout)
	{
		TActorIterator<AMmoTerrain> Terrain(&World);
		UStaticMeshComponent* First = Terrain ? Terrain->FindComponentByClass<UStaticMeshComponent>() : nullptr;
		if (!First)
		{
			UE_LOG(LogMmoMapDecoration, Error, TEXT("The Field level has no terrain."));
			return false;
		}
		auto* Ground = LoadObject<UMaterialInstanceConstant>(nullptr, TEXT("/Game/Environment/MI_Ground.MI_Ground"));
		const int32 ExtMin = Layout.Min - Margin;
		const int32 Count = (Layout.Size + Margin * 2) / Spacing + 1;
		TArray<float> Heights;
		for (int32 I = 0; I < Count; ++I)
		{
			for (int32 J = 0; J < Count; ++J)
			{
				Heights.Add(Terrain->HeightAt((ExtMin + I * Spacing) * 100., (ExtMin + J * Spacing) * 100.));
			}
		}
		if (!Ground || !AddChunks(**Terrain, ExtMin, Count, Heights) || !DressTerrain(**Terrain, *Ground, Layout))
		{
			return false;
		}
		TArray<UStaticMeshComponent*> Chunks;
		Terrain->GetComponents(Chunks);
		int32 Casting = 0;
		for (UStaticMeshComponent* Chunk : Chunks)
		{
			Casting += Chunk->CastShadow;
		}
		UE_LOG(LogMmoMapDecoration, Display, TEXT("Cut the terrain into %d chunks, %d of them cast shadows."), Chunks.Num(), Casting);
		return FEditorFileUtils::SaveLevel(Terrain->GetLevel());
	}

	AMmoTerrain* BuildTerrain(UWorld& World, const FMmoFieldLayout& Layout, const TArray<bool>& Natural)
	{
		const int32 N = Layout.Size + Margin * 2;
		const int32 ExtMin = Layout.Min - Margin;
		const auto Inside = [&](int32 Column, int32 Row)
		{
			return Column >= Margin && Row >= Margin && Column < Margin + Layout.Size && Row < Margin + Layout.Size;
		};

		// 낮은 땅: 필드 안에서 걸을 수 있거나 사람이 지은 것(집, 울타리, 소품)이 놓인 칸. 나머지(자연의 막는 것, 필드 밖)는 낮은 땅에서의
		// 거리(m)만큼 솟는다(두 번 훑는 근사 거리: 곧게 1, 비스듬히 √2).
		TArray<double> Distance;
		Distance.SetNumUninitialized(N * N);
		for (int32 Row = 0; Row < N; ++Row)
		{
			for (int32 Column = 0; Column < N; ++Column)
			{
				const int32 X = ExtMin + Column;
				const int32 Z = ExtMin + Row;
				const bool bLow = Inside(Column, Row) && (Layout.IsOpen(X, Z) || !Natural[(Row - Margin) * Layout.Size + Column - Margin]);
				Distance[Row * N + Column] = bLow ? 0.0 : 1.0e9;
			}
		}
		const auto Relax = [&](int32 Column, int32 Row, int32 DX, int32 DZ, double Step)
		{
			const int32 C = Column + DX;
			const int32 R = Row + DZ;
			if (C >= 0 && R >= 0 && C < N && R < N)
			{
				Distance[Row * N + Column] = FMath::Min(Distance[Row * N + Column], Distance[R * N + C] + Step);
			}
		};
		for (int32 Row = 0; Row < N; ++Row)
		{
			for (int32 Column = 0; Column < N; ++Column)
			{
				Relax(Column, Row, -1, 0, 1.0);
				Relax(Column, Row, 0, -1, 1.0);
				Relax(Column, Row, -1, -1, UE_SQRT_2);
				Relax(Column, Row, 1, -1, UE_SQRT_2);
			}
		}
		for (int32 Row = N - 1; Row >= 0; --Row)
		{
			for (int32 Column = N - 1; Column >= 0; --Column)
			{
				Relax(Column, Row, 1, 0, 1.0);
				Relax(Column, Row, 0, 1, 1.0);
				Relax(Column, Row, 1, 1, UE_SQRT_2);
				Relax(Column, Row, -1, 1, UE_SQRT_2);
			}
		}

		// 칸마다: 오르내림의 높이(구역의 종류. 마을은 마을의 사각형에서 15 m 밖까지 평평)와 솟음(m).
		FIntRect TownRect;
		for (const FMmoFieldLayout::FZone& Zone : Layout.Zones)
		{
			if (Zone.Kind == Town)
			{
				TownRect = Zone.Rect;
			}
		}
		TArray<double> Amplitude;
		TArray<double> Raise;
		Amplitude.SetNumUninitialized(N * N);
		Raise.SetNumUninitialized(N * N);
		ParallelFor(N, [&](int32 Row)
		{
			for (int32 Column = 0; Column < N; ++Column)
			{
				const int32 X = ExtMin + Column;
				const int32 Z = ExtMin + Row;
				const int32 Kind = Layout.KindAt(X, Z);
				Amplitude[Row * N + Column] = Kind == Gathering ? 2.4 : Kind == Boss ? 1.6 : 3.2;
				const double D = Distance[Row * N + Column];
				const double Outside = FMath::Max(FMath::Max(Layout.Min - (X + 0.5), (X + 0.5) - (Layout.Min + Layout.Size)),
					FMath::Max(Layout.Min - (Z + 0.5), (Z + 0.5) - (Layout.Min + Layout.Size)));
				const double Fade = 1.0 - SmoothStep(Margin - 35.0, Margin - 5.0, Outside);
				Raise[Row * N + Column] = D <= 1.5 ? 0.0 : 9.0 * (1.0 - FMath::Exp(-(D - 1.5) / 6.0)) * (0.6 + 0.8 * Fbm(X, Z, 30.0, 91)) * Fade;
			}
		});
		Amplitude = Blur(Amplitude, N, 8);
		Raise = Blur(Raise, N, 2);

		const int32 Count = N / Spacing + 1;
		TArray<float> Heights;
		Heights.SetNumUninitialized(Count * Count);
		ParallelFor(Count, [&](int32 I)
		{
			for (int32 J = 0; J < Count; ++J)
			{
				// I가 Unreal의 X(패킷의 z), J가 Y(패킷의 x)다.
				const double Z = ExtMin + I * Spacing;
				const double X = ExtMin + J * Spacing;
				const double Dx = FMath::Max(FMath::Max(TownRect.Min.X - X, X - TownRect.Max.X), 0.0);
				const double Dz = FMath::Max(FMath::Max(TownRect.Min.Y - Z, Z - TownRect.Max.Y), 0.0);
				double Flat = SmoothStep(0.0, 15.0, FMath::Sqrt(Dx * Dx + Dz * Dz));
				// 전투 서브레벨 경계 바깥 한 격자까지 평지로 만들고 외곽을 기존 지형으로 잇는다.
				for (const FMmoFieldLayout::FZone& Zone : Layout.Zones)
				{
					if (Zone.Battle)
					{
						const double Edge = FMath::Max(FMath::Max(Zone.Rect.Min.X - X, X - Zone.Rect.Max.X),
							FMath::Max(Zone.Rect.Min.Y - Z, Z - Zone.Rect.Max.Y));
						Flat = FMath::Min(Flat, SmoothStep(3., 17., Edge));
					}
				}
				const double Rolling = Bilinear(Amplitude, N, X - ExtMin, Z - ExtMin) * Flat * Fbm(X, Z, 36.0, 81);
				Heights[I * Count + J] = static_cast<float>((Rolling + Bilinear(Raise, N, X - ExtMin, Z - ExtMin) * Flat) * 100.0);
			}
		});

		// 걸을 수 있는 칸의 가장 가파른 비탈(캐릭터 이동 컴포넌트는 44°까지 오름. 서버는 높이를 모르므로 클라이언트가 못 오르면 어긋남).
		double Steepest = 0.0;
		for (int32 I = 0; I + 1 < Count; ++I)
		{
			for (int32 J = 0; J + 1 < Count; ++J)
			{
				if (Layout.IsOpen(ExtMin + J * Spacing, ExtMin + I * Spacing))
				{
					const double Rise = FMath::Max(FMath::Abs(Heights[(I + 1) * Count + J] - Heights[I * Count + J]), FMath::Abs(Heights[I * Count + J + 1] - Heights[I * Count + J]));
					Steepest = FMath::Max(Steepest, FMath::RadiansToDegrees(FMath::Atan(Rise / (Spacing * 100.0))));
				}
			}
		}

		for (TActorIterator<AMmoTerrain> It(&World); It; ++It)
		{
			World.EditorDestroyActor(*It, true);
		}
		AMmoTerrain* Terrain = World.SpawnActor<AMmoTerrain>();
		Terrain->SetActorLabel(TEXT("Terrain"));
		Terrain->SetFolderPath(TEXT("Map"));
		Terrain->SetHeights(FVector2D(ExtMin * 100.0, ExtMin * 100.0), Spacing * 100.0f, Count, Count, Heights);

		if (!AddChunks(*Terrain, ExtMin, Count, Heights))
		{
			return nullptr;
		}
		UE_LOG(LogMmoMapDecoration, Display, TEXT("Built the terrain: %d x %d points every %d m, %d chunks, steepest walkable slope %.1f degrees."), Count, Count, Spacing,
			ChunksPerSide * ChunksPerSide, Steepest);
		return Terrain;
	}

	bool RefreshFoliage(UWorld& World, const FMmoFieldLayout& Layout)
	{
		TActorIterator<AMmoTerrain> Terrain(&World);
		if (!Terrain)
		{
			UE_LOG(LogMmoMapDecoration, Error, TEXT("The Field level has no terrain."));
			return false;
		}
		TArray<FTreeSpot> Trees;
		for (TActorIterator<AMmoMapObject> It(&World); It; ++It)
		{
			if (It->Kind().MeshKey == TEXT("tree"))
			{
				Trees.Add({ It->GetActorLocation().Y / 100., It->GetActorLocation().X / 100. });
			}
		}
		// 풀을 심는 자리와 땅에 그리는 길은 같은 비중에서 나오므로 마스크도 함께 굽는다.
		const FGround Ground(World, Layout, Trees);
		return BakeMask(Ground, Layout, **Terrain) && Scatter(World, Ground, Layout, **Terrain) && FEditorFileUtils::SaveLevel(World.PersistentLevel);
	}

	bool Decorate(UWorld& World, const FMmoFieldLayout& Layout, const TArray<FTreeSpot>& Trees, AMmoTerrain& Terrain)
	{
		const FGround Ground(World, Layout, Trees);
		if (!Ground.HasClearApproaches())
		{
			return false;
		}
		UTexture2D* Mask = BakeMask(Ground, Layout, Terrain);
		UTexture2D* Occlusion = BakeGroundOcclusion(World, Layout, Terrain, Ground);
		UMaterialInstanceConstant* Instance = Mask && Occlusion ? GroundInstance(Mask, Occlusion, Layout, Ground) : nullptr;
		if (!Instance)
		{
			return false;
		}
		bool bFloor = false;
		for (TActorIterator<AStaticMeshActor> It(&World); It; ++It)
		{
			if (It->GetActorLabel() == TEXT("Floor"))
			{
				It->GetStaticMeshComponent()->SetMaterial(0, Instance);
				bFloor = true;
			}
		}
		if (!bFloor)
		{
			UE_LOG(LogMmoMapDecoration, Error, TEXT("The Field level has no Floor actor. Run Scripts/create_content.py first."));
			return false;
		}
		if (!DressTerrain(Terrain, *Instance, Layout))
		{
			return false;
		}
		// 서버의 칸과 배치는 유지하고, 포장 위로 튀어나온 통행 가능한 장식 식생만 감춘다.
		for (TActorIterator<AMmoMapObject> It(&World); It; ++It)
		{
			const auto& Kind = It->Kind();
			if (!Kind.bBlocks && (Kind.MeshKey == TEXT("grass") || Kind.MeshKey == TEXT("flower")))
			{
				const FVector Here = It->GetActorLocation();
				const FWeights Local = Ground.At(Here.Y * .01, Here.X * .01);
				It->Mesh().SetVisibility(Local.Cobble < .25 && Local.Dirt < .82);
			}
		}
		PlaceAtmosphere(World, Layout, Terrain);
		return Scatter(World, Ground, Layout, Terrain);
	}
}
