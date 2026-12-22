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
	for (int32 Key : { UMmoEntityVisuals::KnightKey(), UMmoEntityVisuals::MageKey(), UMmoEntityVisuals::ArcherKey() })
	{
		const FMmoEntityVisual* Player = Visuals->Find(UMmoEntityVisuals::PlayerKind(), Key);
		if (!TestNotNull(TEXT("Player visuals exist"), Player))
		{
			return false;
		}
		if (Key == UMmoEntityVisuals::ArcherKey())
		{
			TestTrue(TEXT("Archer uses the dedicated elf model"), Player->Mesh.ToSoftObjectPath().GetAssetName() == TEXT("archer"));
			TestFalse(TEXT("Archer projectile is assigned"), Player->Arrow == nullptr);
			TestFalse(TEXT("Archer trail is assigned"), Player->ArrowTrail == nullptr);
		}
		USkeletalMesh* Body = Player->Mesh.LoadSynchronous();
		if (TestNotNull(TEXT("Player preview mesh loads"), Body))
		{
			TestFalse(TEXT("Playable characters use their class meshes"), Body->GetPathName().Contains(TEXT("/Cast/")));
			TestEqual(TEXT("Player mesh has near, mid and far LODs"), Body->GetLODNum(), 3);
			if (Key != UMmoEntityVisuals::MageKey())
			{
				const bool bKnight = Key == UMmoEntityVisuals::KnightKey();
				const auto Clip = Player->SkillMotions.FindRef(bKnight ? 104 : 304);
				UAnimSequence* Motion = Clip.LoadSynchronous();
				TestTrue(TEXT("Area animation is preloaded with the class"), Player->Paths().Contains(Clip.ToSoftObjectPath()));
				TestTrue(TEXT("Dedicated area animation matches the class"), Motion && Motion != Player->Skill.Get() &&
					Motion->GetSkeleton() == Body->GetSkeleton() && Motion->GetName().EndsWith(bKnight ? TEXT("_Whirl") : TEXT("_Rain")));
				TestTrue(TEXT("Area animation keeps the release timing"), Motion &&
					FMath::IsNearlyEqual(Motion->GetPlayLength(), bKnight ? 34.f / 30.f : 1.1f, .001f));
			}
			else
			{
				const TPair<int32, float> Durations[] = {
					{ 201, 1.2f }, { 202, 2.3f }, { 203, 1.76f }, { 204, 1.4f }, { 205, 2.9f }, { 206, 2.9f }
				};
				for (const auto& Entry : Durations)
				{
					auto Clip = Player->SkillMotions.FindRef(Entry.Key);
					TestTrue(TEXT("Mage skill is preloaded with the class"), Player->Paths().Contains(Clip.ToSoftObjectPath()));
					if (UAnimSequence* Motion = Clip.LoadSynchronous())
					{
						TestTrue(TEXT("Mage skill matches its skeleton"), Motion->GetSkeleton() == Body->GetSkeleton());
						TestTrue(TEXT("Mage skill keeps its original timing"), FMath::IsNearlyEqual(Motion->GetPlayLength(), Entry.Value, 0.001f));
					}
					else
					{
						AddError(FString::Printf(TEXT("Missing mage motion for skill %d"), Entry.Key));
					}
				}
			}
			for (auto Clip : { Player->SelectionIdle, Player->Attack, Player->Hit, Player->Skill, Player->Death, Player->Gather })
			{
				if (UAnimSequence* Action = Clip.LoadSynchronous())
				{
					TestTrue(TEXT("Player animation matches the class skeleton"), Body->GetSkeleton() == Action->GetSkeleton());
					TestTrue(TEXT("Player animation has motion frames"), Action->GetPlayLength() > 0.f);
				}
				else
				{
					AddError(TEXT("Missing player animation"));
				}
			}
		}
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
