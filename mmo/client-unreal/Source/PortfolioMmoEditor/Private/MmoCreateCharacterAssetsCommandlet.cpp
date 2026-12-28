#include "MmoCreateCharacterAssetsCommandlet.h"

#include "AnimGraphNode_BlendSpacePlayer.h"
#include "AnimGraphNode_LayeredBoneBlend.h"
#include "AnimGraphNode_Root.h"
#include "AnimGraphNode_Slot.h"
#include "Animation/AnimBlueprint.h"
#include "Animation/AnimSequence.h"
#include "Animation/BlendSpace1D.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "EdGraphSchema_K2.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkeletalMeshSocket.h"
#include "Rendering/SkeletalMeshModel.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "Engine/StaticMesh.h"
#include "Factories/AnimBlueprintFactory.h"
#include "Game/MmoAnimInstance.h"
#include "Game/MmoEntityVisuals.h"
#include "HAL/FileManager.h"
#include "K2Node_VariableGet.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FeedbackContext.h"
#include "MmoMeshBuilder.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonSerializer.h"
#include "Modules/ModuleManager.h"
#include "UObject/SavePackage.h"

DEFINE_LOG_CATEGORY_STATIC(LogMmoCreateCharacterAssets, Log, All);

namespace
{
	/** 플레이어의 달리기 속도(언리얼 단위/초). Constant의 최대 속도 6 m/s다. */
	constexpr float RunSpeed = 600.0f;

	/**
	 * 모습 하나: 가져온 메시(import_characters.py, import_creatures.py)와 그 동작으로 블렌드 스페이스, 애니메이션 블루프린트, 표현 표의 줄을 만든다.
	 * 동작은 이름 끝(<뼈대>Armature_<동작>)으로 찾는다. 팩마다 뼈대의 이름이 달라서다(CharacterArmature, MonsterArmature, Armature 등).
	 */
	struct FCreature
	{
		/** 에셋 폴더와 이름(BS_<이름>_Locomotion, ABP_<이름>). */
		const TCHAR* Folder;
		const TCHAR* Name;
		/** 가져온 메시의 이름. 스켈레톤은 <원본>_Skeleton이다. */
		const TCHAR* Source;
		/** 표현 표의 종류와 키들(같은 모습을 쓰는 NPC 여럿은 키가 여럿). */
		int32 Kind;
		TArray<int32> Keys;
		/** 원하는 키(m). 바인드 포즈의 높이로 나눠 크기 배수를 정한다. 0이면 Scale을 그대로 쓴다. */
		float Height;
		float Scale;
		/** 이동 동작이 제 빠르기로 도는 속도(언리얼 단위/초. 데이터의 이동 속도). */
		float MoveSpeed;
		const TCHAR* Idle;
		const TCHAR* Move;
		const TCHAR* Attack;
		/** 아래는 없으면 nullptr. 피격 동작이 없는 모델도 있다(슬라임, 해골). */
		const TCHAR* Hit;
		const TCHAR* Death;
		const TCHAR* Skill = nullptr;
		const TCHAR* Cast = nullptr;
		const TCHAR* Gather = nullptr;
		const TCHAR* SelectionIdle = nullptr;
	};

	/** 폴더에서 이름이 <뼈대>Armature_<Clip>으로 끝나는 애니메이션. Clip이 nullptr이면 nullptr. */
	UAnimSequence* FindClip(const FCreature& Creature, const TCHAR* Clip)
	{
		if (!Clip)
		{
			return nullptr;
		}
		IAssetRegistry& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
		Registry.ScanPathsSynchronous({ FString(Creature.Folder) }, true);
		TArray<FAssetData> Found;
		Registry.GetAssetsByPath(FName(Creature.Folder), Found);
		const FString Suffix = FString::Printf(TEXT("Armature_%s"), Clip);
		for (const FAssetData& Asset : Found)
		{
			if (Asset.AssetClassPath == UAnimSequence::StaticClass()->GetClassPathName() && Asset.AssetName.ToString().EndsWith(Suffix))
			{
				return Cast<UAnimSequence>(Asset.GetAsset());
			}
		}
		UE_LOG(LogMmoCreateCharacterAssets, Error, TEXT("%s: no animation ends with %s."), Creature.Folder, *Suffix);
		return nullptr;
	}

	/** 패키지에 에셋 하나를 새로 저장한다. 같은 이름의 파일이 있으면 지우고 만든다. */
	bool Save(UPackage* Package, UObject* Asset, const FString& Filename)
	{
		FAssetRegistryModule::AssetCreated(Asset);
		FSavePackageArgs Args;
		Args.TopLevelFlags = RF_Public | RF_Standalone;
		if (!UPackage::SavePackage(Package, Asset, *Filename, Args))
		{
			UE_LOG(LogMmoCreateCharacterAssets, Error, TEXT("Could not save %s."), *Filename);
			return false;
		}
		UE_LOG(LogMmoCreateCharacterAssets, Display, TEXT("Created %s"), *Package->GetName());
		return true;
	}

	bool CreateLocomotion(const FCreature& Creature)
	{
		const FString Folder(Creature.Folder);
		const FString Source(Creature.Source);
		USkeleton* Skeleton = LoadObject<USkeleton>(nullptr, *FString::Printf(TEXT("%s/%s_Skeleton.%s_Skeleton"), *Folder, *Source, *Source));
		UAnimSequence* Idle = FindClip(Creature, Creature.Idle);
		UAnimSequence* Move = FindClip(Creature, Creature.Move);
		if (!Skeleton || !Idle || !Move)
		{
			UE_LOG(LogMmoCreateCharacterAssets, Error, TEXT("%s: the skeleton or the idle/move animation is missing. Run import_characters.py and import_creatures.py first."), *Folder);
			return false;
		}

		const FString Name = FString::Printf(TEXT("BS_%s_Locomotion"), Creature.Name);
		const FString PackageName = Folder / Name;
		const FString Filename = FPackageName::LongPackageNameToFilename(PackageName, FPackageName::GetAssetPackageExtension());
		IFileManager::Get().Delete(*Filename, false, true, true);
		UPackage* Package = CreatePackage(*PackageName);
		UBlendSpace1D* BlendSpace = NewObject<UBlendSpace1D>(Package, *Name, RF_Public | RF_Standalone);
		BlendSpace->SetSkeleton(Skeleton);

		// 축은 보호된 속성이라 리플렉션으로 정한다(에디터의 세부 정보 패널과 같은 값). 이동 동작은 제 속도에 두고, 그보다 빠르면 그 동작 그대로다.
		const FStructProperty* Property = FindFProperty<FStructProperty>(UBlendSpace::StaticClass(), TEXT("BlendParameters"));
		FBlendParameter& Speed = Property->ContainerPtrToValuePtr<FBlendParameter>(BlendSpace)[0];
		Speed.DisplayName = TEXT("Speed");
		Speed.Min = 0.0f;
		Speed.Max = FMath::Max(RunSpeed, Creature.MoveSpeed);
		Speed.GridNum = 4;

		BlendSpace->AddSample(Idle, FVector(0.0, 0.0, 0.0));
		if (Creature.Kind == UMmoEntityVisuals::PlayerKind())
		{
			// 걷기와 달리기를 바꾸거나 입력을 놓을 때 상체와 무기, 옷자락이 한 프레임에 튀지 않게 자세의 가중치만 섞는다.
			BlendSpace->TargetWeightInterpolationSpeedPerSec = 7.f;
			BlendSpace->bTargetWeightInterpolationEaseInOut = true;
			UAnimSequence* Walk = FindClip(Creature, TEXT("Walk"));
			if (!Walk)
			{
				UE_LOG(LogMmoCreateCharacterAssets, Error, TEXT("Missing walk cycle for %s"), Creature.Name);
				return false;
			}
			BlendSpace->AddSample(Walk, FVector(UMmoEntityVisuals::WalkSpeed(Creature.Keys[0]), 0.0, 0.0));
		}
		BlendSpace->AddSample(Move, FVector(Creature.MoveSpeed, 0.0, 0.0));
		BlendSpace->ValidateSampleData();
		BlendSpace->ResampleData();

		return Save(Package, BlendSpace, Filename);
	}

	/** 그래프의 핀. 없으면 로그를 남기고 nullptr. */
	UEdGraphPin* PinOf(UEdGraphNode& Node, const TCHAR* Name, EEdGraphPinDirection Direction)
	{
		UEdGraphPin* Pin = Node.FindPin(FName(Name), Direction);
		if (!Pin)
		{
			UE_LOG(LogMmoCreateCharacterAssets, Error, TEXT("%s has no %s pin %s."), *Node.GetName(), Direction == EGPD_Input ? TEXT("input") : TEXT("output"), Name);
		}
		return Pin;
	}

	/**
	 * 애니메이션 블루프린트 ABP_<이름>(부모 UMmoAnimInstance)를 만든다. 이동 블렌드 스페이스(축 = 인스턴스의 Speed)를 둘 두어,
	 * 하나는 그대로 하체가 되고 다른 하나는 상체 슬롯(UpperBody)을 지나 뼈마다 섞기(Abdomen부터 위)의 상체가 된 뒤, 온몸 슬롯(DefaultSlot) → 출력이다.
	 * 공격·스킬·피격 동작은 UMmoAnimInstance::PlayAction이 서 있으면 온몸 슬롯에, 움직이는 중이면 상체 슬롯에 넣고(걷는 중에 쳐도 다리는 걷는
	 * 동작을 이어 감), 죽음은 온몸 슬롯에 넣는다.
	 * 뼈대에 Abdomen이 없으면(몬스터, 동물) 섞지 않고 이동 → 상체 슬롯 → 온몸 슬롯 → 출력이라, 동작이 온몸에 든다.
	 * 상체 슬롯은 뼈대의 슬롯 그룹에 등록하고 뼈대를 저장한다. 블렌드 스페이스를 만든 뒤에 부른다.
	 */
	bool CreateAnimBlueprint(const FCreature& Creature)
	{
		const FString Folder(Creature.Folder);
		const FString Source(Creature.Source);
		USkeleton* Skeleton = LoadObject<USkeleton>(nullptr, *FString::Printf(TEXT("%s/%s_Skeleton.%s_Skeleton"), *Folder, *Source, *Source));
		UBlendSpace* Locomotion = LoadObject<UBlendSpace>(nullptr, *FString::Printf(TEXT("%s/BS_%s_Locomotion.BS_%s_Locomotion"), *Folder, Creature.Name, Creature.Name));
		if (!Skeleton || !Locomotion)
		{
			UE_LOG(LogMmoCreateCharacterAssets, Error, TEXT("%s: the skeleton or the blend space is missing."), *Folder);
			return false;
		}

		// 애니메이션 블루프린트의 컴파일은 속성 접근 편집기(플러그인 PropertyAccessEditor, .uproject에서 켬)를 쓰는데, 커맨드렛에서는
		// 그 모듈이 아직 로드되지 않았으므로 먼저 로드한다.
		FModuleManager::Get().LoadModuleChecked(TEXT("PropertyAccessEditor"));
		FModuleManager::Get().LoadModuleChecked(TEXT("AnimGraph"));

		const FString Name = FString::Printf(TEXT("ABP_%s"), Creature.Name);
		const FString PackageName = Folder / Name;
		const FString Filename = FPackageName::LongPackageNameToFilename(PackageName, FPackageName::GetAssetPackageExtension());
		IFileManager::Get().Delete(*Filename, false, true, true);
		UPackage* Package = CreatePackage(*PackageName);
		UAnimBlueprintFactory* Factory = NewObject<UAnimBlueprintFactory>();
		Factory->ParentClass = UMmoAnimInstance::StaticClass();
		Factory->TargetSkeleton = Skeleton;
		Factory->BlueprintType = BPTYPE_Normal;
		UAnimBlueprint* Blueprint = Cast<UAnimBlueprint>(Factory->FactoryCreateNew(UAnimBlueprint::StaticClass(), Package, *Name, RF_Public | RF_Standalone, nullptr, GWarn));
		UEdGraph* Graph = nullptr;
		for (UEdGraph* Candidate : Blueprint ? Blueprint->FunctionGraphs : TArray<TObjectPtr<UEdGraph>>())
		{
			Graph = Candidate->GetFName() == UEdGraphSchema_K2::GN_AnimGraph ? Candidate : Graph;
		}
		UAnimGraphNode_Root* Root = nullptr;
		for (UEdGraphNode* Node : Graph ? Graph->Nodes : TArray<TObjectPtr<UEdGraphNode>>())
		{
			Root = Root ? Root : Cast<UAnimGraphNode_Root>(Node);
		}
		if (!Root)
		{
			UE_LOG(LogMmoCreateCharacterAssets, Error, TEXT("Could not create %s with an anim graph."), *PackageName);
			return false;
		}

		// 동작을 상체에만 넣는 슬롯은 뼈대의 슬롯 그룹에 있어야 몽타주가 그 슬롯을 찾는다.
		Skeleton->RegisterSlotNode(UMmoAnimInstance::UpperSlotName);
		if (!Save(Skeleton->GetPackage(), Skeleton, FPackageName::LongPackageNameToFilename(Skeleton->GetPackage()->GetName(), FPackageName::GetAssetPackageExtension())))
		{
			return false;
		}

		const UEdGraphSchema* Schema = Graph->GetSchema();
		const bool bSplit = Skeleton->GetReferenceSkeleton().FindBoneIndex(UMmoAnimInstance::UpperBodyBone) != INDEX_NONE;
		// 이동 블렌드 스페이스(속도로 섞음). 포즈 핀은 하나에만 이을 수 있어 하체와 상체에 하나씩 둔다.
		auto Locomotion2 = [&](int32 PosY) -> UEdGraphPin*
		{
			FGraphNodeCreator<UAnimGraphNode_BlendSpacePlayer> PlayerCreator(*Graph);
			UAnimGraphNode_BlendSpacePlayer* Player = PlayerCreator.CreateNode();
			Player->Node.SetBlendSpace(Locomotion);
			Player->NodePosX = -900;
			Player->NodePosY = PosY;
			PlayerCreator.Finalize();
			if (bSplit)
			{
				// 재생 빠르기는 기본으로 숨은 핀이다. 핀을 다시 만들므로 잇기 전에 연다.
				for (FOptionalPinFromProperty& Pin : Player->ShowPinForProperties)
				{
					Pin.bShowPin |= Pin.PropertyName == TEXT("PlayRate");
				}
				Player->ReconstructNode();
			}
			const auto Bind = [&](FName Variable, const TCHAR* Name, int32 Y)
			{
				FGraphNodeCreator<UK2Node_VariableGet> Creator(*Graph);
				UK2Node_VariableGet* Value = Creator.CreateNode();
				Value->VariableReference.SetSelfMember(Variable);
				Value->NodePosX = -1200;
				Value->NodePosY = Y;
				Creator.Finalize();
				UEdGraphPin* In = PinOf(*Player, Name, EGPD_Input);
				return In && Schema->TryCreateConnection(Value->GetValuePin(), In);
			};
			const bool bBound = Bind(GET_MEMBER_NAME_CHECKED(UMmoAnimInstance, Speed), TEXT("X"), PosY)
				&& (!bSplit || Bind(GET_MEMBER_NAME_CHECKED(UMmoAnimInstance, StrideRate), TEXT("PlayRate"), PosY + 100));
			return bBound ? PinOf(*Player, TEXT("Pose"), EGPD_Output) : nullptr;
		};
		auto MakeSlot = [&](FName SlotName, int32 PosX, int32 PosY)
		{
			FGraphNodeCreator<UAnimGraphNode_Slot> SlotCreator(*Graph);
			UAnimGraphNode_Slot* Slot = SlotCreator.CreateNode();
			Slot->Node.SlotName = SlotName;
			Slot->NodePosX = PosX;
			Slot->NodePosY = PosY;
			SlotCreator.Finalize();
			return Slot;
		};

		UAnimGraphNode_Slot* Full = MakeSlot(UMmoAnimInstance::SlotName, 0, 0);
		UEdGraphPin* Result = PinOf(*Root, TEXT("Result"), EGPD_Input);
		UEdGraphPin* FullIn = PinOf(*Full, TEXT("Source"), EGPD_Input);
		UEdGraphPin* FullOut = PinOf(*Full, TEXT("Pose"), EGPD_Output);
		if (!bSplit)
		{
			// 상체가 따로 없는 뼈대: 이동 → 상체 슬롯 → 온몸 슬롯 → 출력.
			UEdGraphPin* Moving = Locomotion2(0);
			UAnimGraphNode_Slot* Action = MakeSlot(UMmoAnimInstance::UpperSlotName, -300, 0);
			UEdGraphPin* ActionIn = PinOf(*Action, TEXT("Source"), EGPD_Input);
			UEdGraphPin* ActionOut = PinOf(*Action, TEXT("Pose"), EGPD_Output);
			if (!Moving || !Result || !FullIn || !FullOut || !ActionIn || !ActionOut || !Schema->TryCreateConnection(Moving, ActionIn)
				|| !Schema->TryCreateConnection(ActionOut, FullIn) || !Schema->TryCreateConnection(FullOut, Result))
			{
				UE_LOG(LogMmoCreateCharacterAssets, Error, TEXT("Could not wire the anim graph of %s."), *PackageName);
				return false;
			}
		}
		else
		{
			UEdGraphPin* Lower = Locomotion2(0);
			UEdGraphPin* UpperSource = Locomotion2(300);
			UAnimGraphNode_Slot* Upper = MakeSlot(UMmoAnimInstance::UpperSlotName, -600, 300);
			// 상체로 동작을 트는 동안에도 상체의 이동을 흘린다. 멈춰 두면 동작이 끝난 뒤 팔과 다리의 걸음이 어긋난 채로 남는다.
			Upper->Node.bAlwaysUpdateSourcePose = true;

			FGraphNodeCreator<UAnimGraphNode_LayeredBoneBlend> BlendCreator(*Graph);
			UAnimGraphNode_LayeredBoneBlend* Blend = BlendCreator.CreateNode();
			Blend->Node.LayerSetup[0].BranchFilters.Add({ UMmoAnimInstance::UpperBodyBone, 0 });
			// 상체의 회전은 부모(골반) 기준으로 섞어, 움직이며 튼 동작의 가슴이 엉덩이에 대해 동작에 든 만큼만 돈다. 메시 공간으로 섞으면 비스듬히 선
			// 대기·달리기의 골반 위에 동작의 가슴 방향이 그대로 얹혀, 기사(UAL)의 베기에서 상체만 반 바퀴 가까이 비틀렸다(107).
			Blend->Node.bMeshSpaceRotationBlend = false;
			Blend->NodePosX = -300;
			BlendCreator.Finalize();

			UEdGraphPin* UpperIn = PinOf(*Upper, TEXT("Source"), EGPD_Input);
			UEdGraphPin* UpperOut = PinOf(*Upper, TEXT("Pose"), EGPD_Output);
			UEdGraphPin* Base = PinOf(*Blend, TEXT("BasePose"), EGPD_Input);
			UEdGraphPin* Layer = PinOf(*Blend, TEXT("BlendPoses_0"), EGPD_Input);
			UEdGraphPin* BlendOut = PinOf(*Blend, TEXT("Pose"), EGPD_Output);
			if (!Lower || !UpperSource || !Result || !UpperIn || !UpperOut || !Base || !Layer || !BlendOut || !FullIn || !FullOut
				|| !Schema->TryCreateConnection(Lower, Base) || !Schema->TryCreateConnection(UpperSource, UpperIn) || !Schema->TryCreateConnection(UpperOut, Layer)
				|| !Schema->TryCreateConnection(BlendOut, FullIn) || !Schema->TryCreateConnection(FullOut, Result))
			{
				UE_LOG(LogMmoCreateCharacterAssets, Error, TEXT("Could not wire the anim graph of %s."), *PackageName);
				return false;
			}
		}

		FKismetEditorUtilities::CompileBlueprint(Blueprint);
		if (Blueprint->Status == BS_Error)
		{
			UE_LOG(LogMmoCreateCharacterAssets, Error, TEXT("%s did not compile."), *PackageName);
			return false;
		}
		return Save(Package, Blueprint, Filename);
	}

	bool SavePoint(USkeletalMesh* Mesh, FName Name, FName Joint, FVector Local)
	{
		USkeletalMeshSocket* Socket = Mesh->FindSocket(Name);
		if (Socket && Socket->GetOuter() != Mesh)
		{
			UE_LOG(LogMmoCreateCharacterAssets, Error, TEXT("Shared skeleton already has this socket"));
			return false;
		}
		if (Socket && Socket->BoneName == Joint && Socket->RelativeLocation.Equals(Local, .0001))
		{
			return true;
		}
		if (!Socket)
		{
			Socket = NewObject<USkeletalMeshSocket>(Mesh);
			Socket->SocketName = Name;
			Socket->BoneName = Joint;
			Mesh->AddSocket(Socket, false);
		}
		Socket->BoneName = Joint;
		Socket->RelativeLocation = Local;
		Mesh->MarkPackageDirty();
		UPackage* Package = Mesh->GetPackage();
		FSavePackageArgs Args;
		Args.TopLevelFlags = RF_Public | RF_Standalone;
		const FString Filename = FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetAssetPackageExtension());
		if (!UPackage::SavePackage(Package, Mesh, *Filename, Args))
		{
			return false;
		}
		return true;
	}

	// 장전된 화살에 강체로 묶인 삼각형만 꺼내 같은 재질로 굽는다. 비행 중에는 화살촉이 원점이고 +X로 날아간다.
	UStaticMesh* BuildElfArrow(USkeletalMesh& Mesh, float Scale)
	{
		static const FName Joint(TEXT("nocked_arrow"));
		const int32 Bone = Mesh.GetRefSkeleton().FindBoneIndex(Joint);
		const FSkeletalMeshModel* Model = Mesh.GetImportedModel();
		if (Bone == INDEX_NONE || !Model || Model->LODModels.IsEmpty())
		{
			return nullptr;
		}
		const FSkeletalMeshLODModel& Lod = Model->LODModels[0];
		TArray<FVector3f> Points;
		TArray<FVector3f> Normals;
		TArray<FVector2f> UVs;
		TArray<int32> Indices;
		UMaterialInterface* Material = nullptr;
		for (const FSkelMeshSection& Section : Lod.Sections)
		{
			const int32 LocalBone = Section.BoneMap.IndexOfByKey(Bone);
			if (LocalBone == INDEX_NONE)
			{
				continue;
			}
			const int32 Start = Points.Num();
			TMap<uint32, int32> Map;
			for (int32 I = 0; I < Section.SoftVertices.Num(); ++I)
			{
				const FSoftSkinVertex& V = Section.SoftVertices[I];
				uint16 WeightBone = 0;
				if (V.GetRigidWeightBone(WeightBone) && WeightBone == LocalBone)
				{
					Map.Add(Section.BaseVertexIndex + I, Points.Add(V.Position));
					Normals.Add(FVector3f(V.TangentZ));
					UVs.Add(V.UVs[0]);
				}
			}
			if (Points.Num() == Start)
			{
				continue;
			}
			UMaterialInterface* Slot = Mesh.GetMaterials()[Section.MaterialIndex].MaterialInterface.Get();
			if (!Slot || (Material && Material != Slot))
			{
				return nullptr;
			}
			Material = Slot;
			for (uint32 T = 0; T < Section.NumTriangles; ++T)
			{
				const uint32 I = Section.BaseIndex + T * 3;
				const int32* A = Map.Find(Lod.IndexBuffer[I]);
				const int32* B = Map.Find(Lod.IndexBuffer[I + 1]);
				const int32* C = Map.Find(Lod.IndexBuffer[I + 2]);
				if (A && B && C)
				{
					Indices.Append({ *A, *B, *C });
				}
				else if (A || B || C)
				{
					// 활이나 시위 쪽에 이어진 면을 조용히 잘라내지 않는다.
					return nullptr;
				}
			}
		}
		if (!Material || Indices.IsEmpty())
		{
			return nullptr;
		}
		// 날과 꼬리의 폭에 영향받지 않도록 맨 앞 0.5mm의 정점으로 화살촉 중심을 구한다.
		const FVector3f Nock(Mesh.GetComposedRefPoseMatrix(Joint).GetOrigin());
		float Reach = 0.f;
		for (const FVector3f& P : Points)
		{
			Reach = FMath::Max(Reach, (P - Nock).Size() * Scale);
		}
		if (!FMath::IsNearlyEqual(Reach, 72.f, 1.f))
		{
			UE_LOG(LogMmoCreateCharacterAssets, Error, TEXT("Invalid elf arrow length %.2f cm"), Reach);
			return nullptr;
		}
		FBox3f TipBounds(ForceInit);
		for (const FVector3f& P : Points)
		{
			if ((P - Nock).Size() * Scale >= Reach - .05f)
			{
				TipBounds += P;
			}
		}
		const FVector3f Tip = TipBounds.GetCenter();
		const FQuat4f Turn = FQuat4f::FindBetweenNormals((Tip - Nock).GetSafeNormal(), FVector3f::ForwardVector);
		for (int32 I = 0; I < Points.Num(); ++I)
		{
			Points[I] = Turn.RotateVector(Points[I] - Tip) * Scale;
			Normals[I] = Turn.RotateVector(Normals[I]);
		}
		UE_LOG(LogMmoCreateCharacterAssets, Display, TEXT("Elf arrow: %.2f cm, %d triangles, %s"), Reach, Indices.Num() / 3, *GetNameSafe(Material));
		return MmoMeshBuilder::Create(TEXT("/Game/Characters/Archer/SM_ElfArrow"), Points, UVs, Indices, Material, false, Normals);
	}


	// 공격과 공통 기술의 16프레임, 화살비의 12프레임에서 잰 화살촉 중심이다. 발사 직후 작아지는 화살 대신 활의 뼈에 둔다.
	bool BakeArrow(UMmoEntityVisuals& Visuals)
	{
		FMmoEntityVisual* Row = Visuals.Rows.FindByPredicate([](const FMmoEntityVisual& Hero)
		{
			return Hero.Kind == UMmoEntityVisuals::PlayerKind() && Hero.Key == UMmoEntityVisuals::ArcherKey();
		});
		USkeletalMesh* Mesh = Row ? Row->Mesh.LoadSynchronous() : nullptr;
		const FName Joint(TEXT("Weapon_L"));
		if (!Mesh || Mesh->GetRefSkeleton().FindBoneIndex(Joint) == INDEX_NONE)
		{
			UE_LOG(LogMmoCreateCharacterAssets, Error, TEXT("Missing archer bow joint"));
			return false;
		}
		Row->Arrow = BuildElfArrow(*Mesh, Row->Scale);
		if (!Row->Arrow)
		{
			UE_LOG(LogMmoCreateCharacterAssets, Error, TEXT("Could not extract the nocked elf arrow."));
			return false;
		}
		const double Scale = Mesh->GetComposedRefPoseMatrix(Joint).GetMaximumAxisScale() * Row->Scale;
		return Scale > UE_SMALL_NUMBER && SavePoint(Mesh, UMmoEntityVisuals::ArrowPoint, Joint, FVector(-2.915, -5.079, 10.697) / Scale);
	}

	// 칼날 끝은 손잡이 뼈에서 가장 먼 무기 정점이다. 선택창과 전투 모두 같은 메시를 사용한다.
	bool BakeSwordPoint(const UMmoEntityVisuals& Visuals)
	{
		const FMmoEntityVisual* Row = Visuals.Find(UMmoEntityVisuals::PlayerKind(), UMmoEntityVisuals::KnightKey());
		USkeletalMesh* Mesh = Row ? Row->Mesh.LoadSynchronous() : nullptr;
		const FName Joint(TEXT("Weapon_R"));
		const int32 Bone = Mesh ? Mesh->GetRefSkeleton().FindBoneIndex(Joint) : INDEX_NONE;
		if (Bone == INDEX_NONE || !Mesh->GetResourceForRendering() || Mesh->GetResourceForRendering()->LODRenderData.IsEmpty())
		{
			UE_LOG(LogMmoCreateCharacterAssets, Error, TEXT("Missing knight weapon joint or LOD"));
			return false;
		}
		const auto Ref = Mesh->GetComposedRefPoseMatrix(Bone);
		const FSkeletalMeshLODRenderData& Lod = Mesh->GetResourceForRendering()->LODRenderData[0];
		const auto& Positions = Lod.StaticVertexBuffers.PositionVertexBuffer;
		FVector Tip = Ref.GetOrigin();
		for (const FSkelMeshRenderSection& Section : Lod.RenderSections)
		{
			if (GetNameSafe(Mesh->GetMaterials()[Section.MaterialIndex].MaterialInterface.Get()).EndsWith(TEXT("_Weapon")))
			{
				for (uint32 I = Section.BaseVertexIndex; I < Section.BaseVertexIndex + Section.NumVertices; ++I)
				{
					const FVector Point(Positions.VertexPosition(I));
					if (FVector::DistSquared(Point, Ref.GetOrigin()) > FVector::DistSquared(Tip, Ref.GetOrigin()))
					{
						Tip = Point;
					}
				}
			}
		}
		const double Reach = FVector::Distance(Tip, Ref.GetOrigin()) * Row->Scale;
		UE_LOG(LogMmoCreateCharacterAssets, Display, TEXT("Sword point %s, reach %.2f cm"), *Tip.ToString(), Reach);
		if (Reach < 70. || Reach > 105.)
		{
			UE_LOG(LogMmoCreateCharacterAssets, Error, TEXT("Unexpected sword length"));
			return false;
		}
		return SavePoint(Mesh, UMmoEntityVisuals::SwordPoint, Joint, Ref.InverseTransformPosition(Tip));
	}

	/** 지팡이 보석에 속한 렌더 정점의 경계 중심을 해당 무기를 움직이는 본으로 옮긴다. */
	bool BakeFoci(const UMmoEntityVisuals& Visuals)
	{
		const int32 Monster = UMmoEntityVisuals::MonsterKind();
		for (const auto& Id : TArray<TPair<int32, int32>>{{UMmoEntityVisuals::PlayerKind(), UMmoEntityVisuals::MageKey()}, {Monster, 22}, {Monster, 23}})
		{
			const FMmoEntityVisual* Row = Visuals.Find(Id.Key, Id.Value);
			USkeletalMesh* Mesh = Row ? Row->Mesh.LoadSynchronous() : nullptr;
			if (!Mesh || !Mesh->GetResourceForRendering() || Mesh->GetResourceForRendering()->LODRenderData.IsEmpty())
			{
				UE_LOG(LogMmoCreateCharacterAssets, Error, TEXT("Missing staff mesh %d"), Id.Value);
				return false;
			}
			const bool bMage = Id.Key != Monster;
			const FName Joint(bMage ? TEXT("Weapon_R") : TEXT("Hand_R"));
			const FSkeletalMeshLODRenderData& Lod = Mesh->GetResourceForRendering()->LODRenderData[0];
			const auto& Positions = Lod.StaticVertexBuffers.PositionVertexBuffer;
			const auto& UVs = Lod.StaticVertexBuffers.StaticMeshVertexBuffer;
			FBox Gem(ForceInit);
			int32 Count = 0;
			for (const FSkelMeshRenderSection& Section : Lod.RenderSections)
			{
				const auto& Slot = Mesh->GetMaterials()[Section.MaterialIndex];
				const FString Name = GetNameSafe(Slot.MaterialInterface.Get());
				if (!(bMage ? Name.EndsWith(TEXT("_Weapon")) : Name.EndsWith(TEXT("PetalScepter")) || Name.EndsWith(TEXT("WispStaff"))))
				{
					continue;
				}
				for (uint32 I = Section.BaseVertexIndex; I < Section.BaseVertexIndex + Section.NumVertices; ++I)
				{
					// 천체 장비의 발광 띠는 가로 8칸 중 끝 2칸, 두 술사의 보석은 세로 6칸 중 3번째다.
					const FVector2f UV = UVs.GetVertexUV(I, 0);
					if (bMage ? UV.X >= .75f : FMath::FloorToInt((1.f - UV.Y) * 6.f) == 2)
					{
						Gem += FVector(Positions.VertexPosition(I));
						++Count;
					}
				}
			}
			const int32 Bone = Mesh->GetRefSkeleton().FindBoneIndex(Joint);
			const double Width = Gem.IsValid ? Gem.GetSize().GetMax() * Row->Scale : 0.;
			if (Bone == INDEX_NONE || Count < 8 || Width < 3. || Width > 42.)
			{
				UE_LOG(LogMmoCreateCharacterAssets, Error, TEXT("Invalid focus for %s: bone %d, %d points, size %.2f"), *Mesh->GetName(), Bone, Count, Width);
				return false;
			}
			const FVector Local = Mesh->GetComposedRefPoseMatrix(Bone).InverseTransformPosition(Gem.GetCenter());
			UE_LOG(LogMmoCreateCharacterAssets, Display, TEXT("Focus %s: %d points, size %.2f cm, center %s"), *Mesh->GetName(), Count, Width, *Gem.GetCenter().ToString());
			if (!SavePoint(Mesh, UMmoEntityVisuals::FocusSocket, Joint, Local))
			{
				return false;
			}
		}
		return true;
	}


	// 전체 생성과 전용 동작만 교체하는 경우 모두 같은 직업별 표로 연결한다.
	bool BindPlayerMotions(UMmoEntityVisuals& Visuals, TConstArrayView<FCreature> Creatures)
	{
		const struct FPlayerSkill { int32 Key; int32 Id; const TCHAR* Clip; } Skills[] = {
			{ UMmoEntityVisuals::KnightKey(), 102, TEXT("Bash") },
			{ UMmoEntityVisuals::KnightKey(), 103, TEXT("Aegis") },
			{ UMmoEntityVisuals::KnightKey(), 104, TEXT("Whirl") },
			{ UMmoEntityVisuals::KnightKey(), 105, TEXT("Hamstring") },
			{ UMmoEntityVisuals::KnightKey(), 106, TEXT("Fury") },
			{ UMmoEntityVisuals::MageKey(), 201, TEXT("Bolt") },
			{ UMmoEntityVisuals::MageKey(), 202, TEXT("Meteor") },
			{ UMmoEntityVisuals::MageKey(), 203, TEXT("Heal") },
			{ UMmoEntityVisuals::MageKey(), 204, TEXT("Frost") },
			{ UMmoEntityVisuals::MageKey(), 205, TEXT("Pyro") },
			{ UMmoEntityVisuals::MageKey(), 206, TEXT("Spirit") },
			{ UMmoEntityVisuals::ArcherKey(), 302, TEXT("Snare") },
			{ UMmoEntityVisuals::ArcherKey(), 303, TEXT("Hawk") },
			{ UMmoEntityVisuals::ArcherKey(), 304, TEXT("Rain") },
			{ UMmoEntityVisuals::ArcherKey(), 305, TEXT("Silence") },
			{ UMmoEntityVisuals::ArcherKey(), 306, TEXT("Star") }
		};
		for (const FPlayerSkill& Skill : Skills)
		{
			const FCreature* Source = Creatures.FindByPredicate([&](const FCreature& Creature)
			{
				return Creature.Kind == UMmoEntityVisuals::PlayerKind() && Creature.Keys.Contains(Skill.Key);
			});
			FMmoEntityVisual* Row = Visuals.Rows.FindByPredicate([&](const FMmoEntityVisual& Candidate)
			{
				return Candidate.Kind == UMmoEntityVisuals::PlayerKind() && Candidate.Key == Skill.Key;
			});
			USkeletalMesh* Body = Row ? Row->Mesh.LoadSynchronous() : nullptr;
			UAnimSequence* Clip = Source ? FindClip(*Source, Skill.Clip) : nullptr;
			if (!Body || !Clip || Body->GetSkeleton() != Clip->GetSkeleton())
			{
				UE_LOG(LogMmoCreateCharacterAssets, Error, TEXT("Missing or incompatible skill animation %s"), Skill.Clip);
				return false;
			}
			Row->SkillMotions.Add(Skill.Id, TSoftObjectPtr<UAnimSequence>(Clip));
		}
		return true;
	}

	bool BindQuake(UMmoEntityVisuals& Visuals)
	{
		FMmoEntityVisual* Giant = Visuals.Rows.FindByPredicate([](const FMmoEntityVisual& Row)
		{
			return Row.Kind == UMmoEntityVisuals::MonsterKind() && Row.Key == 10;
		});
		UAnimSequence* Motion = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Creatures/StoneGiant/Yeti_Anim_MonsterArmature_Quake.Yeti_Anim_MonsterArmature_Quake"));
		USkeletalMesh* Body = Giant ? Giant->Mesh.LoadSynchronous() : nullptr;
		if (!Body || !Motion || Motion->GetSkeleton() != Body->GetSkeleton() || !FMath::IsNearlyEqual(Motion->GetPlayLength(), 1.6f))
		{
			UE_LOG(LogMmoCreateCharacterAssets, Error, TEXT("Missing or invalid StoneGiant quake"));
			return false;
		}
		Giant->SkillMotions.Add(901, TSoftObjectPtr<UAnimSequence>(Motion));
		return true;
	}

	/** 표현 표를 만든다. 블렌드 스페이스와 애니메이션 블루프린트를 만든 뒤에 부른다. */
	bool CreateVisuals(TConstArrayView<FCreature> Creatures)
	{
		const FString PackageName = FPackageName::ObjectPathToPackageName(FString(UMmoEntityVisuals::Path));
		const FString Filename = FPackageName::LongPackageNameToFilename(PackageName, FPackageName::GetAssetPackageExtension());
		IFileManager::Get().Delete(*Filename, false, true, true);
		UPackage* Package = CreatePackage(*PackageName);
		UMmoEntityVisuals* Visuals = NewObject<UMmoEntityVisuals>(Package, *FPackageName::GetShortName(PackageName), RF_Public | RF_Standalone);
		// 종류마다의 자리 표시(73): 서는 개체는 원기둥, 채집물은 원뿔, 바닥 아이템은 상자, 소환수(95)는 구이고 색으로 종류를 가른다.
		// 머티리얼은 나타나고 사라질 수 있는 개체용(59. create_entity_materials.py)이다. 맵의 자리 표시는 불투명한 M_Placeholder다.
		Visuals->PlaceholderMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_EntityPlaceholder.M_EntityPlaceholder"));
		const FVector Standing(0.6, 0.6, 1.8);
		const struct { int32 Kind; const TCHAR* Shape; FLinearColor Color; FVector Scale; } Placeholders[] = {
			{ UMmoEntityVisuals::PlayerKind(), TEXT("Cylinder"), FLinearColor(0.25f, 0.5f, 1.0f), Standing },
			{ UMmoEntityVisuals::MonsterKind(), TEXT("Cylinder"), FLinearColor(0.9f, 0.25f, 0.2f), Standing },
			{ UMmoEntityVisuals::NpcKind(), TEXT("Cylinder"), FLinearColor(0.3f, 0.8f, 0.35f), Standing },
			{ UMmoEntityVisuals::GatherNodeKind(), TEXT("Cone"), FLinearColor(0.6f, 0.45f, 0.25f), FVector(1.0, 1.0, 1.2) },
			{ UMmoEntityVisuals::GroundItemKind(), TEXT("Cube"), FLinearColor(1.0f, 0.85f, 0.2f), FVector(0.35, 0.35, 0.35) },
			{ UMmoEntityVisuals::SummonKind(), TEXT("Sphere"), FLinearColor(0.65f, 0.35f, 0.95f), FVector(0.8, 0.8, 0.8) },
		};
		for (const auto& Placeholder : Placeholders)
		{
			UStaticMesh* Shape = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), Placeholder.Shape, Placeholder.Shape));
			if (!Shape || !Visuals->PlaceholderMaterial)
			{
				UE_LOG(LogMmoCreateCharacterAssets, Error, TEXT("The engine shape %s or /Game/Materials/M_EntityPlaceholder (create_entity_materials.py) is missing."), Placeholder.Shape);
				return false;
			}
			Visuals->Placeholders.Add({ Placeholder.Kind, Shape, Placeholder.Color, Placeholder.Scale });
		}
		// 무기(34): 종 → 메시의 줄을 Weapons에 더하면 그 메시를 손에 붙인다. 지금은 줄이 없어 캐릭터 팩에 구워진 검과 지팡이를 쓴다(91).

		for (const FCreature& Creature : Creatures)
		{
			const FString Folder(Creature.Folder);
			// 공용 골격만 쓰는 모델은 별도 본체를 읽고, 전용 골격은 동작과 같은 폴더에서 찾는다.
			const FString MeshPath = Folder.StartsWith(TEXT("/Game/Creatures/"))
				? FString::Printf(TEXT("/Game/Characters/Cast/%s/%s.%s"), Creature.Name, Creature.Name, Creature.Name)
				: FString::Printf(TEXT("%s/%s.%s"), *Folder, Creature.Source, Creature.Source);
			USkeletalMesh* Mesh = LoadObject<USkeletalMesh>(nullptr, *MeshPath);
			UClass* Animation = LoadObject<UClass>(nullptr, *FString::Printf(TEXT("%s/ABP_%s.ABP_%s_C"), *Folder, Creature.Name, Creature.Name));
			UAnimSequence* SelectionIdle = FindClip(Creature, Creature.SelectionIdle);
			UAnimSequence* Attack = FindClip(Creature, Creature.Attack);
			UAnimSequence* Death = FindClip(Creature, Creature.Death);
			// 전투에 참여하지 않는 펫에는 대기와 이동만 있다.
			const bool bMissingAction = Creature.Kind != UMmoEntityVisuals::PetKind() && (!Attack || !Death);
			if (!Mesh || !Animation || bMissingAction || (Creature.Hit && !FindClip(Creature, Creature.Hit)) || (Creature.Skill && !FindClip(Creature, Creature.Skill))
				|| (Creature.Cast && !FindClip(Creature, Creature.Cast)) || (Creature.Gather && !FindClip(Creature, Creature.Gather))
				|| (Creature.SelectionIdle && !SelectionIdle))
			{
				UE_LOG(LogMmoCreateCharacterAssets, Error, TEXT("%s: the mesh, the anim blueprint or an animation is missing."), *Folder);
				return false;
			}
			// 바인드 포즈의 높이(가져온 단위)로 원하는 키를 나눠 크기 배수를 정한다. 팩마다 단위와 키가 다르다.
			const double BindHeight = Mesh->GetImportedBounds().BoxExtent.Z * 2.0;
			const float Scale = Creature.Height > 0.0f ? static_cast<float>(Creature.Height * 100.0 / BindHeight) : Creature.Scale;
			UE_LOG(LogMmoCreateCharacterAssets, Display, TEXT("%s: bind pose %.1f units tall, bottom %.1f, scale %.3f"), Creature.Name, BindHeight,
				Mesh->GetImportedBounds().Origin.Z - Mesh->GetImportedBounds().BoxExtent.Z, Scale);
			const auto Soft = [](UAnimSequence* Sequence) { return TSoftObjectPtr<UAnimSequence>(Sequence); };
			for (const int32 Key : Creature.Keys)
			{
				FMmoEntityVisual& Row = Visuals->Rows.AddDefaulted_GetRef();
				Row.Kind = Creature.Kind;
				Row.Key = Key;
				Row.Mesh = Mesh;
				Row.Animation = TSoftClassPtr<UMmoAnimInstance>(FSoftObjectPath(Animation));
				Row.SelectionIdle = Soft(SelectionIdle);
				Row.Attack = Soft(Attack);
				if (FCString::Strcmp(Creature.Name, TEXT("GoblinArcher")) == 0 || (Row.Kind == UMmoEntityVisuals::PlayerKind() && Key == UMmoEntityVisuals::ArcherKey()))
				{
					if (Row.Kind == UMmoEntityVisuals::MonsterKind())
					{
						Row.Arrow = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Characters/Cast/GoblinArcher/MoonleafArrow.MoonleafArrow"));
					}
					Row.ArrowTrail = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Characters/Cast/GoblinArcher/MoonleafTrail.MoonleafTrail"));
					if (!Row.ArrowTrail || (Row.Kind == UMmoEntityVisuals::MonsterKind() && !Row.Arrow))
					{
						UE_LOG(LogMmoCreateCharacterAssets, Error, TEXT("Missing archer projectile meshes."));
						return false;
					}
				}
				Row.Hit = Soft(FindClip(Creature, Creature.Hit));
				Row.Death = Soft(Death);
				Row.Skill = Soft(FindClip(Creature, Creature.Skill));
				Row.Cast = Soft(FindClip(Creature, Creature.Cast));
				Row.Gather = Soft(FindClip(Creature, Creature.Gather));
				Row.Scale = Scale;
			}
		}
		// 움직이지 않는 개체(91): 채집물의 키는 GatherNodes의 id, 바닥 아이템은 공용 주머니와 금화의 두 모양을 쓴다.
		// 메시는 Scripts/import_props.py가 크기와 원점을 맞춰 /Game/Props/에 가져온 것이다.
		const struct { int32 Kind; int32 Key; const TCHAR* Name; } Props[] = {
			{ UMmoEntityVisuals::GatherNodeKind(), 1, TEXT("gather_pine") },
			{ UMmoEntityVisuals::GatherNodeKind(), 2, TEXT("gather_copper") },
			{ UMmoEntityVisuals::GatherNodeKind(), 3, TEXT("gather_mugwort") },
			{ UMmoEntityVisuals::GatherNodeKind(), 4, TEXT("gather_oak") },
			{ UMmoEntityVisuals::GatherNodeKind(), 5, TEXT("gather_iron") },
			{ UMmoEntityVisuals::GatherNodeKind(), 6, TEXT("gather_ginseng") },
			{ UMmoEntityVisuals::GroundItemKind(), 0, TEXT("ground_item") },
			{ UMmoEntityVisuals::GroundItemKind(), 4001, TEXT("SM_GoldPile") },
		};
		for (const auto& Prop : Props)
		{
			UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Props/%s.%s"), Prop.Name, Prop.Name));
			if (!Mesh)
			{
				UE_LOG(LogMmoCreateCharacterAssets, Error, TEXT("/Game/Props/%s is missing. Run Scripts/import_props.py first."), Prop.Name);
				return false;
			}
			FMmoEntityVisual& Row = Visuals->Rows.AddDefaulted_GetRef();
			Row.Kind = Prop.Kind;
			Row.Key = Prop.Key;
			Row.Prop = Mesh;
		}
		return BindPlayerMotions(*Visuals, Creatures) && BindQuake(*Visuals) && BakeFoci(*Visuals) && BakeSwordPoint(*Visuals) && BakeArrow(*Visuals) && Save(Package, Visuals, Filename);
	}
}

UMmoCreateCharacterAssetsCommandlet::UMmoCreateCharacterAssetsCommandlet()
{
	IsClient = false;
	IsEditor = true;
	IsServer = false;
	LogToConsole = true;
}

int32 UMmoCreateCharacterAssetsCommandlet::Main(const FString& Params)
{
	const bool bArrow = FParse::Param(*Params, TEXT("ArrowOnly"));
	if (bArrow || FParse::Param(*Params, TEXT("QuakeOnly")))
	{
		UMmoEntityVisuals* Visuals = LoadObject<UMmoEntityVisuals>(nullptr, UMmoEntityVisuals::Path);
		if (!Visuals || !(bArrow ? BakeArrow(*Visuals) : BindQuake(*Visuals)))
		{
			return 1;
		}
		UPackage* Package = Visuals->GetPackage();
		const FString File = FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetAssetPackageExtension());
		FSavePackageArgs Args;
		Args.TopLevelFlags = RF_Public | RF_Standalone;
		return UPackage::SavePackage(Package, Visuals, *File, Args) ? 0 : 1;
	}
	if (FParse::Param(*Params, TEXT("SwordOnly")))
	{
		const UMmoEntityVisuals* Visuals = LoadObject<UMmoEntityVisuals>(nullptr, UMmoEntityVisuals::Path);
		return Visuals && BakeSwordPoint(*Visuals) ? 0 : 1;
	}
	if (FParse::Param(*Params, TEXT("FocusOnly")))
	{
		const UMmoEntityVisuals* Visuals = LoadObject<UMmoEntityVisuals>(nullptr, UMmoEntityVisuals::Path);
		return Visuals && BakeFoci(*Visuals) ? 0 : 1;
	}
	const int32 Player = UMmoEntityVisuals::PlayerKind();
	const int32 Monster = UMmoEntityVisuals::MonsterKind();
	// 몬스터의 키는 Monsters의 id, NPC는 Npcs의 id(경비병 넷이 3–6), 소환수는 몬스터 템플릿의 id다. 이동 속도는 데이터의 speed(m/s)다.
	// 플레이어는 import_characters.py가, 나머지는 import_creatures.py가 가져온 폴더다(원본은 docs/art.md). 기사는 Blender의 모델(투구까지 키 1)에
	// UAL의 동작을 옮긴 것이라 1.8배이고(export_knight.py) 피격 동작이 있다. 마법사(System G6)는 바인드 포즈의 발바닥부터 머리 끝까지
	// 421 단위를 1.8 m로 줄인 값이다(98. 모자가 머리 위로 나와 높이로 정하지 않음). 피격 동작은 그 팩에 없다.
	const auto People = [](const TCHAR* Name, const TCHAR* Source, TArray<int32> Keys, float MoveSpeed, const TCHAR* Attack = TEXT("Punch"))
	{
		return FCreature{ nullptr, Name, Source, UMmoEntityVisuals::NpcKind(), MoveTemp(Keys), 1.8f, 1.0f, MoveSpeed, TEXT("Idle"), TEXT("Walk"), Attack, TEXT("RecieveHit"), TEXT("Defeat") };
	};
	TArray<FCreature> Creatures = {
		{ TEXT("/Game/Characters/Knight"), TEXT("Knight"), TEXT("knight"), Player, { UMmoEntityVisuals::KnightKey() }, 0.0f, 1.8f, RunSpeed,
			TEXT("Idle"), TEXT("Run"), TEXT("Attack"), TEXT("Hit"), TEXT("Death"), TEXT("Skill"), nullptr, TEXT("Gather"), TEXT("SelectionIdle") },
		{ TEXT("/Game/Characters/Mage"), TEXT("Mage"), TEXT("mage"), Player, { UMmoEntityVisuals::MageKey() }, 0.0f, 1.8f, RunSpeed,
			TEXT("Idle"), TEXT("Run"), TEXT("Attack"), TEXT("Hit"), TEXT("Death"), TEXT("Skill"), TEXT("Cast"), TEXT("Gather"), TEXT("SelectionIdle") },
		{ TEXT("/Game/Characters/Archer"), TEXT("Archer"), TEXT("archer"), Player, { UMmoEntityVisuals::ArcherKey() }, 0.0f, 1.8f, RunSpeed,
			TEXT("Idle"), TEXT("Run"), TEXT("Attack"), TEXT("Hit"), TEXT("Death"), TEXT("Skill"), nullptr, TEXT("Gather"), TEXT("SelectionIdle") },
		{ nullptr, TEXT("Slime"), TEXT("Slime"), Monster, { 1 }, 0.7f, 1.0f, 250.0f, TEXT("Slime_Idle"), TEXT("Slime_Walk"), TEXT("Slime_Attack"), TEXT("Slime_Hit"), TEXT("Slime_Death") },
		{ nullptr, TEXT("Mushroom"), TEXT("Mushnub"), Monster, { 2 }, 1.0f, 1.0f, 250.0f, TEXT("Idle"), TEXT("Walk"), TEXT("Bite_Front"), TEXT("HitRecieve"), TEXT("Death") },
		{ nullptr, TEXT("Boar"), TEXT("Bull"), Monster, { 3 }, 1.1f, 1.0f, 350.0f, TEXT("Idle"), TEXT("Walk"), TEXT("Attack_Headbutt"), TEXT("Idle_HitReact_Left"), TEXT("Death") },
		{ nullptr, TEXT("Goblin"), TEXT("Goblin_Male"), Monster, { 4 }, 1.3f, 1.0f, 300.0f, TEXT("Idle"), TEXT("Walk"), TEXT("Punch"), TEXT("RecieveHit"), TEXT("Defeat") },
		{ nullptr, TEXT("Wolf"), TEXT("Wolf"), Monster, { 5 }, 1.1f, 1.0f, 400.0f, TEXT("Idle"), TEXT("Walk"), TEXT("Attack"), TEXT("Idle_HitReact_Left"), TEXT("Death") },
		{ nullptr, TEXT("GoblinArcher"), TEXT("Goblin_Female"), Monster, { 6 }, 1.3f, 1.0f, 300.0f, TEXT("Idle"), TEXT("Walk"), TEXT("Shoot_OneHanded"), TEXT("RecieveHit"), TEXT("Defeat") },
		{ nullptr, TEXT("Orc"), TEXT("Orc"), Monster, { 7 }, 2.0f, 1.0f, 300.0f, TEXT("Idle"), TEXT("Walk"), TEXT("Punch"), TEXT("HitReact"), TEXT("Death") },
		{ nullptr, TEXT("Skeleton"), TEXT("Skeleton"), Monster, { 8 }, 1.8f, 1.0f, 350.0f, TEXT("Skeleton_Idle"), TEXT("Skeleton_Running"), TEXT("Skeleton_Attack"), TEXT("Skeleton_Hit"), TEXT("Skeleton_Death") },
		{ nullptr, TEXT("Troll"), TEXT("Cyclops"), Monster, { 9 }, 2.6f, 1.0f, 300.0f, TEXT("Idle"), TEXT("Walk"), TEXT("Bite_InPlace"), TEXT("HitRecieve"), TEXT("Death") },
		{ nullptr, TEXT("StoneGiant"), TEXT("Yeti"), Monster, { 10 }, 4.5f, 1.0f, 300.0f, TEXT("Idle"), TEXT("Walk"), TEXT("Bite_InPlace"), TEXT("HitRecieve"), TEXT("Death") },
		{ TEXT("/Game/Characters/Cast/Spirit/Familiar"), TEXT("Spirit"), TEXT("Spirit"), UMmoEntityVisuals::SummonKind(), { 12 }, 1.4f, 1.0f, 700.0f, TEXT("Idle"), TEXT("Walk"), TEXT("Attack"), TEXT("Hit"), TEXT("Death") },
		// 펫은 주인의 달리기 속도에서 추적 동작을 온전히 재생한다.
		{ TEXT("/Game/Characters/Cast/Cat/Familiar"), TEXT("Cat"), TEXT("Cat"), UMmoEntityVisuals::PetKind(), { 1 }, 0.5f, 1.0f, RunSpeed, TEXT("Idle"), TEXT("Walk"), nullptr, nullptr, nullptr },
		{ TEXT("/Game/Characters/Cast/Owl/Familiar"), TEXT("Owl"), TEXT("Owl"), UMmoEntityVisuals::PetKind(), { 2 }, 0.45f, 1.0f, RunSpeed, TEXT("Idle"), TEXT("Walk"), nullptr, nullptr, nullptr },
		People(TEXT("Merchant"), TEXT("OldClassy_Male"), { 1 }, 300.0f),
		People(TEXT("Keeper"), TEXT("Worker_Male"), { 2 }, 300.0f),
		People(TEXT("Guard"), TEXT("Knight_Male"), { 3, 4, 5, 6 }, 550.0f),
		People(TEXT("Crafter"), TEXT("Viking_Male"), { 7 }, 300.0f),
		People(TEXT("QuestGiver"), TEXT("Wizard"), { 8 }, 300.0f),
	};
	// 지역별 몬스터는 자체 골격을 쓰므로 메시와 클립, 블루프린트를 같은 폴더에 둔다.
	const int32 RegionalStart = Creatures.Num();
	const FString Manifest = FPaths::ProjectDir() / TEXT("../art/models/field/reserve/rig/cast.json");
	FString Json;
	TSharedPtr<FJsonObject> Regional;
	if (!FFileHelper::LoadFileToString(Json, *Manifest) ||
		!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Regional) || !Regional.IsValid())
	{
		UE_LOG(LogMmoCreateCharacterAssets, Error, TEXT("Invalid regional cast: %s"), *Manifest);
		return 1;
	}
	for (const auto& Entry : Regional->Values)
	{
		const auto& Model = Entry.Value->AsObject();
		const int32 Key = Model->GetIntegerField(TEXT("id"));
		const float Height = Model->GetNumberField(TEXT("height"));
		const float Speed = Model->GetNumberField(TEXT("speed")) * 100.;
		if (Key <= 0 || Height <= 0 || Speed <= 0 ||
			Creatures.ContainsByPredicate([&](const FCreature& C) { return C.Kind == Monster && C.Keys.Contains(Key); }))
		{
			UE_LOG(LogMmoCreateCharacterAssets, Error, TEXT("Invalid monster %s (%d)"), *Entry.Key, Key);
			return 1;
		}
		// 키 문자열은 이 명령이 끝날 때까지 Regional이 소유한다.
		Creatures.Add(FCreature{ nullptr, *Entry.Key, *Entry.Key, Monster, { Key }, Height, 1.f, Speed,
			TEXT("Idle"), TEXT("Walk"), TEXT("Attack"), TEXT("Hit"), TEXT("Death") });
	}
	TArray<FString> Folders;
	Folders.Reserve(Creatures.Num());
	for (int32 Index = 0; Index < Creatures.Num(); ++Index)
	{
		FCreature& Creature = Creatures[Index];
		if (!Creature.Folder)
		{
			const TCHAR* Base = Index >= RegionalStart ? TEXT("/Game/Characters/Cast") : TEXT("/Game/Creatures");
			Creature.Folder = *Folders.Add_GetRef(FString::Printf(TEXT("%s/%s"), Base, Creature.Name));
		}
	}
	// 직업 데이터와 메시를 따로 들여올 수 있다. 본체를 가져오기 전에는 이 직업의 표현 행을 만들지 않는다.
	if (FParse::Param(*Params, TEXT("PlayerLODs")))
	{
		for (const FCreature& Creature : Creatures)
		{
			if (Creature.Kind != Player)
			{
				continue;
			}
			const FString Path = FString::Printf(TEXT("%s/%s.%s"), Creature.Folder, Creature.Source, Creature.Source);
			USkeletalMesh* Mesh = LoadObject<USkeletalMesh>(nullptr, *Path);
			if (!Mesh || Mesh->GetLODNum() != 3)
			{
				UE_LOG(LogMmoCreateCharacterAssets, Error, TEXT("Expected three LODs for %s"), *Path);
				return 1;
			}
			// 화면을 크게 채운 선택창은 원본, 필드의 작은 개체만 단계별로 단순화한다.
			Mesh->Modify();
			for (int32 Index = 1; Index <= 2; ++Index)
			{
				FSkeletalMeshLODInfo* Info = Mesh->GetLODInfo(Index);
				Info->ScreenSize.Default = Index == 1 ? .19f : .105f;
				Info->LODHysteresis = .009f;
			}
			Mesh->PostEditChange();
			UPackage* Package = Mesh->GetPackage();
			if (!Save(Package, Mesh, FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetAssetPackageExtension())))
			{
				return 1;
			}
		}
		return 0;
	}
	// 저장된 표현 표를 그대로 읽는다. 경비병처럼 여러 행에서 쓰는 메시는 한 번만 센다.
	if (FParse::Param(*Params, TEXT("ReportTriangles")))
	{
		const UMmoEntityVisuals* Table = LoadObject<UMmoEntityVisuals>(nullptr, UMmoEntityVisuals::Path);
		if (!Table)
		{
			return 1;
		}
		for (const FCreature& Creature : Creatures)
		{
			const FMmoEntityVisual* Row = Table->Find(Creature.Kind, Creature.Keys[0]);
			USkeletalMesh* Mesh = Row ? Row->Mesh.LoadSynchronous() : nullptr;
			const FSkeletalMeshModel* Model = Mesh ? Mesh->GetImportedModel() : nullptr;
			const FSkeletalMeshRenderData* Render = Mesh ? Mesh->GetResourceForRendering() : nullptr;
			if (!Model || Model->LODModels.Num() == 0 || !Render || Render->LODRenderData.IsEmpty())
			{
				UE_LOG(LogMmoCreateCharacterAssets, Error, TEXT("No imported LOD for %s"), Creature.Name);
				return 1;
			}
			// UV와 법선 경계에서 나뉜 정점을 포함한다. 장비가 양손에 있어도 모든 섹션을 함께 센다.
			const FSkeletalMeshLODRenderData& Lod = Render->LODRenderData[0];
			for (const FSkelMeshRenderSection& Section : Lod.RenderSections)
			{
				if (!Mesh->GetMaterials().IsValidIndex(Section.MaterialIndex))
				{
					UE_LOG(LogMmoCreateCharacterAssets, Error, TEXT("Invalid LOD0 material index for %s"), Creature.Name);
					return 1;
				}
				const FName Slot = Mesh->GetMaterials()[Section.MaterialIndex].MaterialSlotName;
				UE_LOG(LogMmoCreateCharacterAssets, Display, TEXT("Vertices %s LOD0 %s %u"), Creature.Name, *Slot.ToString(), Section.NumVertices);
			}
			UE_LOG(LogMmoCreateCharacterAssets, Display, TEXT("Vertices %s LOD0 Total %u"), Creature.Name, Lod.GetNumVertices());
			if (Creature.Kind == Player && Lod.GetNumVertices() > 10000)
			{
				UE_LOG(LogMmoCreateCharacterAssets, Error, TEXT("LOD0 exceeds 10000 vertices including equipment for %s"), Creature.Name);
				return 1;
			}
			for (int32 Index = 0; Index < Model->LODModels.Num(); ++Index)
			{
				uint32 Total = 0;
				for (const FSkelMeshSection& Section : Model->LODModels[Index].Sections)
				{
					Total += Section.NumTriangles;
				}
				UE_LOG(LogMmoCreateCharacterAssets, Display, TEXT("Triangles %s LOD%d %u %s"), Creature.Name, Index, Total, *Mesh->GetPathName());
			}
		}
		return 0;
	}
	if (FParse::Param(*Params, TEXT("PlayerMotionsOnly")))
	{
		UMmoEntityVisuals* Visuals = LoadObject<UMmoEntityVisuals>(nullptr, UMmoEntityVisuals::Path);
		if (!Visuals || !BindPlayerMotions(*Visuals, Creatures))
		{
			return 1;
		}
		UPackage* Package = Visuals->GetPackage();
		const FString File = FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetAssetPackageExtension());
		FSavePackageArgs Args;
		Args.TopLevelFlags = RF_Public | RF_Standalone;
		return UPackage::SavePackage(Package, Visuals, *File, Args) ? 0 : 1;
	}
	if (FParse::Param(*Params, TEXT("VisualsOnly")))
	{
		return CreateVisuals(Creatures) ? 0 : 1;
	}
	FString Companion;
	if (FParse::Value(*Params, TEXT("Companion="), Companion))
	{
		const FCreature* Selected = Creatures.FindByPredicate([&](const FCreature& C)
		{
			return Companion == C.Name && (C.Kind == UMmoEntityVisuals::PetKind() || C.Kind == UMmoEntityVisuals::SummonKind())
				&& FString(C.Folder).EndsWith(TEXT("/Familiar"));
		});
		if (!Selected)
		{
			UE_LOG(LogMmoCreateCharacterAssets, Error, TEXT("Unknown companion: %s"), *Companion);
			return 1;
		}
		return CreateLocomotion(*Selected) && CreateAnimBlueprint(*Selected) && CreateVisuals(Creatures) ? 0 : 1;
	}
	bool bOk = true;
	const int32 First = FParse::Param(*Params, TEXT("RegionalOnly")) ? RegionalStart : 0;
	for (int32 Index = First; Index < Creatures.Num(); ++Index)
	{
		const FCreature& Creature = Creatures[Index];
		bOk &= CreateLocomotion(Creature) && CreateAnimBlueprint(Creature);
	}
	return bOk && CreateVisuals(Creatures) ? 0 : 1;
}
