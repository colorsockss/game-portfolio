// 표현 표(UMmoEntityVisuals)를 엔진 안에서 확인하는 자동 테스트: 줄의 에셋 목록(Paths)이 그 줄의 소프트 참조를 빠짐없이 싣는지.
// `UnrealEditor-Cmd … -ExecCmds="Automation RunTests Mmo; Quit"`로 돌린다(mmo/MANUAL.md의 명령 표).
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Animation/AnimSequence.h"
#include "Data/GameData.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StreamableManager.h"
#include "Game/MmoEntityVisuals.h"
#include "Game/MmoStrikes.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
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
					FMath::IsNearlyEqual(Motion->GetPlayLength(), bKnight ? 35.f / 30.f : 1.1f, .001f));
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

	// 동작은 데이터의 맞는 때와 끝나는 때에 맞춰 튼다. 둘이 크게 벌어지면 너무 빨리 감기거나 늘어진다.
	TArray<uint8> Bytes;
	portfolio::mmo::data::Skills Skills;
	TestTrue(TEXT("The skills table loads"), FFileHelper::LoadFileToArray(Bytes, *(FPaths::ProjectDir() / TEXT("../shared/data/files/Skills.bytes"))) &&
		Skills.ParseFromArray(Bytes.GetData(), Bytes.Num()));
	for (const portfolio::mmo::data::SkillsRow& Skill : Skills.rows())
	{
		const FMmoEntityVisual* Look = Skill.has_class_() ? Visuals->Find(UMmoEntityVisuals::PlayerKind(), Skill.class_()) : nullptr;
		const UAnimSequence* Dedicated = Look ? Look->SkillMotions.FindRef(Skill.id()).LoadSynchronous() : nullptr;
		if (const UAnimSequence* Motion = Dedicated ? Dedicated : Look ? Look->Skill.LoadSynchronous() : nullptr)
		{
			// 화살과 불덩이는 손을 떠나는 때가 동작의 때다.
			const float Hit = (Skill.cast_ms() + Skill.hit_delay_ms()) * .001f - MmoStrikes::Flight(Skill.id()) + MmoStrikes::Throw(Skill.id());
			const MmoStrikes::FPace Pace = MmoStrikes::Pace(MmoStrikes::Authored(0, Skill.id()), Motion->GetPlayLength(), Hit, (Skill.cast_ms() + Skill.action_ms()) * .001f);
			TestTrue(FString::Printf(TEXT("Skill %u keeps a believable pace (%.2f, %.2f)"), Skill.id(), Pace.Rate, Pace.Recovery), Pace.Rate >= 1.f && Pace.Rate <= 2.6f && Pace.Recovery >= .95f && Pace.Recovery <= 1.5f);
			TestTrue(FString::Printf(TEXT("Skill %u strikes on its authored pose"), Skill.id()), FMath::IsNearlyEqual(Pace.At(Hit), MmoStrikes::Authored(0, Skill.id()), .001f));
			TestTrue(FString::Printf(TEXT("Skill %u settles when the next one may start"), Skill.id()), FMath::IsNearlyEqual(Pace.At((Skill.cast_ms() + Skill.action_ms()) * .001f), Motion->GetPlayLength() - MmoStrikes::Settle, .001f));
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
