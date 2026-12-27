#pragma once

#include "CoreMinimal.h"

class UMaterialInterface;
class UStaticMesh;

/** 코드로 정한 삼각형으로 스태틱 메시 에셋을 만든다(휘두름의 호 105, 땅 106). */
namespace MmoMeshBuilder
{
	/**
	 * 점(cm)과 UV(점마다 하나), 삼각형(점 번호 셋씩. 위에서 볼 때 시계 방향이 앞면)으로 PackageName(/Game/…)의 메시를 새로 만들어 저장한다.
	 * Normals가 있으면 조각 경계에서도 같은 법선을 쓴다. 비어 있으면 메시에서 계산한다. Colors가 있으면 그 값이 셰이더의 정점 색으로 그대로 간다. bCollision이면 삼각형 그대로를 충돌로 쓴다(땅). 실패하면 nullptr.
	 */
	UStaticMesh* Create(const FString& PackageName, const TArray<FVector3f>& Positions, const TArray<FVector2f>& UVs, const TArray<int32>& Triangles,
		UMaterialInterface* Material, bool bCollision, TConstArrayView<FVector3f> Normals = {}, TConstArrayView<FColor> Colors = {});

	/**
	 * Source의 LOD 0에서 Keep이 고른 삼각형(재질 슬롯, 중심 cm, 첫 점의 UV를 받음)만 담은 메시를 새로 만들어 저장한다. 점의 자리와 재질은 원본 그대로다.
	 * Margin(cm)은 재질이 점을 움직이는 만큼 컬링 상자를 넓힌다. 고른 삼각형이 없거나 실패하면 nullptr.
	 */
	UStaticMesh* Slice(const UStaticMesh& Source, const FString& PackageName, TFunctionRef<bool(FName, const FVector3f&, const FVector2f&)> Keep, const FVector& Margin);
}
