#pragma once

#include "CoreMinimal.h"
#include "Game/MmoStrikes.h"

class UAnimSequenceBase;
class UMmoEntityVisuals;
class UMaterialInterface;
class UMmoAnimInstance;
class USkeletalMesh;
class USkeletalMeshComponent;
class UStaticMesh;
class UStaticMeshComponent;

/**
 * 개체 액터(내 캐릭터와 다른 개체)의 모습을 바꾸는 도우미. 무엇을 입힐지는 표현 표(UMmoEntityVisuals)가 정하고,
 * 언제 입힐지(불러오기가 끝났을 때)는 UMmoEntitySubsystem이 정한다. 액터는 스켈레탈 메시와 자리 표시 메시를 하나씩 가진다.
 */
namespace portfolio::mmo::data
{
	class ItemsRow;
}

namespace MmoCharacterLook
{
	/** 본체에 포함된 장비와 별도 장착한 무기에 같은 스트리밍 우선도를 적용한다. */
	void SetTextureScale(USkeletalMeshComponent& Body, UStaticMeshComponent* Weapon, float Scale);

	/** 서서히 나타나고 사라지는 시간(초. 59). 나를 가리는 맵의 것이 반투명해지는 것(97)도 같다. */
	constexpr float FadeSeconds = 0.3f;
	/**
	 * 사라진 정도를 읽는 커스텀 프리미티브 데이터의 칸(create_entity_materials.py): 캐릭터 머티리얼은 0, 개체의 자리 표시·무기·펫과
	 * 배경 머티리얼(채집물, 바닥 아이템, 카메라를 막는 맵의 것)은 3이다.
	 */
	constexpr int32 MeshFadeIndex = 0;
	/** 발광에 쓰는 1번 다음은 문양이 있는 몬스터의 개체별 피부색이다. */
	constexpr int32 HideVariationIndex = 2;
	constexpr int32 PlaceholderFadeIndex = 3;
	/** 직업 선택 화면에서 처음 눈을 깜박이는 월드 시각. 0이면 눈을 뜬다. */
	constexpr int32 BlinkStartIndex = 4;
	/** 보조 광원이 없는 품질에서 내 캐릭터와 무기를 재질로 밝히는 세기. 1을 넘는 만큼은 캐릭터 창의 가까운 시점에서 앞을 비춘다. */
	constexpr int32 HeroLightIndex = 5;

	/**
	 * 손의 무기(34). Item이 없으면 캐릭터 팩의 메시에 구워진 무기의 재질 칸(MI_<직업>_Weapon)을 Hidden(투명한 재질)으로 감춰 맨손이다. Item이 있으면
	 * 표현 표에 그 종(family)의 무기 메시가 있을 때 그것을 Weapon_R 뼈에 붙이고(없으면 만든다) 구운 무기를 감추며, 없으면 구운 무기를 보인다(91).
	 */
	void ShowWeapon(USkeletalMeshComponent& Mesh, TObjectPtr<UStaticMeshComponent>& Weapon, const portfolio::mmo::data::ItemsRow* Item, const UMmoEntityVisuals* Visuals,
		UMaterialInterface* Hidden);

	/** 자리 표시(종류마다의 도형과 색)를 보이고 스켈레탈 메시를 감춘다. 불러오는 동안과 표에 줄이 없는 개체가 이렇게 보인다. */
	void ShowPlaceholder(USkeletalMeshComponent& Mesh, UStaticMeshComponent& Placeholder, UStaticMesh* Shape, UMaterialInterface* Material, const FLinearColor& Color, const FVector& Scale);

	/** 불러온 메시와 애니메이션 블루프린트를 표현 표의 크기(Scale)로 입히고 자리 표시를 감춘다. */
	void Apply(USkeletalMeshComponent& Mesh, UStaticMeshComponent& Placeholder, USkeletalMesh* SkeletalMesh, TSubclassOf<UMmoAnimInstance> Animation, float Scale);

	/** 움직이지 않는 개체의 스태틱 메시(표현 표의 Prop)를 자리 표시 컴포넌트에 원본의 머티리얼로 바닥에 놓고 스켈레탈 메시를 감춘다. */
	void ApplyProp(USkeletalMeshComponent& Mesh, UStaticMeshComponent& Placeholder, UStaticMesh* Prop, float Scale);

	/** 속도(언리얼 단위/초)로 대기와 달리기를 섞는다. 0이 대기, 600(6 m/s)이 달리기다. */
	void SetSpeed(USkeletalMeshComponent& Mesh, double Speed);

	/** 공격·피격 같은 동작을 한 번 튼다. EntrySeconds까지는 움직이는 중에도 온몸으로 튼다. 맞는 자리(Windup초)까지는 Rate배로 튼다. 모습을 아직 입히지 않았으면(자리 표시) 아무것도 하지 않는다. */
	void PlayAction(USkeletalMeshComponent& Mesh, UAnimSequenceBase* Sequence, bool bLoop = false, float EntrySeconds = 0.f, float From = 0.f, const MmoStrikes::FPace& Pace = {});

	/** 트는 동작을 끊는다(시전의 끝과 취소). */
	void StopAction(USkeletalMeshComponent& Mesh);

	/**
	 * 쓰러뜨리거나(bDead) 일으킨다. 모습을 입혔으면 죽음 동작을 마지막 자세로 멈추고(bInstant면 처음부터 그 자세), 자리 표시면 도형을 눕힌다.
	 * Death가 nullptr이면 자리 표시만 다룬다.
	 */
	void SetDead(USkeletalMeshComponent& Mesh, UStaticMeshComponent& Placeholder, UAnimSequenceBase* Death, bool bDead, bool bInstant);

	/**
	 * 스켈레탈 메시 컴포넌트를 액터의 앞(+X)을 보게 둔다. Feet는 그 컴포넌트의 부모에서 발(지면)까지다.
	 * 들여온 메시는 +Y를 보므로(Unreal의 스켈레탈 메시 관례) 돌린다. 크기는 모습을 입힐 때 표현 표의 줄이 정한다(Apply).
	 */
	void SetUpBody(USkeletalMeshComponent& Mesh, const FVector& Feet);

	/** 자리 표시 컴포넌트를 사람 크기(지름 0.6 m, 높이 1.8 m)의 원기둥으로 둔다. Center는 그 컴포넌트에서 원기둥 가운데까지다. */
	void SetUpPlaceholder(UStaticMeshComponent& Placeholder, const FVector& Center);
}
