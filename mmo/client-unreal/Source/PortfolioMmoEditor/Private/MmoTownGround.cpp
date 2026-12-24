#include "MmoTownGround.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Async/ParallelFor.h"
#include "Editor.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Materials/MaterialExpressionWorldPosition.h"
#include "Materials/MaterialInstanceConstant.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Misc/PackageName.h"
#include "ShaderCompiler.h"
#include "TextureCompiler.h"
#include "TextureResource.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"

DEFINE_LOG_CATEGORY_STATIC(LogMmoTownGround, Log, All);

namespace MmoTownGround
{
	namespace
	{
		// 60 m에 8192칸이면 1 m에 136칸이다. 카메라를 끝까지 당긴 휴대폰(85%)의 땅이 1 m에 138픽셀쯤이다.
		constexpr int32 Size = 8192;

		template <typename T>
		T* FindOrCreate(const TCHAR* Name)
		{
			const FString Path = FString(TEXT("/Game/Environment/Town/")) + Name;
			if (FPackageName::DoesPackageExist(Path))
			{
				return LoadObject<T>(nullptr, *(Path + TEXT(".") + Name));
			}
			T* Asset = NewObject<T>(CreatePackage(*Path), Name, RF_Public | RF_Standalone);
			FAssetRegistryModule::AssetCreated(Asset);
			return Asset;
		}

		bool Save(UObject& Asset)
		{
			UPackage* Package = Asset.GetOutermost();
			FSavePackageArgs Args;
			Args.TopLevelFlags = RF_Public | RF_Standalone;
			return UPackage::SavePackage(Package, &Asset, *FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetAssetPackageExtension()), Args);
		}

		UMaterialExpressionCustom* Custom(UMaterial& Material, const TCHAR* Code, ECustomMaterialOutputType Type,
			TConstArrayView<TTuple<const TCHAR*, UMaterialExpression*, int32>> Sources)
		{
			auto* Node = NewObject<UMaterialExpressionCustom>(&Material);
			Node->Code = Code;
			Node->OutputType = Type;
			Node->Inputs.Empty();
			for (const auto& [Name, Source, Output] : Sources)
			{
				FCustomInput& Input = Node->Inputs.AddDefaulted_GetRef();
				Input.InputName = Name;
				Input.Input.Connect(Output, Source);
			}
			Material.GetExpressionCollection().AddExpression(Node);
			return Node;
		}

		/** M_Ground의 사본. 월드 자리 대신 그림의 자리를 읽고, 재질의 값을 BakePass마다 세 채널씩 빛으로 내보낸다. */
		UMaterial* BakeMaterial(UMaterial& Ground)
		{
			UMaterial* Copy = DuplicateObject(&Ground, GetTransientPackage(), TEXT("M_TownGroundBake"));
			const FExpressionInput* Pigment = Copy->GetExpressionInputForProperty(MP_BaseColor);
			UMaterialExpression* Surface = Pigment ? Pigment->Expression : nullptr;
			const FExpressionInput* Metal = Copy->GetExpressionInputForProperty(MP_Metallic);
			if (!Surface || !Metal || Metal->Expression != Surface)
			{
				UE_LOG(LogMmoTownGround, Error, TEXT("M_Ground no longer computes its color and metal in one node."));
				return nullptr;
			}
			auto* Corner = NewObject<UMaterialExpressionVectorParameter>(Copy);
			Corner->ParameterName = TEXT("BakeRect");
			auto* Pass = NewObject<UMaterialExpressionScalarParameter>(Copy);
			Pass->ParameterName = TEXT("BakePass");
			auto* Coordinate = NewObject<UMaterialExpressionTextureCoordinate>(Copy);
			for (UMaterialExpression* Node : { static_cast<UMaterialExpression*>(Corner), static_cast<UMaterialExpression*>(Pass), static_cast<UMaterialExpression*>(Coordinate) })
			{
				Copy->GetExpressionCollection().AddExpression(Node);
			}
			// 그림의 가로가 월드 Y, 세로가 월드 X다(땅의 메시와 같음).
			UMaterialExpression* Position = Custom(*Copy, TEXT("return float3(Rect.xy + UV.yx * Rect.z, 0.);"), CMOT_Float3,
				{ { TEXT("UV"), Coordinate, 0 }, { TEXT("Rect"), Corner, 0 } });
			int32 Moved = 0;
			for (UMaterialExpression* Node : TArray<UMaterialExpression*>(Copy->GetExpressions()))
			{
				auto* Code = Cast<UMaterialExpressionCustom>(Node);
				if (!Code || Code == Position)
				{
					continue;
				}
				// 휴대폰이 그리던 그림을 굽는다. PC에만 있는 겹은 뺀다.
				Code->Code.ReplaceInline(TEXT("#if FEATURE_LEVEL > FEATURE_LEVEL_ES3_1"), TEXT("#if 0"));
				for (FCustomInput& Input : Code->Inputs)
				{
					if (Cast<UMaterialExpressionWorldPosition>(Input.Input.Expression))
					{
						Input.Input.Connect(0, Position);
						++Moved;
					}
				}
			}
			if (Moved == 0)
			{
				UE_LOG(LogMmoTownGround, Error, TEXT("M_Ground reads no world position."));
				return nullptr;
			}
			UMaterialExpression* Output = Custom(*Copy, TEXT("if (Pass < .5) { float3 C = saturate(Pigment); return lerp(C*12.92, 1.055*pow(max(C,1e-6),1./2.4)-.055, step(.0031308,C)); }\n")
				TEXT("return Pass < 1.5 ? saturate(Surface.xyz) : float3(saturate(Surface.w), saturate(Metal), 0.);"), CMOT_Float3,
				{ { TEXT("Pass"), Pass, 0 }, { TEXT("Pigment"), Surface, Pigment->OutputIndex }, { TEXT("Surface"), Surface, 0 }, { TEXT("Metal"), Surface, Metal->OutputIndex } });
			Copy->SetShadingModel(MSM_Unlit);
			for (const EMaterialProperty Property : { MP_BaseColor, MP_Normal, MP_Roughness, MP_AmbientOcclusion, MP_Metallic })
			{
				Copy->GetExpressionInputForProperty(Property)->Expression = nullptr;
			}
			Copy->GetExpressionInputForProperty(MP_EmissiveColor)->Connect(0, Output);
			Copy->PostEditChange();
			return Copy;
		}

		UTexture2D* SaveTexture(const TCHAR* Name, const TArray64<FColor>& Pixels, bool bColor)
		{
			UTexture2D* Texture = FindOrCreate<UTexture2D>(Name);
			if (!Texture)
			{
				return nullptr;
			}
			Texture->PreEditChange(nullptr);
			Texture->Source.Init(Size, Size, 1, 1, TSF_BGRA8, reinterpret_cast<const uint8*>(Pixels.GetData()));
			Texture->SRGB = bColor;
			Texture->CompressionNoAlpha = false;
			Texture->CompressionSettings = TC_Default;
			Texture->AddressX = Texture->AddressY = TA_Clamp;
			// 땅의 메시는 UV가 미터라 엔진이 필요한 밉을 잘못 고른다. Android에서 1024로 줄이지 않는 무리(DefaultDeviceProfiles.ini)에 두고 늘 올려 둔다.
			Texture->LODGroup = TEXTUREGROUP_Project01;
			Texture->NeverStream = true;
			Texture->PostEditChange();
			FTextureCompilingManager::Get().FinishCompilation({ Texture });
			return Save(*Texture) ? Texture : nullptr;
		}
	}

	bool Bake()
	{
		if (!IsAllowCommandletRendering() || !FApp::CanEverRender())
		{
			UE_LOG(LogMmoTownGround, Error, TEXT("Baking the town ground needs -AllowCommandletRendering without -nullrhi."));
			return false;
		}
		auto* Ground = LoadObject<UMaterial>(nullptr, TEXT("/Game/Materials/M_Ground.M_Ground"));
		auto* GroundInstance = LoadObject<UMaterialInstanceConstant>(nullptr, TEXT("/Game/Environment/MI_Ground.MI_Ground"));
		auto* Parent = LoadObject<UMaterial>(nullptr, TEXT("/Game/Materials/M_TownGround.M_TownGround"));
		// 13×13 조각의 가운데. 마을의 광장이 들어 있다.
		const auto* Chunk = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Environment/Terrain/SM_Terrain_6_6.SM_Terrain_6_6"));
		if (!Ground || !GroundInstance || !Parent || !Chunk)
		{
			UE_LOG(LogMmoTownGround, Error, TEXT("Run Scripts/create_content.py and MmoBuildMap before baking the town ground."));
			return false;
		}
		// 컴파일되지 않는 재질은 게임에서 엔진의 기본 재질로 조용히 바뀐다.
		GShaderCompilingManager->FinishAllCompilation();
		if (Parent->IsCompilingOrHadCompileError(GMaxRHIShaderPlatform))
		{
			UE_LOG(LogMmoTownGround, Error, TEXT("M_TownGround does not compile."));
			return false;
		}
		UMaterial* Material = BakeMaterial(*Ground);
		if (!Material)
		{
			return false;
		}
		auto* Instance = DuplicateObject(GroundInstance, GetTransientPackage());
		Instance->SetParentEditorOnly(Material);
		Instance->PostEditChange();
		TArray<UTexture*> Textures;
		Instance->GetUsedTextures(Textures);
		FTextureCompilingManager::Get().FinishCompilation(Textures);
		for (UTexture* Texture : Textures)
		{
			if (auto* Streamed = Cast<UStreamableRenderAsset>(Texture))
			{
				Streamed->SetForceMipLevelsToBeResident(600.f);
				Streamed->WaitForStreaming();
			}
		}
		const FBox Bounds = Chunk->GetBoundingBox();
		const FLinearColor Rect(Bounds.Min.X, Bounds.Min.Y, Bounds.Max.X - Bounds.Min.X);
		UWorld* World = GEditor->GetEditorWorldContext().World();
		UTextureRenderTarget2D* Target = UKismetRenderingLibrary::CreateRenderTarget2D(World, Size, Size, RTF_RGBA8);
		TArray64<FColor> Color, Surface;
		Color.SetNumUninitialized(int64(Size) * Size);
		Surface.SetNumUninitialized(int64(Size) * Size);
		for (int32 Pass = 0; Pass < 3; ++Pass)
		{
			auto* Drawn = UMaterialInstanceDynamic::Create(Instance, World);
			Drawn->SetVectorParameterValue(TEXT("BakeRect"), Rect);
			Drawn->SetScalarParameterValue(TEXT("BakePass"), Pass);
			// 첫 그리기는 셰이더의 컴파일을 부르고 기본 재질로 나올 수 있다.
			UKismetRenderingLibrary::DrawMaterialToRenderTarget(World, Target, Drawn);
			FlushRenderingCommands();
			GShaderCompilingManager->FinishAllCompilation();
			UKismetRenderingLibrary::DrawMaterialToRenderTarget(World, Target, Drawn);
			TArray<FColor> Read;
			FReadSurfaceDataFlags Flags(RCM_UNorm);
			Flags.SetLinearToGamma(false);
			if (!Target->GameThread_GetRenderTargetResource()->ReadPixels(Read, Flags) || Read.Num() != Size * Size)
			{
				UE_LOG(LogMmoTownGround, Error, TEXT("Could not read the baked ground back."));
				return false;
			}
			ParallelFor(Size, [&](int32 Row)
			{
				for (int64 I = int64(Row) * Size; I < int64(Row + 1) * Size; ++I)
				{
					const FColor From = Read[I];
					if (Pass == 0)
					{
						Color[I] = From;
					}
					else if (Pass == 1)
					{
						Surface[I] = From;
					}
					else
					{
						Surface[I].A = From.R;
						Color[I].A = From.G;
					}
				}
			});
		}
		UTexture2D* ColorMap = SaveTexture(TEXT("T_TownGroundColor"), Color, true);
		UTexture2D* SurfaceMap = SaveTexture(TEXT("T_TownGroundSurface"), Surface, false);
		auto* Town = FindOrCreate<UMaterialInstanceConstant>(TEXT("MI_TownGround"));
		if (!ColorMap || !SurfaceMap || !Town)
		{
			UE_LOG(LogMmoTownGround, Error, TEXT("Could not save the baked ground."));
			return false;
		}
		Town->SetParentEditorOnly(Parent);
		Town->SetTextureParameterValueEditorOnly(FMaterialParameterInfo(TEXT("Color")), ColorMap);
		Town->SetTextureParameterValueEditorOnly(FMaterialParameterInfo(TEXT("Surface")), SurfaceMap);
		Town->SetVectorParameterValueEditorOnly(FMaterialParameterInfo(TEXT("Rect")), Rect);
		Town->PostEditChange();
		UE_LOG(LogMmoTownGround, Display, TEXT("Baked the town ground: %d px over %.0f m."), Size, Rect.B * .01f);
		return Save(*Town);
	}
}
