#include "Game/MmoCharacter.h"

#if !UE_BUILD_SHIPPING
#include "Algo/AllOf.h"
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Game/MmoAnimInstance.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"

namespace
{
	// 서버에 스킬을 요청하지 않고 현재 직업의 장비와 동작 슬롯으로 한 번 재생한다.
	void PreviewFieldMotion(const TArray<FString>& Args, UWorld* World)
	{
		if (Args.Num() != 1 || Args[0].IsEmpty() || !Algo::AllOf(Args[0], [](TCHAR C) { return FChar::IsAlnum(C); }))
		{
			UE_LOG(LogTemp, Warning, TEXT("Usage: MmoFieldMotion <clip>"));
			return;
		}
		APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
		AMmoCharacter* Hero = PC ? Cast<AMmoCharacter>(PC->GetPawn()) : nullptr;
		USkeletalMeshComponent* Body = Hero ? Hero->GetMesh() : nullptr;
		const USkeletalMesh* Mesh = Body ? Body->GetSkeletalMeshAsset() : nullptr;
		UMmoAnimInstance* Instance = Body ? Cast<UMmoAnimInstance>(Body->GetAnimInstance()) : nullptr;
		if (!Mesh || !Instance)
		{
			UE_LOG(LogTemp, Warning, TEXT("Enter the field and wait for the player mesh to load"));
			return;
		}
		const FString Path = Mesh->GetOutermost()->GetName() + TEXT("_Anim_Armature_") + Args[0];
		UAnimSequence* Sequence = LoadObject<UAnimSequence>(nullptr, *Path, nullptr, LOAD_NoWarn);
		if (!Sequence || Sequence->GetSkeleton() != Mesh->GetSkeleton())
		{
			UE_LOG(LogTemp, Warning, TEXT("Incompatible or missing field motion %s"), *Path);
			return;
		}
		// 30fps 원본에서 접근 보폭이 줄어드는 시점부터 이동 동작과 섞는다.
		const float EntrySeconds = Args[0] == TEXT("StepCleave") ? 35.f / 30.f :
			Args[0] == TEXT("PassCut") ? 14.f / 30.f : 0.f;
		Instance->PlayAction(Sequence, false, EntrySeconds);
		UE_LOG(LogTemp, Display, TEXT("Field motion %s at %.3f"), *Path, Instance->ActionTime(Sequence));
	}

	FAutoConsoleCommandWithWorldAndArgs GFieldMotionCommand(
		TEXT("MmoFieldMotion"), TEXT("Preview an animation on the local player."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&PreviewFieldMotion));
}
#endif
