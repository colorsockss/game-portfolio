// 표현 표(UMmoEntityVisuals)를 엔진 안에서 확인하는 자동 테스트: 줄의 에셋 목록(Paths)이 그 줄의 소프트 참조를 빠짐없이 싣는지.
// `UnrealEditor-Cmd … -ExecCmds="Automation RunTests Mmo; Quit"`로 돌린다(mmo/MANUAL.md의 명령 표).
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Animation/AnimSequence.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StreamableManager.h"
#include "Game/MmoEntityVisuals.h"
#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMmoLookPathsTest, "Mmo.Look.Paths", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMmoLookPathsTest::RunTest(const FString& Parameters)
{
	const UMmoEntityVisuals* Visuals = LoadObject<UMmoEntityVisuals>(nullptr, UMmoEntityVisuals::Path);
	if (!TestNotNull(TEXT("The visuals table loads"), Visuals))
	{
		return false;
	}
	const FMmoEntityVisual* Knight = Visuals->Find(UMmoEntityVisuals::PlayerKind(), UMmoEntityVisuals::KnightKey());
	if (!TestNotNull(TEXT("Knight visuals exist"), Knight))
	{
		return false;
	}
	USkeletalMesh* Body = Knight->Mesh.LoadSynchronous();
	UAnimSequence* Idle = Knight->SelectionIdle.LoadSynchronous();
	if (TestNotNull(TEXT("Knight preview mesh loads"), Body) && TestNotNull(TEXT("Knight selection idle loads"), Idle))
	{
		TestTrue(TEXT("Selection idle matches the knight skeleton"), Body->GetSkeleton() == Idle->GetSkeleton());
		TestTrue(TEXT("Selection idle has motion frames"), Idle->GetPlayLength() > 0.f);
	}

	FStreamableManager Streamable;
	for (const FMmoEntityVisual& Row : Visuals->Rows)
	{
		const TArray<FSoftObjectPath> Paths = Row.Paths();
		const TSharedPtr<FStreamableHandle> Held = Paths.IsEmpty() ? nullptr : Streamable.RequestSyncLoad(Paths);
		// 줄에 소프트 참조를 더하고 Paths에 넣지 않으면 여기서 걸린다(필드를 리플렉션으로 돈다).
		for (TFieldIterator<FSoftObjectProperty> Field(FMmoEntityVisual::StaticStruct()); Field; ++Field)
		{
			const FSoftObjectPtr& Reference = Field->GetPropertyValue_InContainer(&Row);
			if (!Reference.IsNull())
			{
				TestTrue(FString::Printf(TEXT("Row (%d, %d) lists %s in its paths"), Row.Kind, Row.Key, *Field->GetName()), Paths.Contains(Reference.ToSoftObjectPath()));
				TestNotNull(FString::Printf(TEXT("Row (%d, %d) loads %s"), Row.Kind, Row.Key, *Field->GetName()), Reference.Get());
			}
		}
	}
	return true;
}

#endif
