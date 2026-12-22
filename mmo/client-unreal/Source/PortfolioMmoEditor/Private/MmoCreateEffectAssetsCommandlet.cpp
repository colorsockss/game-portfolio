#include "MmoCreateEffectAssetsCommandlet.h"

#include "AssetImportTask.h"
#include "AssetCompilingManager.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetToolsModule.h"
#include "Game/MmoCues.h"
#include "Game/MmoEntityVisuals.h"
#include "HAL/FileManager.h"
#include "Materials/Material.h"
#include "MaterialShared.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialExpressionCameraVectorWS.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionComponentMask.h"
#include "Misc/FileHelper.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionTextureObjectParameter.h"
#include "Materials/MaterialExpressionTextureSampleParameter2D.h"
#include "Materials/MaterialExpressionTime.h"
#include "Materials/MaterialExpressionTransform.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Materials/MaterialExpressionVertexNormalWS.h"
#include "Materials/MaterialInstanceConstant.h"
#include "MmoMeshBuilder.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Materials/MaterialExpressionParticleColor.h"
#include "Materials/MaterialExpressionTextureSample.h"
#include "NiagaraEmitter.h"
#include "NiagaraEmitterHandle.h"
#include "NiagaraSpriteRendererProperties.h"
#include "NiagaraSystem.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundWave.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"

DEFINE_LOG_CATEGORY_STATIC(LogMmoCreateEffectAssets, Log, All);

namespace
{
	constexpr int32 SampleRate = 22050;

	/** 패키지 하나를 새로 만든다(디스크의 옛 파일은 지움). */
	UPackage* NewPackage(const FString& Name, FString& Filename)
	{
		Filename = FPackageName::LongPackageNameToFilename(Name, FPackageName::GetAssetPackageExtension());
		IFileManager::Get().Delete(*Filename, false, true, true);
		return CreatePackage(*Name);
	}

	bool Save(UPackage* Package, UObject* Asset, const FString& Filename)
	{
		FAssetRegistryModule::AssetCreated(Asset);
		FSavePackageArgs Args;
		Args.TopLevelFlags = RF_Public | RF_Standalone;
		if (!UPackage::SavePackage(Package, Asset, *Filename, Args))
		{
			UE_LOG(LogMmoCreateEffectAssets, Error, TEXT("Could not save %s."), *Filename);
			return false;
		}
		UE_LOG(LogMmoCreateEffectAssets, Display, TEXT("Created %s"), *Package->GetName());
		return true;
	}

	/** 16비트 모노 WAV 파일의 바이트(엔진의 SoundFactory가 RawData에 두는 것과 같은 형식). */
	TArray<uint8> Wav(const TArray<float>& Samples)
	{
		TArray<uint8> Bytes;
		const auto Put32 = [&Bytes](uint32 Value) { for (int32 Shift = 0; Shift < 32; Shift += 8) Bytes.Add(static_cast<uint8>(Value >> Shift)); };
		const auto Put16 = [&Bytes](uint16 Value) { Bytes.Add(static_cast<uint8>(Value)); Bytes.Add(static_cast<uint8>(Value >> 8)); };
		const auto Tag = [&Bytes](const char* Text) { Bytes.Append(reinterpret_cast<const uint8*>(Text), 4); };
		const uint32 DataSize = Samples.Num() * 2;
		Tag("RIFF");
		Put32(36 + DataSize);
		Tag("WAVE");
		Tag("fmt ");
		Put32(16);
		Put16(1);
		Put16(1);
		Put32(SampleRate);
		Put32(SampleRate * 2);
		Put16(2);
		Put16(16);
		Tag("data");
		Put32(DataSize);
		for (const float Sample : Samples)
		{
			Put16(static_cast<uint16>(static_cast<int16>(FMath::Clamp(Sample, -1.0f, 1.0f) * 32767.0f)));
		}
		return Bytes;
	}

	/** Seconds초 동안 시각(초) → 표본(−1–1)으로 채운다. */
	TArray<float> Synth(double Seconds, TFunctionRef<double(double)> Wave)
	{
		TArray<float> Samples;
		const int32 Count = FMath::RoundToInt32(Seconds * SampleRate);
		Samples.Reserve(Count);
		for (int32 Index = 0; Index < Count; ++Index)
		{
			Samples.Add(static_cast<float>(Wave(static_cast<double>(Index) / SampleRate)));
		}
		return Samples;
	}

	/** 소리의 원본 mmo/art/sounds/<Name>.(ogg|wav|flac)(91. 출처는 docs/art.md). 없으면 빈 문자열. */
	FString SourceOf(const TCHAR* Name)
	{
		const FString Folder = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("../art/sounds"));
		for (const TCHAR* Extension : { TEXT("ogg"), TEXT("wav"), TEXT("flac") })
		{
			const FString File = Folder / FString::Printf(TEXT("%s.%s"), Name, Extension);
			if (FPaths::FileExists(File))
			{
				return File;
			}
		}
		return FString();
	}

	/**
	 * 소리 하나를 만들어 저장한다. Attenuation이 있으면 거리에 따라 작아지는 3D 효과음이다. mmo/art/sounds/에 그 이름의 원본이 있으면 그것을 가져오고,
	 * 없으면 Samples(코드로 합성한 소리)로 만든다.
	 */
	USoundWave* CreateSound(const TCHAR* Name, const TArray<float>& Samples, USoundClass* Class, USoundAttenuation* Attenuation, bool bLooping)
	{
		if (const FString Source = SourceOf(Name); !Source.IsEmpty())
		{
			const FString PackageName = FString::Printf(TEXT("/Game/Effects/Sounds/%s"), Name);
			const FString Filename = FPackageName::LongPackageNameToFilename(PackageName, FPackageName::GetAssetPackageExtension());
			IFileManager::Get().Delete(*Filename, false, true, true);
			UAssetImportTask* Task = NewObject<UAssetImportTask>();
			Task->Filename = Source;
			Task->DestinationPath = TEXT("/Game/Effects/Sounds");
			Task->DestinationName = Name;
			Task->bAutomated = true;
			Task->bReplaceExisting = true;
			Task->bSave = false;
			FAssetToolsModule::GetModule().Get().ImportAssetTasks({ Task });
			USoundWave* Imported = Task->GetObjects().IsEmpty() ? nullptr : Cast<USoundWave>(Task->GetObjects()[0]);
			if (!Imported)
			{
				UE_LOG(LogMmoCreateEffectAssets, Error, TEXT("Could not import %s."), *Source);
				return nullptr;
			}
			Imported->bLooping = bLooping;
			Imported->SoundClassObject = Class;
			Imported->AttenuationSettings = Attenuation;
			return Save(Imported->GetPackage(), Imported, Filename) ? Imported : nullptr;
		}

		FString Filename;
		UPackage* Package = NewPackage(FString::Printf(TEXT("/Game/Effects/Sounds/%s"), Name), Filename);
		USoundWave* Sound = NewObject<USoundWave>(Package, Name, RF_Public | RF_Standalone);
		const TArray<uint8> Bytes = Wav(Samples);
		Sound->RawData.UpdatePayload(FSharedBuffer::Clone(Bytes.GetData(), Bytes.Num()));
		Sound->Duration = static_cast<float>(Samples.Num()) / SampleRate;
		Sound->SetImportedSampleRate(SampleRate);
		Sound->SetSampleRate(SampleRate);
		Sound->NumChannels = 1;
		Sound->TotalSamples = Samples.Num();
		Sound->bLooping = bLooping;
		Sound->SoundClassObject = Class;
		Sound->AttenuationSettings = Attenuation;
		Sound->InvalidateCompressedData(true, false);
		return Save(Package, Sound, Filename) ? Sound : nullptr;
	}

	/** mmo/art/effects/<Name>.png(Kenney Particle Pack, CC0. 91)를 /Game/Effects/Textures/<Name>으로 가져온다. */
	UTexture2D* ImportParticle(const TCHAR* Name, const TCHAR* Folder = TEXT("effects"))
	{
		const FString Source = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("../art") / Folder / FString::Printf(TEXT("%s.png"), Name));
		const FString Filename = FPackageName::LongPackageNameToFilename(FString::Printf(TEXT("/Game/Effects/Textures/%s"), Name), FPackageName::GetAssetPackageExtension());
		IFileManager::Get().Delete(*Filename, false, true, true);
		UAssetImportTask* Task = NewObject<UAssetImportTask>();
		Task->Filename = Source;
		Task->DestinationPath = TEXT("/Game/Effects/Textures");
		Task->DestinationName = Name;
		Task->bAutomated = true;
		Task->bReplaceExisting = true;
		Task->bSave = false;
		FAssetToolsModule::GetModule().Get().ImportAssetTasks({ Task });
		UTexture2D* Texture = Task->GetObjects().IsEmpty() ? nullptr : Cast<UTexture2D>(Task->GetObjects()[0]);
		if (!Texture)
		{
			UE_LOG(LogMmoCreateEffectAssets, Error, TEXT("Could not import %s."), *Source);
			return nullptr;
		}
		return Save(Texture->GetPackage(), Texture, Filename) ? Texture : nullptr;
	}

	/** 파티클 스프라이트의 머티리얼: 흰 그림 × 파티클 색 × 파티클 알파를 빛으로 더한다(가산, 그림자 없음). */
	UMaterial* CreateParticleMaterial(const TCHAR* Name, UTexture2D* Texture)
	{
		FString Filename;
		UPackage* Package = NewPackage(FString::Printf(TEXT("/Game/Effects/%s"), Name), Filename);
		UMaterial* Material = NewObject<UMaterial>(Package, Name, RF_Public | RF_Standalone);
		Material->BlendMode = BLEND_Additive;
		Material->SetShadingModel(MSM_Unlit);
		Material->SetUsageByFlag(MATUSAGE_NiagaraSprites, true);
		UMaterialExpressionTextureSample* Sample = NewObject<UMaterialExpressionTextureSample>(Material);
		Sample->Texture = Texture;
		UMaterialExpressionParticleColor* Color = NewObject<UMaterialExpressionParticleColor>(Material);
		UMaterialExpressionMultiply* Tinted = NewObject<UMaterialExpressionMultiply>(Material);
		Tinted->A.Connect(1, Sample);
		Tinted->B.Connect(1, Color);
		UMaterialExpressionMultiply* Faded = NewObject<UMaterialExpressionMultiply>(Material);
		Faded->A.Connect(0, Tinted);
		Faded->B.Connect(4, Color);
		for (UMaterialExpression* Expression : TArray<UMaterialExpression*>{ Sample, Color, Tinted, Faded })
		{
			Material->GetExpressionCollection().AddExpression(Expression);
		}
		Material->GetEditorOnlyData()->EmissiveColor.Connect(0, Faded);
		Material->PostEditChange();
		return Save(Package, Material, Filename) ? Material : nullptr;
	}

	/** 엔진의 템플릿 시스템을 /Game/Effects/<Name>으로 복사하고 스프라이트 렌더러의 머티리얼을 바꾼다(91). 움직임은 템플릿 그대로다. */
	UNiagaraSystem* CreateParticleSystem(const TCHAR* Name, const TCHAR* Template, UMaterialInterface* Material)
	{
		UNiagaraSystem* Source = LoadObject<UNiagaraSystem>(nullptr, *FString::Printf(TEXT("/Niagara/DefaultAssets/Templates/Systems/%s.%s"), Template, Template));
		if (!Source || !Material)
		{
			UE_LOG(LogMmoCreateEffectAssets, Error, TEXT("The Niagara template %s or the particle material is missing."), Template);
			return nullptr;
		}
		FString Filename;
		UPackage* Package = NewPackage(FString::Printf(TEXT("/Game/Effects/%s"), Name), Filename);
		UNiagaraSystem* System = DuplicateObject<UNiagaraSystem>(Source, Package, Name);
		System->SetFlags(RF_Public | RF_Standalone);
		for (const FNiagaraEmitterHandle& Handle : System->GetEmitterHandles())
		{
			if (FVersionedNiagaraEmitterData* Data = Handle.GetEmitterData())
			{
				for (UNiagaraRendererProperties* Renderer : Data->GetRenderers())
				{
					if (UNiagaraSpriteRendererProperties* Sprite = Cast<UNiagaraSpriteRendererProperties>(Renderer))
					{
						Sprite->Material = Material;
					}
				}
			}
		}
		System->RequestCompile(false);
		System->WaitForCompilationComplete();
		return Save(Package, System, Filename) ? System : nullptr;
	}

	/**
	 * 모양 겹의 머티리얼(104): 흰 그림의 밝기 × 색(커스텀 프리미티브 데이터 0–2) × 불투명도(3)를 빛으로 더한다. 인스턴스가 그림(Sprite),
	 * 그림이 세로로 흐르는 속도(PanV. 기둥), 판의 네 가장자리를 흐리는 정도(EdgeFade. 기둥), 가장자리만 밝히는 정도(Fresnel. 방패, 운석)를 정한다.
	 */
	UMaterial* CreateFxMaterial(UTexture2D* DefaultSprite, UTexture2D* NoiseTexture)
	{
		FString Filename;
		UPackage* Package = NewPackage(TEXT("/Game/Effects/M_Fx"), Filename);
		UMaterial* Material = NewObject<UMaterial>(Package, TEXT("M_Fx"), RF_Public | RF_Standalone);
		Material->BlendMode = BLEND_Additive;
		Material->SetShadingModel(MSM_Unlit);
		Material->TwoSided = true;
		UMaterialExpressionTextureObjectParameter* Sprite = NewObject<UMaterialExpressionTextureObjectParameter>(Material);
		Sprite->ParameterName = TEXT("Sprite");
		Sprite->Texture = DefaultSprite;
		const auto Scalar = [Material](const TCHAR* Name)
		{
			UMaterialExpressionScalarParameter* Parameter = NewObject<UMaterialExpressionScalarParameter>(Material);
			Parameter->ParameterName = Name;
			Parameter->DefaultValue = 0.0f;
			return Parameter;
		};
		UMaterialExpressionTextureObjectParameter* Noise = NewObject<UMaterialExpressionTextureObjectParameter>(Material);
		Noise->ParameterName = TEXT("Noise");
		Noise->Texture = NoiseTexture;
		UMaterialExpressionVectorParameter* Tint = NewObject<UMaterialExpressionVectorParameter>(Material);
		Tint->ParameterName = TEXT("Tint");
		Tint->bUseCustomPrimitiveData = true;
		Tint->PrimitiveDataIndex = 0;
		Tint->DefaultValue = FLinearColor::White;
		// 겹의 진행(0–1). 궤적의 머리다(AMmoFxActor가 커스텀 프리미티브 데이터 4에 씀).
		UMaterialExpressionScalarParameter* Progress = Scalar(TEXT("Progress"));
		Progress->bUseCustomPrimitiveData = true;
		Progress->PrimitiveDataIndex = 4;
		UMaterialExpressionScalarParameter* Distort = Scalar(TEXT("Distort"));
		Distort->DefaultValue = 0.025f;
		// 105: 노이즈로 그림을 일렁이게 하고(Distort) 얼룩지게 해(넓은 판이 한 색으로 칠해져 보이지 않게) 흐려질 때 노이즈로 갉아먹으며
		// 갉는 경계를 밝게 태운다. Wipe가 1이면 휘두름의 궤적: 호(SM_FxArc)의 U를 따라 머리(Progress)에서 꼬리로 흐려지며 가늘어지는
		// 칼날의 띠(V의 바깥쪽이 가장 밝음)를 그림 대신 그린다.
		UMaterialExpressionCustom* Custom = NewObject<UMaterialExpressionCustom>(Material);
		Custom->OutputType = CMOT_Float3;
		Custom->Code = TEXT(
			"float2 Flow = (Texture2DSample(Noise, NoiseSampler, UV * 0.9 + Time * float2(0.11, 0.17)).rg - 0.5) * Distort;\n"
			"float2 Moved = UV + Flow + float2(0.0, Time * PanV);\n"
			"float Mottle = Texture2DSample(Noise, NoiseSampler, Moved * 2.3 + Time * float2(0.04, -0.06)).b;\n"
			"float Shape = Texture2DSample(Sprite, SpriteSampler, Moved).r * (0.45 + Mottle * 1.1);\n"
			"float Behind = Progress * 1.3 - UV.x;\n"
			"float Along = saturate(Behind / 0.6);\n"
			"float Trail = saturate(Behind * 25.0) * (1.0 - Along) * (1.0 - Along);\n"
			"float Inner = lerp(0.2, 0.8, Along);\n"
			"float Blade = smoothstep(Inner, 0.88, UV.y) * smoothstep(1.0, 0.9, UV.y);\n"
			"float Streak = Texture2DSample(Noise, NoiseSampler, float2(UV.x * 0.3, UV.y * 2.0 + Progress * 0.2)).b;\n"
			"float Filament = 1.0 - smoothstep(0.007, 0.071, abs(UV.y - 0.9));\n"
			"float Wake = smoothstep(0.62, 0.92, Streak) * smoothstep(0.08, 0.34, UV.y) * (1.0 - smoothstep(0.36, 0.68, UV.y));\n"
			"Shape = lerp(Shape, (Blade * (0.27 + Streak * .45) + Filament * 2.6 + Wake * .65) * Trail, Wipe);\n"
			"float Edge = lerp(1.0, saturate(sin(saturate(UV.y) * 3.14159) * 1.4) * saturate(sin(saturate(UV.x) * 3.14159) * 1.2), EdgeFade);\n"
			"float Rim = lerp(1.0, pow(saturate(1.0 - abs(dot(normalize(Normal), normalize(View)))), 1.5) * 1.6, Fresnel);\n"
			"float Grain = Texture2DSample(Noise, NoiseSampler, UV * 1.7 + 0.37).g;\n"
			"float Cut = (1.0 - Opacity) * 1.2 - 0.1;\n"
			"float Eaten = smoothstep(Cut, Cut + 0.1, Grain);\n"
			"float Burn = saturate(1.0 - abs(Grain - Cut - 0.05) * 8.0) * saturate((1.0 - Opacity) * 6.0);\n"
			"return Tint * Shape * Edge * Rim * Eaten * (1.0 + Burn);");
		Custom->Inputs.Empty();
		TArray<UMaterialExpression*> Expressions = { Sprite, Tint, Custom };
		const auto Input = [&](const TCHAR* Name, UMaterialExpression* Source, int32 Output)
		{
			FCustomInput& In = Custom->Inputs.AddDefaulted_GetRef();
			In.InputName = Name;
			In.Input.Connect(Output, Source);
			Expressions.AddUnique(Source);
		};
		Input(TEXT("UV"), NewObject<UMaterialExpressionTextureCoordinate>(Material), 0);
		Input(TEXT("Time"), NewObject<UMaterialExpressionTime>(Material), 0);
		Input(TEXT("PanV"), Scalar(TEXT("PanV")), 0);
		Input(TEXT("EdgeFade"), Scalar(TEXT("EdgeFade")), 0);
		Input(TEXT("Fresnel"), Scalar(TEXT("Fresnel")), 0);
		Input(TEXT("Tint"), Tint, 0);
		Input(TEXT("Opacity"), Tint, 4);
		Input(TEXT("Normal"), NewObject<UMaterialExpressionVertexNormalWS>(Material), 0);
		Input(TEXT("View"), NewObject<UMaterialExpressionCameraVectorWS>(Material), 0);
		Input(TEXT("Sprite"), Sprite, 0);
		Input(TEXT("Noise"), Noise, 0);
		Input(TEXT("Progress"), Progress, 0);
		Input(TEXT("Distort"), Distort, 0);
		Input(TEXT("Wipe"), Scalar(TEXT("Wipe")), 0);
		for (UMaterialExpression* Expression : Expressions)
		{
			Material->GetExpressionCollection().AddExpression(Expression);
		}
		Material->GetEditorOnlyData()->EmissiveColor.Connect(0, Custom);
		Material->PostEditChange();
		return Save(Package, Material, Filename) ? Material : nullptr;
	}

	/** 색을 입히는 파티클 머티리얼(104): 흰 그림의 밝기 × Tint × 파티클의 알파(템플릿의 색은 쓰지 않아 스킬마다 색을 정함). */
	UMaterial* CreateTintedParticleMaterial(UTexture2D* DefaultSprite)
	{
		FString Filename;
		UPackage* Package = NewPackage(TEXT("/Game/Effects/M_ParticleTint"), Filename);
		UMaterial* Material = NewObject<UMaterial>(Package, TEXT("M_ParticleTint"), RF_Public | RF_Standalone);
		Material->BlendMode = BLEND_Additive;
		Material->SetShadingModel(MSM_Unlit);
		Material->SetUsageByFlag(MATUSAGE_NiagaraSprites, true);
		UMaterialExpressionTextureSampleParameter2D* Sample = NewObject<UMaterialExpressionTextureSampleParameter2D>(Material);
		Sample->ParameterName = TEXT("Sprite");
		Sample->Texture = DefaultSprite;
		UMaterialExpressionVectorParameter* Tint = NewObject<UMaterialExpressionVectorParameter>(Material);
		Tint->ParameterName = TEXT("Tint");
		Tint->DefaultValue = FLinearColor::White;
		UMaterialExpressionParticleColor* Color = NewObject<UMaterialExpressionParticleColor>(Material);
		UMaterialExpressionMultiply* Tinted = NewObject<UMaterialExpressionMultiply>(Material);
		Tinted->A.Connect(1, Sample);
		Tinted->B.Connect(0, Tint);
		UMaterialExpressionMultiply* Faded = NewObject<UMaterialExpressionMultiply>(Material);
		Faded->A.Connect(0, Tinted);
		Faded->B.Connect(4, Color);
		for (UMaterialExpression* Expression : TArray<UMaterialExpression*>{ Sample, Tint, Color, Tinted, Faded })
		{
			Material->GetExpressionCollection().AddExpression(Expression);
		}
		Material->GetEditorOnlyData()->EmissiveColor.Connect(0, Faded);
		Material->PostEditChange();
		return Save(Package, Material, Filename) ? Material : nullptr;
	}

	/** 머티리얼 인스턴스를 /Game/Effects/<Path>로 만든다. Fill이 파라미터를 채운다. */
	UMaterialInstanceConstant* CreateInstance(const FString& Path, UMaterialInterface* Parent, TFunctionRef<void(UMaterialInstanceConstant&)> Fill)
	{
		FString Filename;
		UPackage* Package = NewPackage(FString::Printf(TEXT("/Game/Effects/%s"), *Path), Filename);
		UMaterialInstanceConstant* Instance = NewObject<UMaterialInstanceConstant>(Package, *FPaths::GetCleanFilename(Path), RF_Public | RF_Standalone);
		Instance->SetParentEditorOnly(Parent);
		Fill(*Instance);
		Instance->PostEditChange();
		return Save(Package, Instance, Filename) ? Instance : nullptr;
	}

	template <typename T>
	T* CreateSimple(const TCHAR* Name)
	{
		FString Filename;
		UPackage* Package = NewPackage(FString::Printf(TEXT("/Game/Effects/%s"), Name), Filename);
		T* Asset = NewObject<T>(Package, Name, RF_Public | RF_Standalone);
		return Asset;
	}

	bool SaveSimple(UObject* Asset)
	{
		return Save(Asset->GetPackage(), Asset, FPackageName::LongPackageNameToFilename(Asset->GetPackage()->GetName(), FPackageName::GetAssetPackageExtension()));
	}

	/** 가림 재질과 같은 섬광을 사용한다. 가림이 없으면 깊이 텍스처나 추가 패스가 필요 없다. */
	UMaterial* BuildHitFlash()
	{
		const FString Shader = FPaths::ProjectDir() / TEXT("Scripts/HitGleam.ush");
		FString Code;
		if (!FFileHelper::LoadFileToString(Code, *Shader) || Code.IsEmpty())
		{
			UE_LOG(LogMmoCreateEffectAssets, Error, TEXT("Missing hit shader: %s"), *Shader);
			return nullptr;
		}

		const FString Path = TEXT("/Game/Effects/M_HitFlash");
		UPackage* Package = CreatePackage(*Path);
		Package->FullyLoad();
		UMaterial* Material = FindObject<UMaterial>(Package, TEXT("M_HitFlash"));
		if (!Material)
		{
			Material = NewObject<UMaterial>(Package, TEXT("M_HitFlash"), RF_Public | RF_Standalone);
			FAssetRegistryModule::AssetCreated(Material);
		}
		Material->PreEditChange(nullptr);
		Material->GetExpressionCollection().Empty();
		Material->MaterialDomain = MD_Surface;
		Material->BlendMode = BLEND_Translucent;
		Material->SetShadingModel(MSM_Unlit);
		Material->SetUsageByFlag(MATUSAGE_SkeletalMesh, true);

		auto* Shape = NewObject<UMaterialExpressionCustom>(Material);
		Shape->OutputType = CMOT_Float4;
		Shape->Code = Code + TEXT("\nreturn float4(gleam, intensity);");
		Shape->Inputs.Empty();
		Material->GetExpressionCollection().AddExpression(Shape);
		const auto Input = [&](const TCHAR* Name, UMaterialExpression* Source)
		{
			auto& Pin = Shape->Inputs.AddDefaulted_GetRef();
			Pin.InputName = Name;
			Pin.Input.Connect(0, Source);
			Material->GetExpressionCollection().AddExpression(Source);
		};
		auto* Opacity = NewObject<UMaterialExpressionScalarParameter>(Material);
		Opacity->ParameterName = TEXT("Flash");
		Opacity->DefaultValue = 0.f;
		Input(TEXT("Flash"), Opacity);
		Input(TEXT("N"), NewObject<UMaterialExpressionVertexNormalWS>(Material));
		Input(TEXT("V"), NewObject<UMaterialExpressionCameraVectorWS>(Material));
		const auto Channel = [&](bool bAlpha)
		{
			auto* Mask = NewObject<UMaterialExpressionComponentMask>(Material);
			Mask->Input.Connect(0, Shape);
			Mask->R = !bAlpha;
			Mask->G = !bAlpha;
			Mask->B = !bAlpha;
			Mask->A = bAlpha;
			Material->GetExpressionCollection().AddExpression(Mask);
			return Mask;
		};
		Material->GetEditorOnlyData()->EmissiveColor.Connect(0, Channel(false));
		Material->GetEditorOnlyData()->Opacity.Connect(0, Channel(true));
		Material->PostEditChange();
		const FString Filename = FPackageName::LongPackageNameToFilename(Path, FPackageName::GetAssetPackageExtension());
		FSavePackageArgs Args;
		Args.TopLevelFlags = RF_Public | RF_Standalone;
		return UPackage::SavePackage(Package, Material, *Filename, Args) ? Material : nullptr;
	}

	double Envelope(double T, double Attack, double Decay)
	{
		return FMath::Min(1.0, T / Attack) * FMath::Exp(-T * Decay);
	}

	/** 8초에 정수 번 도는 진동수로 맞춰 되풀이가 끊기지 않게 한다. */
	double LoopFrequency(double Hertz)
	{
		return FMath::RoundToDouble(Hertz * 8.0) / 8.0;
	}

	/** 화음 하나를 천천히 떨리게 이어 낸 8초의 배경음. Pulse면 박자에 맞춰 두드린다(보스). */
	TArray<float> Pad(std::initializer_list<double> Chord, bool bPulse)
	{
		TArray<double> Notes;
		for (const double Note : Chord)
		{
			Notes.Add(LoopFrequency(Note));
		}
		return Synth(8.0, [&Notes, bPulse](double T)
		{
			double Sum = 0.0;
			for (const double Note : Notes)
			{
				Sum += FMath::Sin(UE_DOUBLE_TWO_PI * Note * T);
			}
			// 0.25 Hz(8초에 두 번)로 떨려 이음매가 같다.
			const double Swell = 0.75 + 0.25 * FMath::Sin(UE_DOUBLE_TWO_PI * 0.25 * T);
			const double Beat = bPulse ? 0.6 + 0.4 * FMath::Exp(-FMath::Fmod(T, 0.5) * 8.0) : 1.0;
			return Sum / Notes.Num() * 0.18 * Swell * Beat;
		});
	}
}

namespace
{
	void AttachSwordPositions(UMaterial& Material, UMaterialExpressionTextureCoordinate* UV)
	{
		// 0~3은 색과 밝기, 4~35는 칼날 안쪽과 끝의 월드축 좌표 네 쌍이다. 몸체의 중심을 빼고 전달한다.
		auto* Position = NewObject<UMaterialExpressionCustom>(&Material);
		Position->OutputType = CMOT_Float3;
		Position->Inputs.Reset();
		const auto Add = [Position](FName Name, UMaterialExpression* Source)
		{
			FCustomInput& Input = Position->Inputs.AddDefaulted_GetRef();
			Input.InputName = Name;
			Input.Input.Connect(0, Source);
		};
		Add(TEXT("UV"), UV);
		for (int32 I = 0; I < 8; ++I)
		{
			auto* Point = NewObject<UMaterialExpressionVectorParameter>(&Material);
			Point->ParameterName = *FString::Printf(TEXT("Edge%d"), I);
			Point->bUseCustomPrimitiveData = true;
			Point->PrimitiveDataIndex = 4 + 4 * I;
			Material.GetExpressionCollection().AddExpression(Point);
			Add(Point->ParameterName, Point);
		}
		Position->Code = TEXT(
			// 검에 닿은 앞부분은 날의 너비를 유지하고 뒷부분은 칼끝의 곡선으로 모은다.
			"float across = lerp(UV.y, .973, smoothstep(.03,1.,UV.x)*.951);\n"
			"float3 a = lerp(Edge0, Edge1, across), b = lerp(Edge2, Edge3, across);\n"
			"float3 c = lerp(Edge4, Edge5, across), d = lerp(Edge6, Edge7, across);\n"
			"float t = saturate(UV.x)*3.;\n"
			"float3 p0 = (t<2.) ? a : b;\n"
			"float3 p1 = (t<1.) ? a : ((t<2.) ? b : c);\n"
			"float3 p2 = (t<1.) ? b : ((t<2.) ? c : d);\n"
			"float3 p3 = (t<1.) ? c : d;\n"
			"t -= min(floor(t),2.);\n"
			"float3 pos = lerp(p1,p2,t*t*(3.-2.*t)) + .5*t*(1.-t)*((p2-p0)*(1.-t)-(p3-p1)*t);\n"
			"return pos - float3((UV.x-.5)*400.,(UV.y-.5)*400.,(UV.y-.5)*360.);");
		Material.GetExpressionCollection().AddExpression(Position);
		Material.GetEditorOnlyData()->WorldPositionOffset.Connect(0, Position);
	}

	UMaterial* MakeStreakMaterial(const TCHAR* Name, const TCHAR* Code, float ViewOffset = 0.f, bool bSword = false, EBlendMode Blend = BLEND_Additive,
		UTexture2D* NoiseTexture = nullptr, const TCHAR* Travel = nullptr)
	{
		UMaterial* Material = CreateSimple<UMaterial>(Name);
		Material->BlendMode = Blend;
		Material->SetShadingModel(MSM_Unlit);
		Material->TwoSided = true;
		auto* Tint = NewObject<UMaterialExpressionVectorParameter>(Material);
		Tint->ParameterName = TEXT("Tint");
		Tint->bUseCustomPrimitiveData = true;
		Tint->PrimitiveDataIndex = 0;
		Tint->DefaultValue = FLinearColor::White;
		auto* Progress = NewObject<UMaterialExpressionScalarParameter>(Material);
		Progress->ParameterName = TEXT("Progress");
		Progress->bUseCustomPrimitiveData = true;
		Progress->PrimitiveDataIndex = 4;
		auto* UV = NewObject<UMaterialExpressionTextureCoordinate>(Material);
		auto* Shader = NewObject<UMaterialExpressionCustom>(Material);
		Shader->OutputType = Blend == BLEND_AlphaComposite ? CMOT_Float4 : CMOT_Float3;
		Shader->Inputs.Empty();
		const auto Pin = [Shader](const TCHAR* Name, UMaterialExpression* Expression, int32 Output = 0)
		{
			FCustomInput& Entry = Shader->Inputs.AddDefaulted_GetRef();
			Entry.InputName = Name;
			Entry.Input.Connect(Output, Expression);
		};
		Pin(TEXT("UV"), UV);
		Pin(TEXT("Tint"), Tint);
		Pin(TEXT("Power"), Tint, 4);
		if (NoiseTexture)
		{
			auto* Noise = NewObject<UMaterialExpressionTextureObjectParameter>(Material);
			Noise->ParameterName = TEXT("Noise");
			Noise->Texture = NoiseTexture;
			Pin(TEXT("Noise"), Noise);
			Material->GetExpressionCollection().AddExpression(Noise);
		}
		if (!bSword)
		{
			Pin(TEXT("Phase"), Progress);
			Material->GetExpressionCollection().AddExpression(Progress);
		}
		Shader->Code = Code;
		for (UMaterialExpression* Node : TArray<UMaterialExpression*>{Tint, UV, Shader})
		{
			Material->GetExpressionCollection().AddExpression(Node);
		}
		if (bSword)
		{
			AttachSwordPositions(*Material, UV);
		}
		else if (Travel)
		{
			// 같은 메시 안에서 시차를 두고 떨어지거나 솟는 부분의 이동량을 월드 방향으로 바꾼다.
			auto* Motion = NewObject<UMaterialExpressionCustom>(Material);
			Motion->OutputType = CMOT_Float3;
			Motion->Code = Travel;
			Motion->Inputs.Empty();
			FCustomInput& Coordinate = Motion->Inputs.AddDefaulted_GetRef();
			Coordinate.InputName = TEXT("UV");
			Coordinate.Input.Connect(0, UV);
			FCustomInput& Time = Motion->Inputs.AddDefaulted_GetRef();
			Time.InputName = TEXT("Phase");
			Time.Input.Connect(0, Progress);
			auto* ToWorld = NewObject<UMaterialExpressionTransform>(Material);
			ToWorld->TransformSourceType = TRANSFORMSOURCE_Local;
			ToWorld->TransformType = TRANSFORM_World;
			ToWorld->Input.Connect(0, Motion);
			Material->GetExpressionCollection().AddExpression(Motion);
			Material->GetExpressionCollection().AddExpression(ToWorld);
			Material->GetEditorOnlyData()->WorldPositionOffset.Connect(0, ToWorld);
		}
		else if (ViewOffset > 0.f)
		{
			// 보석 안쪽의 빛만 카메라 쪽 표면으로 옮긴다. 다른 물체의 깊이 가림은 유지한다.
			auto* Front = NewObject<UMaterialExpressionConstant3Vector>(Material);
			Front->Constant = FLinearColor(0.f, 0.f, -ViewOffset);
			auto* Offset = NewObject<UMaterialExpressionTransform>(Material);
			Offset->TransformSourceType = TRANSFORMSOURCE_View;
			Offset->TransformType = TRANSFORM_World;
			Offset->Input.Connect(0, Front);
			Material->GetExpressionCollection().AddExpression(Front);
			Material->GetExpressionCollection().AddExpression(Offset);
			Material->GetEditorOnlyData()->WorldPositionOffset.Connect(0, Offset);
		}
		if (Blend == BLEND_AlphaComposite)
		{
			// 밝은 바닥에서도 윤곽이 남도록 RGB와 배경을 가리는 비율을 나누어 연결한다.
			const auto Channel = [&](bool bAlpha)
			{
				auto* Mask = NewObject<UMaterialExpressionComponentMask>(Material);
				Mask->Input.Connect(0, Shader);
				Mask->R = !bAlpha;
				Mask->G = !bAlpha;
				Mask->B = !bAlpha;
				Mask->A = bAlpha;
				Material->GetExpressionCollection().AddExpression(Mask);
				return Mask;
			};
			Material->GetEditorOnlyData()->EmissiveColor.Connect(0, Channel(false));
			Material->GetEditorOnlyData()->Opacity.Connect(0, Channel(true));
		}
		else
		{
			Material->GetEditorOnlyData()->EmissiveColor.Connect(0, Shader);
		}
		Material->PostEditChange();
		return SaveSimple(Material) ? Material : nullptr;
	}

#include "MmoPlayerAreas.inl"
#include "MmoPlayerBoons.inl"
#include "MmoPlayerFlares.inl"
#include "MmoConditions.inl"

	/** 무작위로 기울인 절단면의 교집합을 구한다. 면의 중심은 식은 돌이고 경계가 달아오른다. */
	UStaticMesh* MakeMeteorRock(UMaterialInterface& Material)
	{
		FRandomStream Rng(202);
		TArray<FVector3f> Planes;
		for (int32 I = 0; I < 37; ++I)
		{
			const float Z = (I + .5f) * 2.f / 37.f - 1.f;
			const float Angle = I * 2.3999632f + Rng.FRandRange(-.23f, .23f);
			const float R = FMath::Sqrt(1.f - Z * Z);
			Planes.Add(FVector3f(R * FMath::Cos(Angle), R * FMath::Sin(Angle), Z) * Rng.FRandRange(39.f, 48.f));
		}
		TArray<FVector3f> Points;
		TArray<FVector2f> UVs;
		TArray<int32> Triangles;
		for (const FVector3f& Origin : Planes)
		{
			FVector3f X, Y;
			Origin.GetSafeNormal().FindBestAxisVectors(X, Y);
			TArray<FVector3f> Rim;
			for (int32 I = 0; I < 4; ++I)
			{
				Rim.Add(Origin + X * (I == 0 || I == 3 ? -90.f : 90.f) + Y * (I < 2 ? -90.f : 90.f));
			}
			for (const FVector3f& Cut : Planes)
			{
				if (Cut == Origin || Rim.IsEmpty())
				{
					continue;
				}
				TArray<FVector3f> Next;
				FVector3f Prior = Rim.Last();
				for (const FVector3f& Point : Rim)
				{
					const float A = (Prior - Cut) | Cut;
					const float B = (Point - Cut) | Cut;
					if ((A <= 0.f) != (B <= 0.f))
					{
						Next.Add(FMath::Lerp(Prior, Point, A / (A - B)));
					}
					if (B <= 0.f)
					{
						Next.Add(Point);
					}
					Prior = Point;
				}
				Rim = MoveTemp(Next);
			}
			if (Rim.Num() < 3)
			{
				continue;
			}
			FVector3f Center = FVector3f::ZeroVector;
			for (const FVector3f& Corner : Rim)
			{
				Center += Corner;
			}
			Center /= static_cast<float>(Rim.Num());
			const float Seed = Rng.FRand();
			const int32 Index = Points.Add(Center);
			UVs.Emplace(0.f, Seed);
			for (int32 I = 0; I < Rim.Num(); ++I)
			{
				Points.Add(Rim[I]);
				UVs.Emplace(1.f, Seed + ((Rim[I] - Center) | X) * .005f);
				Triangles.Append({ Index, Index + I + 1, Index + (I + 1) % Rim.Num() + 1 });
			}
		}
		return MmoMeshBuilder::Create(TEXT("/Game/Effects/SM_MeteorRock"), Points, UVs, Triangles, &Material, false);
	}

	/** 암석을 감싸며 위로 좁아지는 화염과 따로 떨어져 나오는 가는 불티를 묶어 한 번에 그린다. */
	UStaticMesh* MakeMeteorPlume(UMaterialInterface& Material)
	{
		TArray<FVector3f> Points;
		TArray<FVector2f> UVs;
		TArray<int32> Triangles;
		FRandomStream Rng(4202);
		for (int32 I = 0; I < 33; ++I)
		{
			const bool bFire = I < 11;
			const float Width = bFire ? Rng.FRandRange(13.f, 24.f) : Rng.FRandRange(1.f, 2.7f);
			const float Height = bFire ? Rng.FRandRange(138.f, 255.f) : Rng.FRandRange(40.f, 140.f);
			const float Start = bFire ? -31.f : Rng.FRandRange(6.f, 155.f);
			const float Angle = I * 2.3999632f;
			const float Drift = bFire ? .87f : Rng.FRandRange(-.24f, .24f);
			const float Offset = bFire ? 0.f : Rng.FRandRange(8.f, 48.f);
			const int32 Steps = bFire ? 14 : 3;
			const float Seed = Rng.FRand();
			for (int32 J = 0; J <= Steps; ++J)
			{
				const float T = static_cast<float>(J) / Steps;
				const float Phi = Angle + Drift * T;
				const FVector3f Axis(FMath::Cos(Phi), FMath::Sin(Phi), 0.f);
				const FVector3f Across(-Axis.Y, Axis.X, 0.f);
				const float Radius = bFire ? 36.f + 21.f * FMath::Sin(T * 8.f) * (1.f - T) - 23.f * T : 45.f + Offset * (.55f + T);
				const FVector3f Center = Radius * Axis + FVector3f(0.f, 0.f, Start + Height * T);
				const int32 N = Points.Num();
				for (float Sign : {-1.f, 1.f})
				{
					Points.Add(Center + Across * (Sign * Width * (1.f - .95f * T)));
					UVs.Emplace(T + (bFire ? 0.f : 2.f), FMath::Floor(Seed * 9.f) * 4.f + Sign + 1.f);
				}
				if (J)
				{
					Triangles.Append({N-2, N-1, N, N, N-1, N+1});
				}
			}
		}
		return MmoMeshBuilder::Create(TEXT("/Game/Effects/SM_MeteorPlume"), Points, UVs, Triangles, &Material, false);
	}

	/** 각 파편이 뻗는 벡터에 높이 차를 둔다. 공통 중력으로 떨어지므로 높이 솟은 파편이 오래 남는다. */
	UStaticMesh* MakeMeteorShards(UMaterialInterface& Material)
	{
		TArray<FVector3f> Points;
		TArray<FVector2f> UVs;
		TArray<int32> Triangles;
		FRandomStream Rng(22702);
		for (int32 I = 0; I < 78; ++I)
		{
			const float Angle = 2.399963f * I + Rng.FRandRange(-.21f, .21f);
			const FVector3f Out(FMath::Cos(Angle), FMath::Sin(Angle), 0.f);
			const FVector3f Side(-Out.Y, Out.X, 0.f);
			const float Distance = Rng.FRandRange(104.f, 351.f);
			const float Height = Rng.FRandRange(55.f, 296.f);
			const bool bChip = I % 3 == 0;
			const float Length = bChip ? Rng.FRandRange(7.f, 14.f) : Rng.FRandRange(13.f, 31.f);
			const float Width = bChip ? Rng.FRandRange(3.f, 8.f) : Rng.FRandRange(.9f, 2.2f);
			const FVector3f Center = Out * Distance + FVector3f(0.f, 0.f, Height);
			const FVector3f Along = Length * Center.GetSafeNormal();
			const FVector3f Up = (Side ^ Along).GetSafeNormal() * Width;
			const int32 N = Points.Num();
			// 두께가 있는 뾰족한 파편. UV의 V는 잔불의 밝기와 식는 시간이다.
			const float Seed = Rng.FRandRange(.04f, .99f);
			Points.Add(Center + Along);
			Points.Add(Center - Along);
			Points.Add(Center - Side * Width + Up * .46f);
			Points.Add(Center + Side * Width + Up * .7f);
			Points.Add(Center - Up);
			UVs.Append({FVector2f(1.f, Seed), FVector2f(0.f, Seed), FVector2f(.66f, Seed),
				FVector2f(.59f, Seed + .008f), FVector2f(.52f, Seed - .011f)});
			Triangles.Append({N, N+2, N+3, N, N+3, N+4, N, N+4, N+2, N+1, N+3, N+2, N+1, N+4, N+3, N+1, N+2, N+4});
		}
		return MmoMeshBuilder::Create(TEXT("/Game/Effects/SM_MeteorShards"), Points, UVs, Triangles, &Material, false);
	}

	bool BuildMeteorImpact(FMmoCueRow& Hit)
	{
		const FMmoFxLayer* Glow = Hit.Layers.FindByPredicate([](const FMmoFxLayer& Layer)
		{
			return Layer.Material.ToSoftObjectPath().GetAssetName() == TEXT("MI_Fx_light_01") &&
				Layer.Mesh.ToSoftObjectPath().GetAssetName() == TEXT("Plane");
		});
		if (!Glow)
		{
			UE_LOG(LogMmoCreateEffectAssets, Error, TEXT("Missing the meteor impact light"));
			return false;
		}
		UMaterial* Cinder = MakeStreakMaterial(TEXT("M_MeteorShards"), TEXT(
			"float u = saturate(UV.x), heat = .36+.64*UV.y;\n"
			"float life = 1.-smoothstep(.29+.28*UV.y,.63+.37*UV.y,Phase);\n"
			"float3 ember = lerp(float3(.64,.046,.002), Tint, saturate(life*heat));\n"
			"float3 flare = float3(1.,.88,.45)*smoothstep(.63,1.,u)*life;\n"
			"return Power*life*(.17+u*u*1.82)*(ember+flare);"));
		// 반경 4m 안에서 충격파가 먼저 퍼진다. 느린 흐름과 잘게 타는 불씨에 같은 노이즈를 서로 다른 축척으로 쓴다.
		UTexture2D* Noise = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Effects/Textures/noise.noise"));
		if (!Noise)
		{
			return false;
		}
		UMaterial* Scorch = MakeStreakMaterial(TEXT("M_MeteorWash"), TEXT(
			"float2 p = UV*2.-1.;\n"
			"float r = length(p);\n"
			"float3 broad = Texture2DSample(Noise,NoiseSampler,UV*1.24).rgb;\n"
			"float2 q = p+(broad.xy-.25)*.092;\n"
			"float3 flecks = Texture2DSample(Noise,NoiseSampler,3.9*q).rgb;\n"
			"float grit = saturate(flecks.r+flecks.g*.62+broad.z*.44);\n"
			"float radial = length(q)+.017*(grit-.5);\n"
			"float reach = saturate(Phase*3.67);\n"
			"float d = radial - (.12+.85*reach*(2.-reach));\n"
			"float band = exp2(-1100.*d*d)+.25*exp2(-97.*d*d);\n"
			"float shock = band*(1.-smoothstep(.06,.28,Phase))*(.13+1.07*grit*grit);\n"
			"float dust = smoothstep(.47,.84,flecks.b+.25*broad.g)*smoothstep(.12,.73,grit);\n"
			"float cooling = (1.-smoothstep(.19,.86,radial))*(1.-smoothstep(.16,.83,Phase+.17*grit));\n"
			"float glow = cooling*(1.-smoothstep(-.09,.04,d))*(.055+.16*grit*grit+3.24*dust);\n"
			"return Power*(1.-smoothstep(.88,1.,r))*(Tint*shock+float3(4.57,.55,.018)*glow);"), 0.f, false, BLEND_Additive, Noise);
		if (!Cinder || !Scorch)
		{
			return false;
		}
		FMmoFxLayer Flash = *Glow;
		Flash.StartScale = FVector(1.58, 1.58, 1.);
		Flash.EndScale = FVector(4.6, 4.6, 1.);
		Flash.Duration = .18f;
		Flash.Delay = 0.f;
		Flash.FadeIn = .015f;
		Flash.FadeOut = .135f;
		FMmoFxLayer Chips;
		Chips.Material = Cinder;
		Chips.Mesh = MakeMeteorShards(*Cinder);
		if (Chips.Mesh.IsNull())
		{
			return false;
		}
		Chips.Color = FLinearColor(8.2f, 1.78f, .118f);
		Chips.From.Z = -38.;
		Chips.To.Z = -414.;
		Chips.StartScale = FVector(.125);
		Chips.Duration = .69f;
		Chips.FadeIn = .021f;
		Chips.FadeOut = .28f;
		FMmoFxLayer Wave;
		Wave.Material = Scorch;
		Wave.Mesh = Flash.Mesh;
		Wave.Color = FLinearColor(4.38f, 1.13f, .12f);
		Wave.From.Z = Wave.To.Z = -96.;
		Wave.StartScale = Wave.EndScale = FVector(8., 8., 1.);
		Wave.bGround = true;
		Wave.Duration = 1.26f;
		Wave.FadeIn = .028f;
		Wave.FadeOut = .53f;
		Hit.Layers = { Flash, Chips, Wave };
		Hit.Light.Delay = 0.f;
		Hit.Light.Intensity = 19.f;
		Hit.Light.Duration = .65f;
		return true;
	}

	bool RefineMeteor(UMmoCues& Cues)
	{
		FMmoCueRow* Hit = Cues.Rows.FindByPredicate([](const FMmoCueRow& Item)
		{
			return Item.Cue == EMmoCue::SkillHit && Item.Kind == 0 && Item.Key == 202;
		});
		if (!Hit || !BuildMeteorImpact(*Hit))
		{
			return false;
		}
		UMaterial* Coal = MakeStreakMaterial(TEXT("M_MeteorRock"), TEXT(
			"float u = saturate(UV.x), v = UV.y;\n"
			"float fleck = .5+.5*sin(71.*u+402.*v)*cos(59.*u-153.*v);\n"
			"float hot = .53+.32*sin(31.*v+5.*u)+.15*cos(72.*v+Phase*8.);\n"
			"float crack = smoothstep(.69+.17*fleck,.99,u);\n"
			"float3 stone = float3(.052,.028,.023)*(.35+2.*fleck+.55*sin(v*16.));\n"
			"return stone + Power*(Tint*(.23*hot*hot+crack*(.3+1.43*hot)) + float3(1.,.8,.11)*smoothstep(.92,1.,u)*hot);"), 0.f, false, BLEND_Opaque);
		UMaterial* Ember = MakeStreakMaterial(TEXT("M_MeteorPlume"), TEXT(
			"float t = saturate(UV.x - (UV.x>1.5?2.:0.));\n"
			"float seed = floor(UV.y*.25), v = UV.y-seed*4.-1.;\n"
			"float wave = 19.*t-Phase*37.+seed*2.;\n"
			"float shell = saturate(1.-abs(v+.21*sin(wave)*t));\n"
			"float fire = (.66+.31*sin(wave+3.*v))*(1.-t)*smoothstep(0.,.18,t);\n"
			"float spark = exp2(-110.*(t-frac(seed*.38+Phase*2.4))*(t-frac(seed*.38+Phase*2.4)));\n"
			"float burn = UV.x<1.5 ? fire : (spark+.07)*sin(3.14159*t);\n"
			"return Power*burn*shell*(Tint*(.89+.28*shell)+float3(.55,.85,.34)*shell*shell);"));
		if (!Coal || !Ember)
		{
			return false;
		}
		FMmoFxLayer Rock;
		Rock.Mesh = MakeMeteorRock(*Coal);
		Rock.Material = Coal;
		Rock.Color = FLinearColor(4.2f, .53f, .028f);
		Rock.From = FVector(-136., 0., 465.);
		Rock.To = FVector(0., 0., -41.);
		Rock.StartScale = FVector(.02);
		Rock.EndScale = FVector(1.32);
		Rock.Spin = 232.f;
		Rock.Duration = .49f;
		Rock.FadeIn = .08f;
		Rock.FadeOut = .015f;
		FMmoFxLayer Plume = Rock;
		Plume.Mesh = MakeMeteorPlume(*Ember);
		Plume.Material = Ember;
		Plume.Rotation = FRotator(15., 0., 0.);
		Plume.Spin = 0.f;
		Plume.Color = FLinearColor(5.7f, 1.04f, .036f);
		if (Rock.Mesh.IsNull() || Plume.Mesh.IsNull())
		{
			return false;
		}
		Cues.Rows.RemoveAll([](const FMmoCueRow& Row) { return Row.Cue == EMmoCue::SkillApproach && Row.Key == 202; });
		FMmoCueRow& Fall = Cues.Rows.AddDefaulted_GetRef();
		Fall.Cue = EMmoCue::SkillApproach;
		Fall.Key = 202;
		Fall.Layers = { Rock, Plume };
		return true;
	}

	/** 중심부와 그 주위를 감는 세 가닥을 한 메시로 그린다. Phase는 비행 거리(m)다. */
	UMaterial* MakeBoltMaterial()
	{
		return MakeStreakMaterial(TEXT("M_ArcFlight"), TEXT(
			"float id = floor(UV.y * .5);\n"
			"float v = abs(UV.y - id*2.-.5)*2.;\n"
			"float u = UV.x;\n"
			// 마법사의 푸른 구체에만 가는 청록 초승달을 두른다. 다른 지팡이의 비행색은 유지한다.
			"float blue = step(4.,Tint.b);\n"
			"float3 white = lerp(float3(1.8,1.9,1.75),float3(.19,1.56,2.51),blue);\n"
			"if (id == 2.) {\n"
			"    float r = u*u + v*v;\n"
			"    float ring = exp2(-392.*(r-.139)*(r-.139))*blue;\n"
			"    float flare = ring*saturate(.48+.48*cos(7.*u-5.*v+Phase*4.));\n"
			"    float3 hot=white+Tint+blue*float3(2.6,2.3,1.45);\n"
			"    return Power*(hot*exp2(-r*(61.+blue*17.))+Tint*(.23-.09*blue)*exp2(-r*6.)+float3(.04,3.1,5.3)*flare);\n"
			"}\n"
			"float born = smoothstep(-.18,.03,Phase-u*1.44);\n"
			"float tail = 1.-smoothstep(0.,1.,saturate(u));\n"
			"float pulse = .82+.18*sin(13.*u + Phase*2.7 + id*1.7);\n"
			"if (id < 2.) {\n"
			"    float core = exp2(-u*u*390.-v*v*48.);\n"
			"    float body = exp2(-u*u*55.-v*v*6.);\n"
			"    float k = v / (.18 + .72*tail);\n"
			"    float wake = smoothstep(-.075,.05,u) * tail * tail;\n"
			"    return Power*born*((Tint + white)*core + Tint*(.39*body + wake*(.52*exp2(-k*k*42.) + .11*exp2(-k*k*4.))*pulse));\n"
			"}\n"
			"float knots = pow(saturate(.5+.5*sin(38.*u+Phase*3.+id*4.5)),6.);\n"
			"float strand = smoothstep(-.02,.15,u)*tail * (1.-smoothstep(.1,1.,v));\n"
			"return Power*born*strand*pulse*(Tint*(.67+knots) + white*knots*.48);"));
	}

	UStaticMesh* MakeBolt(UMaterial& Material)
	{
		TArray<FVector3f> Points;
		TArray<FVector2f> UVs;
		TArray<int32> Triangles;
		// 진행 방향은 +X, UV의 첫 값은 꼬리까지의 거리 비율이다. 정면 원판은 옆면 두 장의 빈틈을 채운다.
		for (int32 Band = 0; Band < 6; ++Band)
		{
			const int32 Parts = Band < 3 ? 1 : 16;
			for (int32 Step = 0; Step <= Parts; ++Step)
			{
				const float U = static_cast<float>(Step) / Parts;
				const float Angle = (Band - 3) * UE_TWO_PI / 3.f + U * 7.8f;
				const FVector3f Ray(0.f, FMath::Sin(Angle), FMath::Cos(Angle));
				const FVector3f Tangent(0.f, Ray.Z, -Ray.Y);
				for (int32 Edge = 0; Edge <= 1; ++Edge)
				{
					const float Side = Edge * 2.f - 1.f;
					float Along = U;
					FVector3f P;
					if (Band < 2)
					{
						Along = FMath::Lerp(-.19f, 1.f, U);
						P = FVector3f(-144.f * Along, Band == 0 ? 26.f * Side : 0.f, Band == 1 ? 26.f * Side : 0.f);
					}
					else if (Band == 2)
					{
						Along = U * 2.f - 1.f;
						P = FVector3f(0.f, Along * 26.f, Side * 26.f);
					}
					else
					{
						const float Radius = (2.2f + 9.f * FMath::Sin(U * UE_PI)) * (1.f - U * .48f);
						P = FVector3f(-144.f * U, 0.f, 0.f) + Ray * Radius + (Ray + Tangent) * (Side * (1.65f - U));
					}
					Points.Add(P);
					UVs.Add(FVector2f(Along, Band * 2.f + Edge));
				}
				if (Step)
				{
					const int32 N = Points.Num() - 4;
					Triangles.Append({N,N+1,N+2, N+2,N+1,N+3});
				}
			}
		}
		return MmoMeshBuilder::Create(TEXT("/Game/Effects/SM_ArcFlight"), Points, UVs, Triangles, &Material, false);
	}

	/** 지팡이의 수정 주위로 흩어진 빛이 모인 뒤 번쩍인다. 입자마다 도착 시점과 곡률을 달리한다. */
	UMaterial* MakeFocusMaterial()
	{
		return MakeStreakMaterial(TEXT("M_SpellFocus"), TEXT(
			"float id = floor(UV.y*.5);\n"
			"float x = UV.x, y = UV.y-id*2.-.5;\n"
			"float gain = smoothstep(.02,.68,Phase);\n"
			"float blue = step(4.,Tint.b);\n"
			"float burst = exp2(-150.*(Phase-.78)*(Phase-.78));\n"
			"float3 white = float3(1.6,1.53,1.21);\n"
			"if (id < 3.) {\n"
			"    float2 p = float2(x-.5,y)*2.;\n"
			"    float r2 = dot(p,p);\n"
			"    float core = exp2(-r2*104.);\n"
			"    float aura = exp2(-r2*6.);\n"
			"    float rays = exp2(-abs(p.x*p.y)*124.-r2*4.);\n"
			// 지팡이 수정의 중심에 빛이 수렴하도록 점점 좁아지는 궤도를 쓴다.
			"    float radius = lerp(.57,.145,gain);\n"
			"    float orbit = exp2(-590.*(r2-radius*radius)*(r2-radius*radius));\n"
			"    float glints = saturate(.58+.53*sin(18.*p.x-12.*p.y+Phase*8.));\n"
			"    float3 arc = blue*float3(.006,.58,2.73)*orbit*glints*gain*(1.-burst);\n"
			"    return Power * ((Tint+white)*core*(.11+.19*gain+.8*burst) + Tint*(aura*(.021+.105*gain) + rays*.45*burst)+arc);\n"
			"}\n"
			"float t = Phase*1.43-.30*frac(id*.618);\n"
			"float s = t-x;\n"
			"float spark = exp2(-s*s*256.-y*y*18.);\n"
			"float tail = smoothstep(-.34,0.,s)*(1.-smoothstep(0.,.04,s))*exp2(-y*y*9.);\n"
			"return Power*gain*(.4*tail*Tint+1.2*spark*(Tint+white));"), 13.f);
	}

	UStaticMesh* MakeFocus(UMaterial& Material)
	{
		TArray<FVector3f> Points;
		TArray<FVector2f> UVs;
		TArray<int32> Triangles;
		for (int32 Band = 0; Band < 15; ++Band)
		{
			const int32 Parts = Band < 3 ? 1 : 6;
			for (int32 Step = 0; Step <= Parts; ++Step)
			{
				const float T = static_cast<float>(Step) / Parts;
				const float U = (T - .5f) * 74.f;
				const float Angle = Band * 2.4f + T * T * (Band % 2 ? .91f : -.55f);
				const float Slope = Band % 5 * .38f - .76f;
				const FVector3f Inward(FMath::Sin(Angle), FMath::Cos(Angle), Slope);
				const FVector3f Width(Inward.Y, -Inward.X, Band % 2 ? -.78f : .64f);
				for (int32 Edge = 0; Edge < 2; ++Edge)
				{
					const float Side = Edge * 2.f - 1.f;
					const float V = Side * 37.f;
					if (Band < 3)
					{
						Points.Add(Band == 0 ? FVector3f(U, V, 0.f) : Band == 1 ? FVector3f(U, 0.f, V) : FVector3f(0.f, U, V));
					}
					else
					{
						Points.Add(Inward * (6.f + (1.f - T) * (35.f + 6.f * (Band % 4))) + Width * (1.55f * Side));
					}
					UVs.Add(FVector2f(T, Band * 2.f + Edge));
				}
				if (Step)
				{
					const int32 N = Points.Num() - 4;
					Triangles.Append({N, N+1, N+2, N+2, N+1, N+3});
				}
			}
		}
		return MmoMeshBuilder::Create(TEXT("/Game/Effects/SM_SpellFocus"), Points, UVs, Triangles, &Material, false);
	}

	/** 깃에서 뒤로 갈수록 가늘어지는 교차 띠의 UV를 읽는다. Phase는 화살의 비행 거리(m)다. */
	UMaterial* MakeArrowMaterial()
	{
		return MakeStreakMaterial(TEXT("M_ArrowWake"), TEXT(
			"float u = saturate((1.-UV.x)/.56);\n"
			"float v = saturate((.9-UV.y)/.76);\n"
			"float skill = saturate((Power-1.)*1.5);\n"
			"float flicker = .5+.5*cos(u*21.-Phase*2.4);\n"
			"float w = lerp(.36,.21,u) * (1.+.15*flicker);\n"
			"float core = exp2(-v*v*3.6/(w*w));\n"
			"float aura = exp2(-v*v*4.5)*(1.-smoothstep(.68,.98,v));\n"
			"float peak = .47+.14*cos(u*9.-Phase*1.9);\n"
			"float filament = exp2(-180.*(v-peak)*(v-peak));\n"
			"float sparks = pow(saturate(.5+.5*cos(u*44.-Phase*5.)),9.);\n"
			"float fade = (1.-u) * (1.-smoothstep(.6,1.,u)) * smoothstep(0.,.06,u);\n"
			"float3 spine = Tint*(core*1.22 + aura*.09) + float3(2.66,1.67,.56)*core;\n"
			"float3 trim = lerp(Tint,float3(.5,3.15,2.1),skill)*filament*(.08+.26*skill+sparks*.53);\n"
			// 빛의 중심과 바깥쪽 잎맥을 분리해 밝은 흙길 위에서도 깃의 방향을 읽을 수 있게 한다.
			"float arc = .76-.49*u+.07*sin(11.*u-2.*Phase);\n"
			"float leaf = exp2(-137.*(v-arc)*(v-arc))*(.21+sparks)*skill;\n"
			"float3 green = float3(.024,2.79,1.55)*leaf;\n"
			// 시위에서 나온 밝은 심 옆에 짧은 감쇠 띠를 둔다. 화살 자체가 지나간 뒤에는 함께 사라진다.
			"float shoulder=exp2(-64.*(v-.28)*(v-.28));\n"
			"float3 light=spine*(1.-.24*skill)+trim*(1.+.73*skill)+green;\n"
			"return float4(Power*fade*light,saturate(Power*fade*(.38*shoulder+.16*aura)));"), 0.f, false, BLEND_AlphaComposite);
	}

	// 마법사의 기존 발광탄과 같은 메시·재질을 쓴다. 긴 주문은 지면 문양과 수정을 따로 움직인다.
	bool RefineCasting(UMmoCues& Cues)
	{
		const auto* Base = Cues.Find(EMmoCue::SpellFocus, UMmoEntityVisuals::PlayerKind(), UMmoEntityVisuals::MageKey());
		if (!Base || Base->Layers.Num() != 1)
		{
			return false;
		}
		const FMmoFxLayer Light = Base->Layers[0];
		Cues.Rows.RemoveAll([](const FMmoCueRow& Row) { return Row.Cue == EMmoCue::SpellFocus && Row.Kind == 0 && Row.Key > 0; });
		const auto Color = [&](int32 Spell, FLinearColor Tint, double Size)
		{
			FMmoCueRow& Row = Cues.Rows.AddDefaulted_GetRef();
			Row.Cue = EMmoCue::SpellFocus;
			Row.Key = Spell;
			FMmoFxLayer& Jewel = Row.Layers.Add_GetRef(Light);
			Jewel.Color = Tint;
			Jewel.StartScale = FVector(Size * .46);
			Jewel.EndScale = FVector(Size);
			Jewel.Spin = 53.f;
		};
		Color(202, FLinearColor(4.58f, .65f, .17f), 1.);
		Color(203, FLinearColor(.46f, 3.7f, 1.48f), .93);
		Color(205, FLinearColor(6.6f, 1.29f, .14f), 1.18);
		Color(206, FLinearColor(.34f, 3.73f, 3.56f), 1.06);
		return true;
	}

	bool RefineProjectiles(UMmoCues& Cues)
	{
		UMaterial* Material = MakeBoltMaterial();
		UStaticMesh* Shape = Material ? MakeBolt(*Material) : nullptr;
		UMaterial* FocusMaterial = MakeFocusMaterial();
		UStaticMesh* Focus = FocusMaterial ? MakeFocus(*FocusMaterial) : nullptr;
		if (!Shape || !Focus || !MakeArrowMaterial())
		{
			return false;
		}
		Cues.Rows.RemoveAll([](const FMmoCueRow& Row) { return Row.Cue == EMmoCue::SpellFocus; });
		// 개별 발사체는 공격자 종류와 템플릿으로 구별한다. 화살은 표현 표의 메시와 전용 잔상을 우선한다.
		const auto Set = [&](int32 Kind, int32 Key, FLinearColor Color)
		{
			FMmoCueRow* Row = Cues.Rows.FindByPredicate([&](const FMmoCueRow& Item)
			{
				return Item.Cue == EMmoCue::Projectile && Item.Kind == Kind && Item.Key == Key;
			});
			if (!Row)
			{
				Row = &Cues.Rows.AddDefaulted_GetRef();
				Row->Cue = EMmoCue::Projectile;
				Row->Kind = Kind;
				Row->Key = Key;
			}
			Row->Effect.Reset();
			Row->Layers.Reset();
			FMmoFxLayer& Layer = Row->Layers.AddDefaulted_GetRef();
			Layer.Mesh = Shape;
			Layer.Material = Material;
			Layer.Color = Color;
			if (Key)
			{
				FMmoCueRow& Gathering = Cues.Rows.AddDefaulted_GetRef();
				Gathering.Cue = EMmoCue::SpellFocus;
				Gathering.Kind = Kind;
				Gathering.Key = Key;
				FMmoFxLayer& Rays = Gathering.Layers.AddDefaulted_GetRef();
				Rays.Mesh = Focus;
				Rays.Material = FocusMaterial;
				Rays.Color = Color;
				Rays.bHold = true;
				Rays.Duration = .05f;
				Rays.FadeIn = .08f;
				Rays.FadeOut = .095f;
				Rays.Rotation.Yaw = 14.f;
				Rays.Spin = 74.f;
			}
		};
		const int32 Monster = UMmoEntityVisuals::MonsterKind();
		Set(0, 0, FLinearColor(3.4f, 1.42f, .54f));
		Set(Monster, 0, FLinearColor(4.8f, .85f, .19f));
		Set(Monster, 22, FLinearColor(5.2f, .26f, 1.33f));
		Set(Monster, 23, FLinearColor(1.76f, 4.5f, .29f));
		Set(UMmoEntityVisuals::PlayerKind(), UMmoEntityVisuals::MageKey(), FLinearColor(.39f, 2.3f, 6.3f));
		return RefineCasting(Cues);
	}


	/** 반사된 파편과 가느다란 빛을 한 번에 그린다. UV의 Y를 두 칸씩 나눠 파편 번호를 담는다. */
	UMaterial* MakeChipMaterial()
	{
		// 빛은 머리에서 집중되고, 속도가 줄수록 꼬리가 짧아진다. 가는 선은 한 픽셀 부근에서 부드럽게 처리한다.
		return MakeStreakMaterial(TEXT("M_HitSplinters"), TEXT(
			"float id = floor(UV.y * .5);\n"
			"float v = abs(UV.y - id * 2.0 - .5) * 2.0;\n"
			"float u = saturate(UV.x);\n"
			"float seed = frac(id * .6180339 + .21);\n"
			"float age = Phase * (1.0 + seed * .72);\n"
			"float x = (u - .78) / max(.16, 1.0 - age * .92);\n"
			"float thin = clamp(fwidth(v), .08, .8);\n"
			"float head = exp2(-x*x*58.0 - v*v*5.5);\n"
			"float tail = smoothstep(-.78, -.05, x) * (1.-smoothstep(-.02, .22, x));\n"
			"tail *= 1.0 - smoothstep(.18 - thin, .47 + thin, v);\n"
			"float glow = exp2(-x*x*7.5 - v*v*3.) * (1.0 - v*.76);\n"
			"float life = (1.-smoothstep(.3, 1., age)) * (.7 + .3 * seed);\n"
			"return Power * life * (Tint * (glow*.11 + tail*1.36) + (Tint*1.23 + 1.65) * head);"));
	}

	UStaticMesh* MakeChips(UMaterial& Material)
	{
		TArray<FVector3f> Positions;
		TArray<FVector2f> UVs;
		TArray<int32> Triangles;
		FRandomStream Stream(52678);
		for (int32 Index = 0; Index < 22; ++Index)
		{
			// 공격자는 -X 쪽이다. 표면에서 되튀는 긴 조각과 옆으로 흩어지는 짧은 조각을 섞는다.
			const float Angle = Index * 2.39996f;
			const FVector3f Ray = FVector3f(Stream.FRandRange(-1.28f, .31f), FMath::Sin(Angle), .32f + FMath::Cos(Angle)).GetSafeNormal();
			const FVector3f Side = FVector3f::CrossProduct(Ray, FVector3f(.23f, .62f, 1.f)).GetSafeNormal();
			const float Radius = Stream.FRandRange(51.f, 143.f);
			const float Width = Stream.FRandRange(1.5f, 4.1f);
			const float Length = Index % 3 == 0 ? 54.f : Stream.FRandRange(11.f, 29.f);
			// 교차하는 두 장의 폭을 좁게 잡아 앞과 옆에서 모두 얇게 보이게 한다.
			for (const FVector3f& Cross : { Side, FVector3f::CrossProduct(Side, Ray) })
			{
				const int32 Start = Positions.Num();
				for (const FVector2f& P : { FVector2f(0,0), FVector2f(1,0), FVector2f(1,1), FVector2f(0,1) })
				{
					Positions.Add(Ray * (Radius - (1.f - P.X) * Length) + Cross * ((P.Y * 2.f - 1.f) * Width));
					UVs.Add(FVector2f(P.X, Index * 2.f + P.Y));
				}
				Triangles.Append({Start, Start+1, Start+2, Start, Start+2, Start+3});
			}
		}
		return MmoMeshBuilder::Create(TEXT("/Game/Effects/SM_HitSplinters"), Positions, UVs, Triangles, &Material, false);
	}

	/** 단면의 중심은 밝고 가장자리는 푸르게 식는 균열. U는 중심부터의 거리, V는 균열 너비다. */
	bool RefineQuake(UMmoCues& Cues)
	{
		FMmoCueRow* Row = Cues.Rows.FindByPredicate([](const FMmoCueRow& Item)
		{
			return Item.Cue == EMmoCue::SkillHit && Item.Kind == 0 && Item.Key == 901;
		});
		if (!Row)
		{
			return false;
		}
		UMaterial* Material = MakeStreakMaterial(TEXT("M_SeismicScar"), TEXT(
			"float age = Phase - UV.x * (.13 + .24 * UV.x);\n"
			"float edge = abs(2. * UV.y - 1.);\n"
			"float aa = clamp(fwidth(edge), .03, .45);\n"
			"float vein = 1. - smoothstep(.065 - aa, .17 + aa, edge);\n"
			"float glow = exp2(-5.5 * edge * edge) * (1. - edge);\n"
			"float front = exp2(-155. * (age - .045) * (age - .045));\n"
			"float fade = smoothstep(-.045, .015, age) * (1. - smoothstep(.07, .72, age));\n"
			"return Power * fade * (Tint * (.41 * glow + .62 * vein) + front * (Tint + 1.) * (.64 * vein + .47 * glow));"));
		if (!Material)
		{
			return false;
		}
		TArray<FVector3f> Points;
		TArray<FVector2f> UVs;
		TArray<int32> Triangles;
		FRandomStream Detail(901);
		// 본줄기와 안쪽에서 갈라지는 잔가지를 한 메시로 그린다. 양 끝을 포함해 판정 반경 5 m 안에 둔다.
		const auto Crack = [&](FVector3f Start, float Angle, float Length, float Width, int32 Steps)
		{
			const FVector3f Along(FMath::Cos(Angle), FMath::Sin(Angle), 0.f);
			const FVector3f Across(-Along.Y, Along.X, 0.f);
			FVector3f Fork = Start;
			for (int32 I = 0; I <= Steps; ++I)
			{
				const float T = static_cast<float>(I) / Steps;
				const float Shift = I ? Detail.FRandRange(-.52f, .52f) * Length / Steps : 0.f;
				const FVector3f Center = Start + Along * (T * Length) + Across * Shift;
				if (I == Steps / 2)
				{
					Fork = Center;
				}
				const FVector3f Offset = Across * (Width * (1.04f - T));
				const int32 N = Points.Num();
				Points.Add(Center - Offset);
				Points.Add(Center + Offset);
				const float Distance = Center.Size() / 500.f;
				UVs.Add(FVector2f(Distance, 0.f));
				UVs.Add(FVector2f(Distance, 1.f));
				if (I)
				{
					Triangles.Append({N-2, N, N+1, N-2, N+1, N-1});
				}
			}
			return Fork;
		};
		for (int32 I = 0; I < 15; ++I)
		{
			const float Angle = (I + Detail.FRandRange(-.23f, .23f)) * UE_TWO_PI / 15.f;
			const float Length = I % 2 ? Detail.FRandRange(290.f, 387.f) : Detail.FRandRange(428.f, 474.f);
			const FVector3f Fork = Crack(FVector3f::ZeroVector, Angle, Length, 17.f, 10);
			Crack(Fork, Angle + (I % 3 ? .63f : -.72f), Detail.FRandRange(78.f, 163.f), 8.f, 5);
		}
		UStaticMesh* Mesh = MmoMeshBuilder::Create(TEXT("/Game/Effects/SM_SeismicScar"), Points, UVs, Triangles, Material, false);
		if (!Mesh)
		{
			return false;
		}
		Row->Layers.RemoveAll([](const FMmoFxLayer& Layer)
		{
			return Layer.Mesh.ToSoftObjectPath().GetAssetName() == TEXT("SM_SeismicScar");
		});
		FMmoFxLayer& Scar = Row->Layers.AddDefaulted_GetRef();
		Scar.Mesh = Mesh;
		Scar.Material = Material;
		Scar.Color = FLinearColor(.48f, 3.2f, 5.0f);
		Scar.bGround = true;
		Scar.From = Scar.To = FVector(0., 0., -94.);
		Scar.Duration = .69f;
		Scar.FadeIn = .014f;
		Scar.FadeOut = .28f;
		return true;
	}

	/** 타격이 확정된 줄만 다룬다. 발사·시전·광역 예고의 시점과 범위는 건드리지 않는다. */
	bool RefineSword(UMmoCues& Cues)
	{
		UMaterial* Light = MakeStreakMaterial(TEXT("M_SwordWake"), TEXT(
			"float u = saturate(UV.x), v = saturate(UV.y);\n"
			"float tail = (1.-u)*(1.-.39*u);\n"
			"float cut = smoothstep(.075,.72,v)*(1.-smoothstep(.83,1.,v));\n"
			"float outer = exp2(-1820.*(v-.957)*(v-.957));\n"
			"float wire = exp2(-3900.*(v-.667)*(v-.667)) + .6*exp2(-1240.*(v-.37)*(v-.37));\n"
			"float grain = .72 + .28*sin(v*79.+u*2.4)*sin(v*41.-u*2.8);\n"
			"float ember = saturate(.48+.52*cos(49.*u+v*17.));\n"
			// 검끝을 따르는 백금색 날과 안쪽의 붉은 기운은 서로 다른 속도로 사라진다.
			"float star = exp2(-118.*(v-.874)*(v-.874))*smoothstep(.13,.76,ember);\n"
			"float span = 1.-smoothstep(.18,.91,u);\n"
			"float3 edge = float3(9.8,6.3,2.55)*outer*(.86+.62*span);\n"
			"float3 veil = Tint*(cut*(.12+.24*grain)+.44*wire*ember+.13*star);\n"
			// 밝은 흙과 눈 위에서도 검끝이 지나간 궤적의 안쪽은 얇게 그늘진다.
			"float bevel = exp2(-455.*(v-.90)*(v-.90));\n"
			"float3 light = veil + edge + float3(1.56,.88,.31)*span*wire;\n"
			"return Power*tail*float4(light,.43*bevel+.24*cut);"), 0.f, true, BLEND_AlphaComposite);
		if (!Light)
		{
			return false;
		}
		// 기본 띠의 범위에 머리 위와 허리 아래의 자세까지 넣는다. 위치 변화는 정점 단계에서만 계산한다.
		TArray<FVector3f> Points;
		TArray<FVector2f> UVs;
		TArray<int32> Triangles;
		for (int32 I = 0; I <= 16; ++I)
		{
			const float U = I / 16.f;
			for (float V : {0.f, 1.f})
			{
				Points.Emplace((U-.5f)*400.f, (V-.5f)*400.f, (V-.5f)*360.f);
				UVs.Emplace(U, V);
			}
			if (I)
			{
				const int32 N = I * 2 - 2;
				Triangles.Append({ N, N+1, N+2, N+2, N+1, N+3 });
			}
		}
		Cues.SwordWake = MmoMeshBuilder::Create(TEXT("/Game/Effects/SM_SwordWake"), Points, UVs, Triangles, Light, false);
		if (!Cues.SwordWake)
		{
			return false;
		}
		// 대상 중심의 고정 호를 겹치지 않는다. 타격점에서 흩어지는 불꽃과 스킬의 범위 효과는 남긴다.
		for (FMmoCueRow& Row : Cues.Rows)
		{
			if ((Row.Cue == EMmoCue::Hit && Row.Kind == UMmoEntityVisuals::PlayerKind() && Row.Key == UMmoEntityVisuals::KnightKey()) ||
				(Row.Cue == EMmoCue::SkillHit && (Row.Key == 101 || Row.Key == 105)))
			{
				Row.Layers.RemoveAll([](const FMmoFxLayer& Layer)
				{
					return Layer.Mesh.ToSoftObjectPath().GetAssetName() == TEXT("SM_FxArc");
				});
			}
		}
		return true;
	}

	/** 정령의 손끝에서 번진 빛이 위로 풀린다. 공용 타격의 소리와 메시를 공유한다. */
	bool RefineSpirit(UMmoCues& Cues)
	{
		const FMmoCueRow* Base = Cues.Find(EMmoCue::Hit, 0, 0);
		if (!Base || Base->Layers.Num() != 2 ||
			Base->Layers[1].Mesh.ToSoftObjectPath().GetAssetName() != TEXT("SM_HitSplinters"))
		{
			UE_LOG(LogMmoCreateEffectAssets, Error, TEXT("Rebuild the base impact with -ImpactOnly first"));
			return false;
		}
		FMmoCueRow Row = *Base;
		Row.Kind = UMmoEntityVisuals::SummonKind();
		FMmoFxLayer& Core = Row.Layers[0];
		Core.Color = FLinearColor(.44f, 3.85f, 3.36f);
		Core.StartScale = FVector(.31, .31, 1.);
		Core.EndScale = FVector(.95, .95, 1.);
		Core.Duration = .115f;
		Core.FadeOut = .095f;
		FMmoFxLayer& Fly = Row.Layers[1];
		Fly.Color = FLinearColor(.45f, 6.1f, 5.3f);
		Fly.Duration = .38f;
		Fly.FadeOut = .24f;
		// 공용 파편이 공격자(-X) 쪽으로 튀는 방향을 위로 세워 후드에 가리지 않게 한다.
		Fly.Rotation.Pitch = -38.;
		Fly.EndScale = FVector(.94, 1.12, 1.06);
		Fly.Spin = 58.f;
		Fly.From.Z = 7.;
		Fly.To.Z = 63.;
		Cues.Rows.RemoveAll([&Row](const FMmoCueRow& Current)
		{
			return Current.Cue == Row.Cue && Current.Kind == Row.Kind && Current.Key == Row.Key;
		});
		Cues.Rows.Add(MoveTemp(Row));
		return true;
	}

	bool RefineHits(UMmoCues& Cues)
	{
		UMaterial* Material = MakeChipMaterial();
		UStaticMesh* Chips = Material ? MakeChips(*Material) : nullptr;
		if (!Chips)
		{
			return false;
		}
		int32 Updated = 0;
		for (FMmoCueRow& Row : Cues.Rows)
		{
			if (Row.Cue != EMmoCue::Hit || Row.Layers.IsEmpty() || Row.Kind == UMmoEntityVisuals::SummonKind())
			{
				continue;
			}
			const bool bPlayer = Row.Kind == UMmoEntityVisuals::PlayerKind();
			const bool bMage = bPlayer && Row.Key == UMmoEntityVisuals::MageKey();
			const bool bArcher = bPlayer && Row.Key == UMmoEntityVisuals::ArcherKey();
			const bool bKnight = bPlayer && Row.Key == UMmoEntityVisuals::KnightKey();
			const FLinearColor Color = bMage ? FLinearColor(3.2f, 1.45f, 8.3f)
				: bArcher ? FLinearColor(2.55f, 5.2f, 2.35f)
				: bKnight ? FLinearColor(6.4f, 3.4f, 1.0f) : FLinearColor(3.3f, 1.1f, .35f);
			Row.Effect.Reset();
			Row.Layers.RemoveAll([](const FMmoFxLayer& Layer)
			{
				return Layer.Mesh.ToSoftObjectPath().GetAssetName() == TEXT("SM_HitSplinters");
			});
			FMmoFxLayer& Core = Row.Layers[0];
			Core.Color = bPlayer ? FLinearColor(1.55f, 1.31f, .93f) + Color * .79f
				: FLinearColor(.74f, .65f, .50f) + Color * .53f;
			Core.Duration = .135f;
			Core.FadeOut = .106f;
			Core.StartScale = FVector(.38, .38, 1.);
			Core.EndScale = bPlayer ? FVector(.94, .94, 1.) : FVector(1.18, 1.18, 1.);
			FMmoFxLayer& Fly = Row.Layers.AddDefaulted_GetRef();
			Fly.Mesh = Chips;
			Fly.Material = Material;
			Fly.Color = Color;
			Fly.Duration = bMage ? .465f : bPlayer ? .34f : .28f;
			Fly.FadeIn = .018f;
			Fly.FadeOut = Fly.Duration * .45f;
			Fly.StartScale = FVector(.14);
			Fly.EndScale = bMage ? FVector(.97, 1.12, 1.14) : bArcher ? FVector(1.10, .52, .61)
				: bKnight ? FVector(.70, 1.04, .67) : FVector(.57);
			Fly.To.Z = -490. * Fly.Duration * Fly.Duration;
			Fly.Rotation.Roll = bKnight ? 31. : bMage ? -20. : 0.;
			++Updated;
		}
		UE_LOG(LogMmoCreateEffectAssets, Display, TEXT("Updated %d impact cues"), Updated);
		return Updated >= 5 && RefineSpirit(Cues);
	}

	/**
	 * 휘두름의 호(105): 앞(+X)을 가운데로 Degrees만큼 도는 띠(안쪽 반지름 Inner, 바깥 0.5 m. 판처럼 지름 1 m라 크기가 지름 m).
	 * U는 도는 쪽(0 → 1, 위에서 볼 때 시계 방향), V는 안(0) → 바깥(1)이다.
	 */
	UStaticMesh* CreateArcMesh(UMaterialInterface* Material)
	{
		constexpr int32 Segments = 24;
		constexpr double Degrees = 180.0;
		constexpr double Inner = 0.55;
		TArray<FVector3f> Positions;
		TArray<FVector2f> UVs;
		TArray<int32> Triangles;
		for (int32 Index = 0; Index <= Segments; ++Index)
		{
			const double U = static_cast<double>(Index) / Segments;
			const double Angle = FMath::DegreesToRadians((U - 0.5) * Degrees);
			for (const double Radius : { Inner, 1.0 })
			{
				Positions.Add(FVector3f(FMath::Cos(Angle) * Radius * 50.0, FMath::Sin(Angle) * Radius * 50.0, 0.0));
				UVs.Add(FVector2f(U, Radius == 1.0 ? 1.0 : 0.0));
			}
			if (Index > 0)
			{
				const int32 A = (Index - 1) * 2;
				Triangles.Append({ A, A + 2, A + 1, A + 1, A + 2, A + 3 });
			}
		}
		return MmoMeshBuilder::Create(TEXT("/Game/Effects/SM_FxArc"), Positions, UVs, Triangles, Material, false);
	}

	/** 길이가 다른 섬광과 꼬리에서 떨어진 파편을 한 메시로 그린다. UV는 빛 텍스처의 중심을 따라 펼친다. */
	UStaticMesh* CreateImpactMesh(UMaterialInterface* Material)
	{
		TArray<FVector3f> Positions;
		TArray<FVector2f> UVs;
		TArray<int32> Triangles;
		FRandomStream Random(15731);
		for (int32 Index = 0; Index < 28; ++Index)
		{
			const float Angle = (Index + Random.FRandRange(-0.32f, 0.32f)) * 2.0f * PI / 28.0f;
			const float Rise = Random.FRandRange(-0.22f, 0.72f);
			const FVector3f Axis(FMath::Cos(Angle), FMath::Sin(Angle), Rise);
			const FVector3f Across(-Axis.Y, Axis.X, 0.0f);
			const float Reach = Random.FRandRange(25.0f, 49.0f);
			const float Width = Random.FRandRange(0.48f, 1.43f);
			const auto Shard = [&](float Start, float End, float HalfWidth)
			{
				const int32 Base = Positions.Num();
				const FVector3f Center = Axis * FMath::Lerp(Start, End, 0.64f);
				Positions.Append({ Axis * Start, Center - Across * HalfWidth, Axis * End, Center + Across * HalfWidth });
				UVs.Append({ FVector2f(0.21f, 0.5f), FVector2f(0.5f, 0.31f), FVector2f(0.68f, 0.5f), FVector2f(0.5f, 0.69f) });
				Triangles.Append({ Base, Base + 1, Base + 2, Base, Base + 2, Base + 3 });
			};
			Shard(Reach * Random.FRandRange(0.2f, 0.65f), Reach, Width);
			if (Index % 3 != 0)
			{
				Shard(Reach + 2.1f, Reach + Random.FRandRange(4.5f, 8.0f), Width * 0.67f);
			}
		}
		return MmoMeshBuilder::Create(TEXT("/Game/Effects/SM_FxImpact"), Positions, UVs, Triangles, Material, false);
	}

	/**
	 * 스킬마다 다른 연출(104). 모양 겹(M_Fx의 인스턴스를 입힌 엔진 도형)과 색을 입힌 파티클(템플릿의 복사본)로, 직업의 색(기사는 강철·금,
	 * 마법사는 원소)과 스킬의 모양(베기, 땅의 고리, 기둥, 방패, 떨어지는 운석, 시전의 마법진)을 나눈다. 부활과 레벨 업의 줄에도 겹을 더한다.
	 * 땅은 연출의 자리(가슴)에서 Z −98이다.
	 */
	bool AddSkillCues(UMmoCues& Cues, TFunctionRef<UTexture2D*(const TCHAR*)> SpriteOf, USoundBase* CastSound, USoundBase* HitSound, USoundBase* ReviveSound)
	{
		// 노이즈는 땅의 것(mmo/art/ground/noise.png. 세 채널이 서로 다른 타일 노이즈)을 같이 쓴다.
		UMaterial* Fx = CreateFxMaterial(SpriteOf(TEXT("circle_02")), ImportParticle(TEXT("noise"), TEXT("ground")));
		UMaterial* Tint = CreateTintedParticleMaterial(SpriteOf(TEXT("spark_01")));
		if (!Fx || !Tint)
		{
			return false;
		}

		bool bFailed = false;
		// Distort는 일렁임의 세기(UV), Wipe가 1이면 휘두름의 궤적이다(105).
		const auto Shape = [&](const TCHAR* Sprite, float PanV, float EdgeFade, float Fresnel, float Distort = 0.025f, float Wipe = 0.0f) -> TSoftObjectPtr<UMaterialInterface>
		{
			const FString Name = FString::Printf(TEXT("Fx/MI_Fx_%s%s%s%s"), Sprite, PanV != 0.0f ? TEXT("_Flow") : TEXT(""), Fresnel > 0.0f ? TEXT("_Rim") : TEXT(""),
				Wipe > 0.0f ? TEXT("_Trail") : TEXT(""));
			UTexture2D* Texture = SpriteOf(Sprite);
			UMaterialInstanceConstant* Instance = Texture ? CreateInstance(Name, Fx, [&](UMaterialInstanceConstant& Out)
			{
				Out.SetTextureParameterValueEditorOnly(FMaterialParameterInfo(TEXT("Sprite")), Texture);
				Out.SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("PanV")), PanV);
				Out.SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("EdgeFade")), EdgeFade);
				Out.SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("Fresnel")), Fresnel);
				Out.SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("Distort")), Distort);
				Out.SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("Wipe")), Wipe);
			}) : nullptr;
			bFailed |= !Instance;
			return Instance;
		};
		const auto Burst = [&](const TCHAR* System, const TCHAR* Template, const TCHAR* Sprite, const FLinearColor& Color) -> TSoftObjectPtr<UNiagaraSystem>
		{
			UTexture2D* Texture = SpriteOf(Sprite);
			UMaterialInstanceConstant* Instance = Texture ? CreateInstance(FString::Printf(TEXT("Fx/MI_%s"), System), Tint, [&](UMaterialInstanceConstant& Out)
			{
				Out.SetTextureParameterValueEditorOnly(FMaterialParameterInfo(TEXT("Sprite")), Texture);
				Out.SetVectorParameterValueEditorOnly(FMaterialParameterInfo(TEXT("Tint")), Color);
			}) : nullptr;
			UNiagaraSystem* Created = Instance ? CreateParticleSystem(System, Template, Instance) : nullptr;
			bFailed |= !Created;
			return Created;
		};

		const FLinearColor Steel(2.2f, 2.6f, 3.4f);
		const FLinearColor Gold(4.0f, 2.7f, 0.7f);
		const FLinearColor Shield(0.7f, 1.7f, 4.5f);
		const FLinearColor Blood(3.6f, 0.35f, 0.25f);
		const FLinearColor Fire(5.0f, 1.5f, 0.25f);
		const FLinearColor Arcane(2.4f, 0.9f, 5.0f);
		const FLinearColor Heal(1.0f, 4.0f, 1.2f);
		const FLinearColor Frost(1.0f, 2.6f, 5.0f);
		const FLinearColor Spirit(0.5f, 3.4f, 3.0f);
		const FLinearColor Dust(1.4f, 1.0f, 0.6f);

		const TSoftObjectPtr<UMaterialInterface> Ring = Shape(TEXT("circle_02"), 0.0f, 0.0f, 0.0f);
		const TSoftObjectPtr<UMaterialInterface> ThickRing = Shape(TEXT("circle_03"), 0.0f, 0.0f, 0.0f);
		const TSoftObjectPtr<UMaterialInterface> Disc = Shape(TEXT("circle_05"), 0.0f, 0.0f, 0.0f);
		const TSoftObjectPtr<UMaterialInterface> Glow = Shape(TEXT("light_01"), 0.0f, 0.0f, 0.0f);
		const TSoftObjectPtr<UMaterialInterface> RuneA = Shape(TEXT("magic_01"), 0.0f, 0.0f, 0.0f);
		const TSoftObjectPtr<UMaterialInterface> RuneB = Shape(TEXT("magic_02"), 0.0f, 0.0f, 0.0f);
		const TSoftObjectPtr<UMaterialInterface> Crescent = Shape(TEXT("slash_02"), 0.0f, 0.0f, 0.0f);
		const TSoftObjectPtr<UMaterialInterface> Arc = Shape(TEXT("slash_03"), 0.0f, 0.0f, 0.0f);
		const TSoftObjectPtr<UMaterialInterface> Swirl = Shape(TEXT("twirl_02"), 0.0f, 0.0f, 0.0f);
		const TSoftObjectPtr<UMaterialInterface> Star = Shape(TEXT("star_06"), 0.0f, 0.0f, 0.0f);
		const TSoftObjectPtr<UMaterialInterface> FlameFlow = Shape(TEXT("flame_01"), 1.4f, 1.0f, 0.0f, 0.07f);
		const TSoftObjectPtr<UMaterialInterface> MistFlow = Shape(TEXT("smoke_01"), 0.8f, 1.0f, 0.0f, 0.05f);
		const TSoftObjectPtr<UMaterialInterface> ShieldRim = Shape(TEXT("smoke_01"), 0.25f, 0.0f, 1.0f);

		const TSoftObjectPtr<UMaterialInterface> Trail = Shape(TEXT("smoke_01"), 0.0f, 0.0f, 0.0f, 0.02f, 1.0f);
		const TSoftObjectPtr<UStaticMesh> ArcMesh(Trail.Get() ? CreateArcMesh(Trail.Get()) : nullptr);
		const TSoftObjectPtr<UStaticMesh> ImpactMesh(Glow.Get() ? CreateImpactMesh(Glow.Get()) : nullptr);
		bFailed |= ArcMesh.IsNull() || ImpactMesh.IsNull();

		const TSoftObjectPtr<UNiagaraSystem> SteelSparks = Burst(TEXT("NS_Steel"), TEXT("RadialBurst"), TEXT("spark_01"), Steel);
		const TSoftObjectPtr<UNiagaraSystem> GoldStars = Burst(TEXT("NS_Gold"), TEXT("RadialBurst"), TEXT("star_01"), Gold);
		const TSoftObjectPtr<UNiagaraSystem> ShieldStars = Burst(TEXT("NS_Shield"), TEXT("DirectionalBurst"), TEXT("star_06"), Shield);
		const TSoftObjectPtr<UNiagaraSystem> BloodSparks = Burst(TEXT("NS_Blood"), TEXT("RadialBurst"), TEXT("spark_01"), Blood);
		const TSoftObjectPtr<UNiagaraSystem> Embers = Burst(TEXT("NS_Embers"), TEXT("DirectionalBurst"), TEXT("flame_01"), Fire);
		const TSoftObjectPtr<UNiagaraSystem> ArcaneSparks = Burst(TEXT("NS_Arcane"), TEXT("RadialBurst"), TEXT("star_01"), Arcane);
		const TSoftObjectPtr<UNiagaraSystem> FireBurst = Burst(TEXT("NS_Fire"), TEXT("RadialBurst"), TEXT("flame_01"), Fire);
		const TSoftObjectPtr<UNiagaraSystem> HealStars = Burst(TEXT("NS_Heal"), TEXT("DirectionalBurst"), TEXT("star_06"), Heal);
		const TSoftObjectPtr<UNiagaraSystem> FrostStars = Burst(TEXT("NS_Frost"), TEXT("RadialBurst"), TEXT("star_06"), Frost);
		const TSoftObjectPtr<UNiagaraSystem> SpiritStars = Burst(TEXT("NS_Spirit"), TEXT("DirectionalBurst"), TEXT("star_01"), Spirit);
		const TSoftObjectPtr<UNiagaraSystem> DustCloud = Burst(TEXT("NS_Dust"), TEXT("RadialBurst"), TEXT("smoke_01"), Dust * 0.4f);
		if (bFailed)
		{
			return false;
		}

		const TSoftObjectPtr<UStaticMesh> Plane(FSoftObjectPath(TEXT("/Engine/BasicShapes/Plane.Plane")));
		const TSoftObjectPtr<UStaticMesh> Sphere(FSoftObjectPath(TEXT("/Engine/BasicShapes/Sphere.Sphere")));
		constexpr double Floor = -98.0;
		const auto Layer = [](const TSoftObjectPtr<UStaticMesh>& Mesh, const TSoftObjectPtr<UMaterialInterface>& Material, const FLinearColor& Color, float Duration)
		{
			FMmoFxLayer Out;
			Out.Mesh = Mesh;
			Out.Material = Material;
			Out.Color = Color;
			Out.Duration = Duration;
			return Out;
		};
		// 판은 1 m라 크기가 지름(m)이다.
		const auto Ground = [&](const TSoftObjectPtr<UMaterialInterface>& Material, const FLinearColor& Color, double FromRadius, double ToRadius, float Duration)
		{
			FMmoFxLayer Out = Layer(Plane, Material, Color, Duration);
			Out.bGround = true;
			Out.From = Out.To = FVector(0.0, 0.0, Floor);
			Out.StartScale = FVector(FromRadius * 2.0, FromRadius * 2.0, 1.0);
			Out.EndScale = FVector(ToRadius * 2.0, ToRadius * 2.0, 1.0);
			return Out;
		};
		const auto Flat = [&](const TSoftObjectPtr<UMaterialInterface>& Material, const FLinearColor& Color, double FromSize, double ToSize, float Duration)
		{
			FMmoFxLayer Out = Layer(Plane, Material, Color, Duration);
			Out.StartScale = FVector(FromSize, FromSize, 1.0);
			Out.EndScale = FVector(ToSize, ToSize, 1.0);
			return Out;
		};
		// 기둥: 세운 판 셋을 60°씩 엇갈려(어느 쪽에서 봐도 굵기가 같음) 땅에서 Height m까지 세우고 천천히 돌린다. 판의 네 가장자리는 흐리다
		// (원기둥은 뚜껑과 UV 때문에 상자처럼 보여 쓰지 않음). 가늘게 나와 굵어진다.
		const auto Pillar = [&](const TSoftObjectPtr<UMaterialInterface>& Material, const FLinearColor& Color, double Radius, double Height, float Duration)
		{
			TArray<FMmoFxLayer> Planes;
			for (const double Yaw : { 0.0, 60.0, 120.0 })
			{
				FMmoFxLayer Out = Layer(Plane, Material, Color * 0.9f, Duration);
				Out.From = Out.To = FVector(0.0, 0.0, Floor + Height * 50.0);
				Out.Rotation = FRotator(0.0, Yaw, 90.0);
				Out.StartScale = FVector(Radius * 1.2, Height, 1.0);
				Out.EndScale = FVector(Radius * 2.2, Height, 1.0);
				Out.FadeIn = 0.08f;
				Out.FadeOut = Duration * 0.5f;
				Out.Spin = 40.0f;
				Planes.Add(Out);
			}
			return Planes;
		};
		const auto Join = [](std::initializer_list<TArray<FMmoFxLayer>> Parts)
		{
			TArray<FMmoFxLayer> Out;
			for (const TArray<FMmoFxLayer>& Part : Parts)
			{
				Out.Append(Part);
			}
			return Out;
		};
		const auto Hold = [](FMmoFxLayer Out, float Spin)
		{
			Out.bHold = true;
			Out.Spin = Spin;
			Out.FadeIn = 0.2f;
			Out.FadeOut = 0.25f;
			return Out;
		};
		const auto Delayed = [](FMmoFxLayer Out, float Delay)
		{
			Out.Delay = Delay;
			return Out;
		};
		const auto Add = [&Cues](EMmoCue Cue, int32 Key, const TSoftObjectPtr<UNiagaraSystem>& Effect, USoundBase* Sound, TArray<FMmoFxLayer> Layers)
		{
			Cues.Rows.Add({ Cue, 0, Key, Effect, Sound, MoveTemp(Layers) });
		};
		// 105: 휘두름의 궤적. 연출의 자리(대상의 가슴)를 지나도록 호의 가운데를 시전자 쪽으로 물려, 지름 Size m의 반원을 Duration 동안
		// 머리에서 꼬리로 긋는다. Roll로 비스듬히 벤다.
		const auto Swing = [&](const FLinearColor& Color, double Size, float Duration, double Roll)
		{
			FMmoFxLayer Out = Layer(ArcMesh, Trail, Color, Duration);
			Out.From = Out.To = FVector(-Size * 35.0, 0.0, -10.0);
			Out.Rotation = FRotator(0.0, 0.0, Roll);
			Out.StartScale = Out.EndScale = FVector(Size, Size, 1.0);
			Out.FadeIn = 0.0f;
			Out.FadeOut = Duration * 0.35f;
			return Out;
		};
		// 105: 둘레를 비추는 빛(색은 HDR 색의 가장 큰 채널을 1로. 세기는 해(10)에 견준 가운데의 밝기)과 마지막에 더한 줄에 빛·흔들림을
		// 붙이는 것.
		const auto Light = [](const FLinearColor& Color, float Intensity, float Radius, float Duration, float Delay = 0.0f)
		{
			return FMmoFxLight{ Color / Color.GetMax(), Intensity, Radius, Delay, Duration };
		};
		const auto Lit = [&Cues](const FMmoFxLight& Glow, float Shake = 0.0f)
		{
			Cues.Rows.Last().Light = Glow;
			Cues.Rows.Last().Shake = Shake;
		};

		// 공격의 중심광과 바깥 파편은 시간차를 두고 사라진다. 범위기는 시전 위치에 한 번만 더한다.
		const auto AddImpact = [&](const FLinearColor& Color, double Diameter, float Delay, float Spin)
		{
			FMmoFxLayer Rays = Layer(ImpactMesh, Glow, Color * 3.3f, 0.38f);
			Rays.StartScale = FVector(Diameter * 0.19);
			Rays.EndScale = FVector(Diameter, Diameter, Diameter * 0.86);
			Rays.From = FVector(0.0, 0.0, -29.0);
			Rays.To = FVector(0.0, 0.0, -73.0);
			Rays.Spin = Spin;
			Rays.FadeIn = 0.026f;
			Rays.FadeOut = 0.24f;
			Rays.Delay = Delay + 0.027f;
			FMmoFxLayer Core = Flat(Star, Color * 1.45f + Steel, 0.5, FMath::Min(2.35, Diameter * 0.51), 0.2f);
			Core.FadeIn = 0.018f;
			Core.FadeOut = 0.14f;
			Core.Rotation.Roll = 34.0;
			Core.Delay = Delay;
			TArray<FMmoFxLayer>& Layers = Cues.Rows.Last().Layers;
			Layers.Add(Core);
			Layers.Add(Rays);
		};

		// 기사 101 베기: 대상 앞을 가르는 초승달과 섬광, 강철빛 불꽃.
		{
			FMmoFxLayer Second = Delayed(Flat(Arc, Gold * 1.2f, 2.6, 3.6, 0.3f), 0.05f);
			Second.Rotation = FRotator(0.0, 0.0, 30.0);
			Add(EMmoCue::SkillCast, 101, nullptr, CastSound, {});
			Add(EMmoCue::SkillHit, 101, SteelSparks, HitSound, { Flat(Crescent, Steel * 1.8f, 3.2, 4.4, 0.3f), Second, Flat(Glow, Steel, 1.0, 2.6, 0.2f) });
			AddImpact(Gold, 3.3, 0.0f, 34.0f);
			Lit(Light(Steel, 8.0f, 4.0f, 0.25f));
		}
		// 102 방패 치기(기절): 발밑의 금빛 고리. 머리 위의 별은 실제 기절한 동안만 표시한다.
		{
			Add(EMmoCue::SkillCast, 102, nullptr, CastSound, {});
			Add(EMmoCue::SkillHit, 102, GoldStars, HitSound, { Ground(Ring, Gold, 0.5, 2.4, 0.45f), Flat(Glow, Gold, 1.0, 2.5, 0.2f) });
			AddImpact(Gold, 3.9, 0.0f, -30.0f);
			Lit(Light(Gold, 10.0f, 5.0f, 0.35f), 6.0f);
		}
		// 103 수호(방어력 올림): 푸른 방패의 구와 발밑에서 도는 마법진.
		{
			FMmoFxLayer Dome = Layer(Sphere, ShieldRim, Shield * 0.8f, 1.3f);
			Dome.From = Dome.To = FVector(0.0, 0.0, -10.0);
			Dome.StartScale = FVector(2.2);
			Dome.EndScale = FVector(2.6);
			Dome.FadeIn = 0.15f;
			Dome.FadeOut = 0.6f;
			FMmoFxLayer Circle = Ground(RuneB, Shield, 1.6, 1.7, 1.3f);
			Circle.Spin = 70.0f;
			Circle.FadeOut = 0.5f;
			Add(EMmoCue::SkillCast, 103, ShieldStars, CastSound, { Dome, Circle, Ground(Ring, Shield, 0.4, 2.2, 0.5f) });
			AddImpact(Shield, 3.5, 0.05f, 100.0f);
			Lit(Light(Shield, 6.0f, 5.0f, 1.2f));
			Add(EMmoCue::SkillHit, 103, nullptr, nullptr, {});
		}
		// 104 회전 베기(자기 둘레 4 m): 빠르게 도는 소용돌이와 퍼지는 먼지.
		{
			FMmoFxLayer Whirl = Flat(Swirl, Shield * 0.48f, 3.0, 8.5, 0.45f);
			Whirl.From = Whirl.To = FVector(0.0, 0.0, -50.0);
			Whirl.Spin = 900.0f;
			Whirl.FadeOut = 0.25f;
			// 두 호가 마주 보며 돌아 한 바퀴를 긋는다.
			FMmoFxLayer CutA = Swing(FLinearColor(1.2f, 3.7f, 6.0f), 6.1, 0.43f, 8.0);
			CutA.From = CutA.To = FVector(0.0, 0.0, -30.0);
			CutA.Spin = 540.0f;
			FMmoFxLayer CutB = CutA;
			CutB.Rotation.Yaw = 180.0;
			CutB.Color = FLinearColor(3.7f, 1.7f, 5.6f);
			CutB.Delay = 0.045f;
			Add(EMmoCue::SkillCast, 104, nullptr, CastSound, { Whirl, CutA, CutB, Ground(Disc, Dust * 0.6f, 1.0, 4.2, 0.55f), Ground(Ring, Shield * 0.49f, 1.0, 4.2, 0.4f) });
			AddImpact(Gold, 7.1, 0.07f, 120.0f);
			Lit(Light(Steel, 8.0f, 6.0f, 0.45f), 7.0f);
			Add(EMmoCue::SkillHit, 104, SteelSparks, HitSound, {});
		}
		// 105 힘줄 끊기(감속): 붉은 두 호와 조여 드는 보랏빛 고리.
		{
			FMmoFxLayer First = Flat(Arc, Blood * 1.8f, 2.8, 3.8, 0.3f);
			First.Rotation = FRotator(0.0, 0.0, 40.0);
			FMmoFxLayer Second = Delayed(Flat(Crescent, Blood * 1.4f, 2.4, 3.4, 0.28f), 0.05f);
			Second.Rotation = FRotator(0.0, 180.0, 0.0);
			FMmoFxLayer Slow = Ground(Ring, Arcane * 0.6f, 1.6, 0.8, 0.9f);
			Slow.FadeIn = 0.1f;
			Slow.FadeOut = 0.4f;
			Add(EMmoCue::SkillCast, 105, nullptr, CastSound, {});
			Add(EMmoCue::SkillHit, 105, BloodSparks, HitSound, { First, Second, Slow });
			AddImpact(Blood, 3.7, 0.035f, -25.0f);
			Lit(Light(Blood, 8.0f, 4.0f, 0.3f));
		}
		// 106 분노(공격력 올림): 솟는 불기둥과 붉은 고리.
		Add(EMmoCue::SkillCast, 106, Embers, CastSound, Join({ Pillar(FlameFlow, Fire, 0.9, 3.2, 1.0f), { Ground(Disc, Fire * 0.5f, 0.6, 2.6, 0.6f), Ground(Ring, Fire, 0.5, 2.8, 0.45f) } }));
		AddImpact(Gold, 4.1, 0.04f, 70.0f);
		Lit(Light(Fire, 14.0f, 6.0f, 1.0f));
		Add(EMmoCue::SkillHit, 106, nullptr, nullptr, {});

		// 엘프 궁수는 짧은 빛과 잎빛 잔광으로 표적을 가리지 않는다.
		Add(EMmoCue::SkillCast, 301, nullptr, CastSound, { Ground(Ring, Spirit, 0.55, 1.9, 0.26f) });
		Add(EMmoCue::SkillHit, 301, SpiritStars, HitSound, { Flat(Glow, Spirit, 0.45, 1.1, 0.17f) });
		Add(EMmoCue::SkillCast, 302, nullptr, CastSound, {});
		Add(EMmoCue::SkillHit, 302, HealStars, HitSound, { Ground(RuneB, Heal, 1.65, 0.7, 0.65f) });
		Add(EMmoCue::SkillCast, 303, HealStars, CastSound, { Ground(RuneA, Gold, 0.6, 2.3, 0.62f) });
		Add(EMmoCue::SkillHit, 303, nullptr, nullptr, {});
		Add(EMmoCue::SkillCast, 304, SpiritStars, CastSound, { Ground(Ring, Spirit, 0.6, 2.0, 0.32f) });
		Add(EMmoCue::SkillHit, 304, SteelSparks, HitSound, { Ground(Disc, Spirit * 0.42f, 1.0, 4.0, 0.46f), Ground(Ring, Gold, 0.7, 3.8, 0.34f) });
		Add(EMmoCue::SkillCast, 305, nullptr, CastSound, {});
		Add(EMmoCue::SkillHit, 305, ArcaneSparks, HitSound, { Ground(RuneA, Arcane, 1.2, 1.55, 0.62f) });
		Add(EMmoCue::SkillCast, 306, SteelSparks, CastSound, { Ground(RuneB, Gold, 1.65, 0.6, 0.46f) });
		Add(EMmoCue::SkillHit, 306, SteelSparks, HitSound, { Flat(Glow, Gold, 0.45, 1.95, 0.21f), Ground(Ring, Spirit, 0.4, 2.7, 0.4f) });
		Lit(Light(Gold, 7.0f, 3.5f, 0.28f));

		// 마법사 201 마력탄: 손 앞에 서는 보랏빛 마법진(발사체는 마력의 흔적).
		{
			FMmoFxLayer Circle = Flat(RuneA, Arcane * 1.4f, 1.4, 2.6, 0.4f);
			Circle.From = Circle.To = FVector(120.0, 0.0, 0.0);
			Circle.Rotation = FRotator(90.0, 0.0, 0.0);
			FMmoFxLayer Flash = Flat(Glow, Arcane, 0.6, 1.6, 0.2f);
			Flash.From = Flash.To = Circle.From;
			Flash.Rotation = Circle.Rotation;
			Add(EMmoCue::SkillCast, 201, ArcaneSparks, CastSound, { Circle, Flash, Ground(Ring, Arcane, 0.5, 1.8, 0.35f) });
			AddImpact(Arcane, 2.7, 0.01f, -120.0f);
			Lit(Light(Arcane, 8.0f, 4.0f, 0.35f));
		}
		// 202 운석(대상 둘레 4 m, 시전 1.5초): 발밑의 불의 마법진, 떨어지는 불덩이, 퍼지는 불의 고리와 타는 땅.
		{
			FMmoFxLayer Flash = Flat(Glow, Fire * 1.2f, 3.0, 8.0, 0.3f);
			Flash.From = Flash.To = FVector(0.0, 0.0, -40.0);
			Add(EMmoCue::SkillCharge, 202, nullptr, nullptr, { Hold(Ground(RuneB, Fire * 0.8f, 1.6, 1.7, 1.5f), 45.0f), Hold(Ground(Glow, Fire * 0.35f, 1.2, 1.4, 1.5f), 0.0f) });
			Add(EMmoCue::SkillCast, 202, nullptr, CastSound, {});
			Add(EMmoCue::SkillHit, 202, nullptr, HitSound, { Flash });
			Lit(Light(Fire, 25.0f, 9.0f, 0.9f, 0.0f), 22.0f);
		}
		// 203 치유(시전 1초): 발밑의 초록 마법진, 대상에 서는 빛기둥과 올라가는 고리.
		{
			FMmoFxLayer Rising = Ground(Ring, Heal, 1.0, 0.7, 1.0f);
			Rising.To = FVector(0.0, 0.0, 120.0);
			Add(EMmoCue::SkillCharge, 203, nullptr, nullptr, { Hold(Ground(RuneA, Heal * 0.8f, 1.4, 1.5, 1.0f), 40.0f) });
			Add(EMmoCue::SkillCast, 203, nullptr, CastSound, {});
			Add(EMmoCue::SkillHit, 203, HealStars, nullptr, Join({ Pillar(MistFlow, Heal, 0.8, 3.0, 1.1f), { Rising } }));
			AddImpact(Heal, 2.4, 0.11f, 105.0f);
			Lit(Light(Heal, 10.0f, 6.0f, 1.1f));
		}
		// 204 서리(자기 둘레 5 m, 감속): 퍼지는 얼음 고리와 서리 낀 땅.
		{
			FMmoFxLayer Frosted = Ground(Disc, Frost * 0.35f, 4.8, 5.0, 1.6f);
			Frosted.FadeIn = 0.1f;
			Frosted.FadeOut = 1.1f;
			Add(EMmoCue::SkillCast, 204, nullptr, CastSound, { Ground(ThickRing, Frost, 1.0, 5.2, 0.5f), Frosted, Flat(Glow, Frost, 1.5, 4.0, 0.25f) });
			AddImpact(Frost, 7.8, 0.025f, -45.0f);
			Lit(Light(Frost, 12.0f, 7.0f, 0.6f), 5.0f);
			Add(EMmoCue::SkillHit, 204, FrostStars, HitSound, {});
		}
		// 205 화염(시전 2초): 발밑의 불의 마법진, 대상에 치솟는 불기둥.
		Add(EMmoCue::SkillCharge, 205, nullptr, nullptr, { Hold(Ground(RuneA, Fire * 0.8f, 1.4, 1.5, 2.0f), -60.0f), Hold(Ground(Ring, Fire * 0.5f, 1.6, 1.6, 2.0f), 0.0f) });
		Add(EMmoCue::SkillCast, 205, nullptr, CastSound, {});
		Add(EMmoCue::SkillHit, 205, FireBurst, HitSound, Join({ Pillar(FlameFlow, Fire * 1.2f, 1.0, 4.5, 1.0f), { Ground(Disc, Fire * 0.5f, 0.5, 2.4, 0.7f), Flat(Glow, Fire, 1.0, 4.0, 0.25f) } }));
		AddImpact(Gold, 4.8, 0.02f, 70.0f);
		Lit(Light(Fire, 18.0f, 7.0f, 1.0f), 10.0f);
		// 206 정령 부르기(시전 2초): 청록의 마법진과 빛기둥.
		Add(EMmoCue::SkillCharge, 206, nullptr, nullptr, { Hold(Ground(RuneB, Spirit * 0.8f, 1.9, 2.0, 2.0f), 30.0f) });
		Add(EMmoCue::SkillCast, 206, nullptr, CastSound, {});
		Add(EMmoCue::SkillHit, 206, SpiritStars, nullptr, Join({ Pillar(MistFlow, Spirit, 1.1, 4.0, 1.2f), { Ground(Ring, Spirit, 1.0, 3.0, 0.7f) } }));
		AddImpact(Spirit, 4.2, 0.12f, -110.0f);
		Lit(Light(Spirit, 10.0f, 6.0f, 1.2f));
		// 보스 901 내려찍기(43): 퍼지는 흙먼지와 땅의 고리.
		{
			FMmoFxLayer Flash = Flat(Glow, Fire * 0.5f, 2.0, 6.0, 0.25f);
			Flash.From = Flash.To = FVector(0.0, 0.0, -60.0);
			Add(EMmoCue::SkillHit, 901, DustCloud, HitSound, { Ground(Disc, Dust * 0.7f, 1.0, 5.5, 0.7f), Ground(Ring, Dust * 1.2f, 1.0, 5.5, 0.5f), Flash });
			AddImpact(Dust, 6.3, 0.02f, 22.0f);
			Lit(Light(Fire, 14.0f, 8.0f, 0.5f), 22.0f);
		}

		// 부활과 레벨 업의 줄(키 0)에 금빛 기둥과 고리를 더하고, 마법사의 발사체를 마력의 흔적으로 바꾼다. 기본 공격은 명중한 위치에서 짧게 번쩍인다.
		const FLinearColor Impact(2.4f, 2.2f, 1.9f);
		for (FMmoCueRow& Row : Cues.Rows)
		{
			if (Row.Cue == EMmoCue::Hit)
			{
				FMmoFxLayer Spark = Flat(Glow, Impact, 0.5, 1.4, 0.12f);
				Spark.FadeIn = 0.0f;
				Spark.FadeOut = 0.08f;
				Row.Layers = { Spark };
			}
			else if (Row.Cue == EMmoCue::Revive)
			{
				Row.Layers = Join({ Pillar(MistFlow, Gold, 0.9, 3.5, 1.3f), { Ground(Ring, Gold, 0.5, 2.2, 0.7f) } });
				Row.Light = Light(Gold, 10.0f, 6.0f, 1.3f);
			}
			else if (Row.Cue == EMmoCue::LevelUp)
			{
				FMmoFxLayer Rising = Ground(Ring, Gold, 1.2, 0.8, 1.2f);
				Rising.To = FVector(0.0, 0.0, 250.0);
				FMmoFxLayer Circle = Ground(RuneB, Gold * 0.7f, 1.8, 1.8, 1.5f);
				Circle.Spin = 60.0f;
				Row.Layers = Join({ Pillar(MistFlow, Gold * 1.2f, 1.0, 4.0, 1.5f), { Rising, Circle } });
				Row.Light = Light(Gold, 12.0f, 7.0f, 1.5f);
			}
		}
		return true;
	}
}

UMmoCreateEffectAssetsCommandlet::UMmoCreateEffectAssetsCommandlet()
{
	IsClient = false;
	IsEditor = true;
	IsServer = false;
	LogToConsole = true;
}

int32 UMmoCreateEffectAssetsCommandlet::Main(const FString& Params)
{
	if (FParse::Param(*Params, TEXT("FlashOnly")))
	{
		return BuildHitFlash() ? 0 : 1;
	}
	if (FParse::Param(*Params, TEXT("WarmLayers")))
	{
		// 개발 빌드에서 새 재질의 첫 시전이 컴파일 중 기본 재질로 보이지 않게 촬영 전에 따로 준비한다.
		const UMmoCues* Table = LoadObject<UMmoCues>(nullptr, UMmoCues::Path);
		if (!Table || !FApp::CanEverRender())
		{
			UE_LOG(LogMmoCreateEffectAssets, Error, TEXT("WarmLayers requires the cue table and -AllowCommandletRendering"));
			return 1;
		}
		TSet<UMaterialInterface*> Loaded;
		for (const FMmoCueRow& Row : Table->Rows)
		{
			for (const FMmoFxLayer& Layer : Row.Layers)
			{
				UMaterialInterface* Surface = Layer.Material.LoadSynchronous();
				if (!Surface)
				{
					UE_LOG(LogMmoCreateEffectAssets, Error, TEXT("Missing material for cue %d"), Row.Key);
					return 1;
				}
				Loaded.Add(Surface);
			}
		}
		for (UMaterialInterface* Surface : Loaded)
		{
			Surface->CacheShaders();
		}
		FAssetCompilingManager::Get().FinishAllCompilation();
		for (const UMaterialInterface* Surface : Loaded)
		{
			// 컴파일에 실패한 재질도 대기열에서는 사라진다. 기본 재질로 대체된 경우에는 실패를 돌려준다.
			const FMaterialResource* Resource = Surface->GetMaterialResource(GMaxRHIShaderPlatform);
			if (Surface->IsCompiling() || !Resource || !Resource->GetCompileErrors().IsEmpty() || !Resource->HasValidGameThreadShaderMap())
			{
				UE_LOG(LogMmoCreateEffectAssets, Error, TEXT("No usable shader map for %s"), *Surface->GetName());
				return 1;
			}
		}
		UE_LOG(LogMmoCreateEffectAssets, Display, TEXT("Prepared %d layer materials"), Loaded.Num());
		return 0;
	}
	const bool bHit = FParse::Param(*Params, TEXT("ImpactOnly"));
	const bool bFlight = FParse::Param(*Params, TEXT("FlightOnly"));
	const bool bQuake = FParse::Param(*Params, TEXT("QuakeOnly"));
	const bool bSword = FParse::Param(*Params, TEXT("SwordOnly"));
	const bool bSpirit = FParse::Param(*Params, TEXT("SpiritOnly"));
	const bool bMeteor = FParse::Param(*Params, TEXT("MeteorOnly"));
	const bool bConditions = FParse::Param(*Params, TEXT("ConditionsOnly"));
	const bool bCasting = FParse::Param(*Params, TEXT("CastingOnly"));
	const bool bFlares = FParse::Param(*Params, TEXT("PlayerFlaresOnly"));
	const bool bPlayerBoons = FParse::Param(*Params, TEXT("PlayerBoonsOnly"));
	const bool bPlayerAreas = FParse::Param(*Params, TEXT("PlayerAreasOnly"));
	if (bHit || bFlight || bQuake || bSword || bSpirit || bMeteor || bPlayerAreas || bPlayerBoons || bConditions || bFlares || bCasting)
	{
		// 사운드와 다른 스킬을 다시 가져오지 않고 요청한 줄만 갱신한다.
		UMmoCues* Saved = LoadObject<UMmoCues>(nullptr, UMmoCues::Path);
		if (!Saved || (bHit && !RefineHits(*Saved)) || (bSpirit && !bHit && !RefineSpirit(*Saved)) ||
			(bFlight && !RefineProjectiles(*Saved)) || (bMeteor && !RefineMeteor(*Saved)) ||
			(bPlayerAreas && !RefinePlayerAreas(*Saved)) || (bPlayerBoons && !RefinePlayerBoons(*Saved)) ||
			(bFlares && !RefinePlayerFlares(*Saved)) || (bConditions && !RefineConditions(*Saved)) ||
			(bCasting && !bFlight && !RefineCasting(*Saved)) || (bQuake && !RefineQuake(*Saved)) || (bSword && !RefineSword(*Saved)))
		{
			return 1;
		}
		UPackage* Package = Saved->GetPackage();
		const FString Filename = FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetAssetPackageExtension());
		FSavePackageArgs Args;
		Args.TopLevelFlags = RF_Public | RF_Standalone;
		return UPackage::SavePackage(Package, Saved, *Filename, Args) ? 0 : 1;
	}
	USoundClass* Effects = CreateSimple<USoundClass>(TEXT("SC_Effects"));
	USoundClass* Music = CreateSimple<USoundClass>(TEXT("SC_Music"));
	USoundAttenuation* Attenuation = CreateSimple<USoundAttenuation>(TEXT("SA_Effects"));
	// 4 m 안은 그대로, 그 밖은 40 m까지 줄어든다(카메라 거리 13–36 m).
	Attenuation->Attenuation.AttenuationShapeExtents = FVector(400.0, 0.0, 0.0);
	Attenuation->Attenuation.FalloffDistance = 4000.0f;
	if (!SaveSimple(Effects) || !SaveSimple(Music) || !SaveSimple(Attenuation))
	{
		return 1;
	}

	FRandomStream Noise(27);
	const auto White = [&Noise] { return Noise.FRandRange(-1.0f, 1.0f); };
	double Low = 0.0;
	USoundWave* Hit = CreateSound(TEXT("S_Hit"), Synth(0.15, [&](double T)
	{
		return (White() * 0.6 * FMath::Exp(-T * 40.0) + FMath::Sin(UE_DOUBLE_TWO_PI * 90.0 * T) * 0.5 * FMath::Exp(-T * 25.0)) * 0.8;
	}), Effects, Attenuation, false);
	USoundWave* Skill = CreateSound(TEXT("S_Skill"), Synth(0.35, [](double T)
	{
		return FMath::Sin(UE_DOUBLE_TWO_PI * (400.0 * T + 1000.0 * T * T)) * Envelope(T, 0.01, 8.0) * 0.5;
	}), Effects, Attenuation, false);
	USoundWave* Revive = CreateSound(TEXT("S_Revive"), Synth(0.7, [](double T)
	{
		const double Note = T < 0.2 ? 523.25 : (T < 0.4 ? 659.25 : 783.99);
		return FMath::Sin(UE_DOUBLE_TWO_PI * Note * T) * Envelope(FMath::Fmod(T, 0.2) + (T >= 0.4 ? T - 0.4 : 0.0), 0.01, 4.0) * 0.4;
	}), Effects, Attenuation, false);
	USoundWave* Step = CreateSound(TEXT("S_Footstep"), Synth(0.07, [&](double T)
	{
		Low += (White() - Low) * 0.15;
		return Low * 2.5 * FMath::Exp(-T * 60.0);
	}), Effects, Attenuation, false);
	USoundWave* Click = CreateSound(TEXT("S_UiClick"), Synth(0.04, [](double T) { return FMath::Sin(UE_DOUBLE_TWO_PI * 1500.0 * T) * Envelope(T, 0.002, 80.0) * 0.4; }), Effects, nullptr, false);
	USoundWave* Window = CreateSound(TEXT("S_UiWindow"), Synth(0.12, [](double T)
	{
		return FMath::Sin(UE_DOUBLE_TWO_PI * (500.0 * T + 1700.0 * T * T)) * Envelope(T, 0.005, 20.0) * 0.35;
	}), Effects, nullptr, false);
	USoundWave* LevelUp = CreateSound(TEXT("S_UiLevelUp"), Synth(0.9, [](double T)
	{
		// 도·미·솔·도의 오르는 네 음.
		const double Notes[] = { 523.25, 659.25, 783.99, 1046.5 };
		const int32 Index = FMath::Min(3, static_cast<int32>(T / 0.15));
		return FMath::Sin(UE_DOUBLE_TWO_PI * Notes[Index] * T) * Envelope(T - Index * 0.15, 0.01, Index == 3 ? 3.0 : 10.0) * 0.4;
	}), Effects, nullptr, false);
	USoundWave* PickUp = CreateSound(TEXT("S_UiPickUp"), Synth(0.12, [](double T)
	{
		// 짧게 오르는 두 음.
		return FMath::Sin(UE_DOUBLE_TWO_PI * (T < 0.05 ? 880.0 : 1320.0) * T) * Envelope(FMath::Fmod(T, 0.05), 0.003, 30.0) * 0.35;
	}), Effects, nullptr, false);
	USoundWave* EnchantSuccess = CreateSound(TEXT("S_UiEnchantSuccess"), Synth(0.5, [](double T)
	{
		// 오르는 세 음의 반짝임.
		const double Notes[] = { 659.25, 987.77, 1318.5 };
		const int32 Index = FMath::Min(2, static_cast<int32>(T / 0.1));
		return FMath::Sin(UE_DOUBLE_TWO_PI * Notes[Index] * T) * Envelope(T - Index * 0.1, 0.005, Index == 2 ? 6.0 : 20.0) * 0.4;
	}), Effects, nullptr, false);
	USoundWave* BossAppeared = CreateSound(TEXT("S_UiBossAppeared"), Synth(1.4, [](double T)
	{
		// 낮게 울리며 떨리는 두 음(뿔피리를 흉내 냄. 43).
		const double Note = T < 0.6 ? 146.83 : 110.0;
		const double Tremolo = 0.75 + 0.25 * FMath::Sin(UE_DOUBLE_TWO_PI * 6.0 * T);
		return (FMath::Sin(UE_DOUBLE_TWO_PI * Note * T) + 0.4 * FMath::Sin(UE_DOUBLE_TWO_PI * Note * 2.0 * T)) * Tremolo * Envelope(FMath::Fmod(T, 0.6), 0.04, 2.0) * 0.35;
	}), Effects, nullptr, false);
	USoundWave* EnchantFailure = CreateSound(TEXT("S_UiEnchantFailure"), Synth(0.6, [](double T)
	{
		// 내려가는 낮은 미끄럼.
		return FMath::Sin(UE_DOUBLE_TWO_PI * (300.0 * T - 150.0 * T * T)) * Envelope(T, 0.01, 4.0) * 0.45;
	}), Effects, nullptr, false);
	// 구역의 종류(ZoneKind): 1 마을, 2 사냥터, 3 채집지, 4 보스 자리.
	USoundWave* Town = CreateSound(TEXT("M_Town"), Pad({ 261.63, 329.63, 392.0 }, false), Music, nullptr, true);
	USoundWave* Hunting = CreateSound(TEXT("M_Hunting"), Pad({ 220.0, 261.63, 329.63 }, false), Music, nullptr, true);
	USoundWave* Gathering = CreateSound(TEXT("M_Gathering"), Pad({ 174.61, 220.0, 261.63 }, false), Music, nullptr, true);
	USoundWave* Boss = CreateSound(TEXT("M_Boss"), Pad({ 146.83, 174.61, 220.0 }, true), Music, nullptr, true);
	if (!Hit || !Skill || !Revive || !LevelUp || !PickUp || !EnchantSuccess || !EnchantFailure || !Step || !Click || !Window || !Town || !Hunting || !Gathering || !Boss)
	{
		return 1;
	}

	// 이펙트의 자리 표시: 한 번 터지는 템플릿(타격, 스킬, 부활)과 계속 뿜는 템플릿(발사체).
	const auto Template = [](const TCHAR* Name)
	{
		return TSoftObjectPtr<UNiagaraSystem>(FSoftObjectPath(FString::Printf(TEXT("/Niagara/DefaultAssets/Templates/Systems/%s.%s"), Name, Name)));
	};
	// 91: 템플릿의 움직임에 Kenney Particle Pack의 그림을 입힌 복사본이다(타격 spark, 스킬·부활 star, 발사체 magic).
	FModuleManager::Get().LoadModuleChecked(TEXT("NiagaraEditor"));
	TMap<FString, UTexture2D*> Sprites;
	const auto SpriteOf = [&Sprites](const TCHAR* Name)
	{
		UTexture2D*& Texture = Sprites.FindOrAdd(Name);
		if (!Texture)
		{
			Texture = ImportParticle(Name);
		}
		return Texture;
	};
	const auto Particle = [&](const TCHAR* System, const TCHAR* Source, const TCHAR* Sprite)
	{
		UTexture2D* Texture = SpriteOf(Sprite);
		UMaterial* Material = Texture ? CreateParticleMaterial(*FString::Printf(TEXT("M_Particle_%s"), Sprite), Texture) : nullptr;
		return TSoftObjectPtr<UNiagaraSystem>(CreateParticleSystem(System, Source, Material));
	};
	const TSoftObjectPtr<UNiagaraSystem> Burst = Particle(TEXT("NS_Hit"), TEXT("RadialBurst"), TEXT("spark_01"));
	const TSoftObjectPtr<UNiagaraSystem> Directional = Particle(TEXT("NS_Skill"), TEXT("DirectionalBurst"), TEXT("star_01"));
	for (const TSoftObjectPtr<UNiagaraSystem>& System : { Burst, Directional })
	{
		if (!System.LoadSynchronous())
		{
			UE_LOG(LogMmoCreateEffectAssets, Error, TEXT("The Niagara template %s is missing. Enable the Niagara plugin."), *System.ToString());
			return 1;
		}
	}

	UMaterial* Flash = BuildHitFlash();
	if (!Flash)
	{
		return 1;
	}

	UMmoCues* Cues = CreateSimple<UMmoCues>(TEXT("DA_Cues"));
	Cues->EffectsClass = Effects;
	Cues->MusicClass = Music;
	Cues->HitFlash = Flash;
	const int32 Player = UMmoEntityVisuals::PlayerKind();
	const int32 Monster = UMmoEntityVisuals::MonsterKind();
	const auto Add = [Cues](EMmoCue Cue, int32 Kind, int32 Key, const TSoftObjectPtr<UNiagaraSystem>& Effect, USoundBase* Sound)
	{
		Cues->Rows.Add({ Cue, Kind, Key, Effect, Sound });
	};
	// 직업과 몬스터 템플릿마다의 줄은 그림과 소리가 생기는 91이 더한다. 지금은 종류의 기본 줄(키 0)이 받는다. 스킬마다의 줄은 아래(104).
	Add(EMmoCue::Hit, Player, UMmoEntityVisuals::KnightKey(), Burst, Hit);
	Add(EMmoCue::Hit, Player, UMmoEntityVisuals::MageKey(), Burst, Hit);
	Add(EMmoCue::Hit, Player, UMmoEntityVisuals::ArcherKey(), Burst, Hit);
	Add(EMmoCue::Hit, Monster, 0, Burst, Hit);
	// 받지 않은 공격자(번호 0)의 타격과 발사체.
	Add(EMmoCue::Hit, 0, 0, Burst, Hit);
	Add(EMmoCue::SkillCast, 0, 0, Directional, Skill);
	// SimpleExplosion은 연기가 캐릭터를 가려 쓰지 않는다.
	Add(EMmoCue::SkillHit, 0, 0, Burst, Hit);
	Add(EMmoCue::Revive, 0, 0, Directional, Revive);
	Add(EMmoCue::Footstep, 0, 0, nullptr, Step);
	Add(EMmoCue::UiClick, 0, 0, nullptr, Click);
	Add(EMmoCue::UiWindow, 0, 0, nullptr, Window);
	Add(EMmoCue::Music, 0, 1, nullptr, Town);
	Add(EMmoCue::Music, 0, 2, nullptr, Hunting);
	Add(EMmoCue::Music, 0, 3, nullptr, Gathering);
	Add(EMmoCue::Music, 0, 4, nullptr, Boss);
	Add(EMmoCue::LevelUp, 0, 0, Burst, nullptr);
	Add(EMmoCue::UiLevelUp, 0, 0, nullptr, LevelUp);
	Add(EMmoCue::UiPickUp, 0, 0, nullptr, PickUp);
	Add(EMmoCue::UiEnchantSuccess, 0, 0, nullptr, EnchantSuccess);
	Add(EMmoCue::UiEnchantFailure, 0, 0, nullptr, EnchantFailure);
	Add(EMmoCue::UiBossAppeared, 0, 0, nullptr, BossAppeared);
	if (!AddSkillCues(*Cues, SpriteOf, Skill, Hit, Revive))
	{
		return 1;
	}
	return RefineHits(*Cues) && RefineProjectiles(*Cues) && RefineQuake(*Cues) && RefineSword(*Cues) && RefineMeteor(*Cues) &&
		RefinePlayerAreas(*Cues) && RefinePlayerBoons(*Cues) && RefineConditions(*Cues) &&
		RefinePlayerFlares(*Cues) && SaveSimple(Cues) ? 0 : 1;
}
