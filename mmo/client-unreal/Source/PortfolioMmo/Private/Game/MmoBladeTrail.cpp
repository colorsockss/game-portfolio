#include "Game/MmoBladeTrail.h"

#include "Animation/AnimNotifyLibrary.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"

namespace
{
	// 노티파이 객체는 같은 클립을 트는 개체들이 공유한다. 잔상은 개체별 메시 아래에서만 찾는다.
	UStaticMeshComponent* FindTrail(USkeletalMeshComponent& Mesh, const UStaticMesh* Ribbon)
	{
		for (USceneComponent* Child : Mesh.GetAttachChildren())
		{
			UStaticMeshComponent* Trail = Cast<UStaticMeshComponent>(Child);
			if (IsValid(Trail) && Trail->GetStaticMesh() == Ribbon && Ribbon)
			{
				return Trail;
			}
		}
		return nullptr;
	}
}

void UMmoBladeTrail::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration,
	const FAnimNotifyEventReference& EventReference)
{
	if (!TrailMesh || !MeshComp->GetOwner() || FindTrail(*MeshComp, TrailMesh))
	{
		return;
	}
	UStaticMeshComponent* Trail = NewObject<UStaticMeshComponent>(MeshComp->GetOwner(), NAME_None, RF_Transient);
	Trail->SetupAttachment(MeshComp);
	Trail->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Trail->SetGenerateOverlapEvents(false);
	Trail->SetCanEverAffectNavigation(false);
	Trail->SetCastShadow(false);
	Trail->SetStaticMesh(TrailMesh);
	Trail->RegisterComponent();
}

void UMmoBladeTrail::NotifyTick(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float FrameDeltaTime,
	const FAnimNotifyEventReference& EventReference)
{
	if (UStaticMeshComponent* Trail = FindTrail(*MeshComp, TrailMesh))
	{
		const float Phase = UAnimNotifyLibrary::GetCurrentAnimationNotifyStateTimeRatio(EventReference);
		const float Fade = FMath::SmoothStep(0.f, .18f, Phase) * (1.f - FMath::SmoothStep(.7f, 1.f, Phase));
		// M_Fx의 0~3은 색과 불투명도, 4는 띠의 진행률이다. 머리가 끝을 지난 뒤 꼬리도 사라진다.
		Trail->SetCustomPrimitiveDataVector4(0, FVector4(TrailColor.R * Fade, TrailColor.G * Fade, TrailColor.B * Fade, TrailColor.A));
		Trail->SetCustomPrimitiveDataFloat(4, Phase);
	}
}

void UMmoBladeTrail::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
	const FAnimNotifyEventReference& EventReference)
{
	if (UStaticMeshComponent* Trail = FindTrail(*MeshComp, TrailMesh))
	{
		Trail->DestroyComponent();
	}
}
