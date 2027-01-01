// 실제 저장된 에셋으로 지도, 마을 가림, 물가 마스크와 타격 효과를 검사한다.
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/StaticMesh.h"
#include "StaticMeshResources.h"
#include "Algo/Count.h"
#include "Animation/AnimNode_AssetPlayerBase.h"
#include "Animation/AnimSequence.h"
#include "Animation/BlendSpace1D.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkeletalMeshSocket.h"
#include "Engine/Texture2D.h"
#include "Game/MmoCues.h"
#include "Game/MmoEntityActor.h"
#include "Game/MmoArrowFlight.h"
#include "Game/MmoStrikes.h"
#include "Game/MmoEntityVisuals.h"
#include "Game/MmoFieldLayout.h"
#include "Game/MmoMapObject.h"
#include "Game/MmoGroundContacts.h"
#include "Game/MmoFootsteps.h"
#include "Components/BoxComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Game/MmoAnimInstance.h"
#include "Game/MmoCombatFacing.h"
#include "Game/MmoNpcFacing.h"
#include "Game/MmoPlayerCover.h"
#include "Game/MmoCompanionPlacement.h"
#include "Game/MmoCrowdSpacing.h"
#include "Camera/CameraComponent.h"
#include "DeviceProfiles/DeviceProfile.h"
#include "DeviceProfiles/DeviceProfileManager.h"
#include "HAL/IConsoleManager.h"
#include "Game/MmoCharacter.h"
#include "Game/MmoSwordWake.h"
#include "Materials/MaterialInterface.h"
#include "Misc/Crc.h"
#include "UI/MmoMapStamp.h"
#include "Screen/MmoScreens.h"
#include "UI/MmoUiPaths.h"
#include "UI/MmoHudTrim.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Blueprint/WidgetTree.h"
#include "UI/MmoStage.h"
#include "UI/MmoIcons.h"
#include "Misc/App.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMmoItemArtTest, "Mmo.Art.ItemMips", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMmoItemArtTest::RunTest(const FString& Parameters)
{
	const UMmoIcons* Icons = LoadObject<UMmoIcons>(nullptr, UMmoIcons::Path);
	if (!TestNotNull(TEXT("item icon table"), Icons))
	{
		return false;
	}
	TSet<FSoftObjectPath> Checked;
	for (const FMmoIcon& Row : Icons->Rows)
	{
		const FSoftObjectPath& Path = Row.Texture.ToSoftObjectPath();
		if (Row.Kind != EMmoIconKind::Item || Checked.Contains(Path))
		{
			continue;
		}
		Checked.Add(Path);
		const UTexture2D* Icon = Row.Texture.LoadSynchronous();
		if (!TestNotNull(*Path.ToString(), Icon))
		{
			continue;
		}
		TestTrue(*FString::Printf(TEXT("%s uses trilinear UI filtering"), *Icon->GetName()),
			Icon->LODGroup == TEXTUREGROUP_UI && Icon->Filter == TF_Trilinear);
#if WITH_EDITORONLY_DATA
		TestTrue(*FString::Printf(TEXT("%s retains the full source and derives mips"), *Icon->GetName()),
			Icon->Source.GetSizeX() == 256 && Icon->Source.GetSizeY() == 256
			&& Icon->MaxTextureSize == 128 && Icon->MipGenSettings != TMGS_NoMipmaps);
#endif
		if (FApp::CanEverRender())
		{
			const FTexturePlatformData* Built = Icon->GetPlatformData();
			TestTrue(*FString::Printf(TEXT("%s renders eight mips from 128 to 1"), *Icon->GetName()),
				Built && Built->SizeX == 128 && Built->SizeY == 128 && Built->Mips.Num() == 8);
		}
	}
	TestTrue(TEXT("all item families, consumables and materials are present"), Checked.Num() >= 51);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMmoSpacingTest, "Mmo.Art.CrowdSpacing", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMmoSpacingTest::RunTest(const FString& Parameters)
{
	using namespace MmoCrowdSpacing;
	const FVector Focus = FVector::ZeroVector;
	const FVector At(180., 0., 24.);
	FBody Close[] = { { 2, At, {}, 77. }, { 1, At, {}, 62. } };
	Separate(Close, Focus, FVector::ForwardVector);
	TestTrue(TEXT("Split coincident bodies"), (Close[1].Goal - Close[0].Goal).Size() > 120.);
	TestTrue(TEXT("Stable side regardless of input order"), Close[0].Id == 1 && Close[0].Goal.Y < 0.);
	for (const FBody& Body : Close)
	{
		TestTrue(TEXT("Keep attack radius"), FMath::IsNearlyEqual((Body.Point + Body.Goal).Size2D(), 180., .001));
		TestTrue(TEXT("Bounded shift"), Body.Goal.Size() <= MaxShift);
	}
	FBody Trio[] = { { 3, At, {}, 78. }, { 1, At, {}, 78. }, { 2, At, {}, 78. } };
	Separate(Trio, Focus, FVector::ForwardVector);
	TestTrue(TEXT("Center the middle attacker"), Trio[1].Goal.IsNearlyZero() &&
		Trio[0].Goal.Y < -67. && Trio[2].Goal.Y > 67.);
	FBody Four[] = { { 1, At, {}, 78. }, { 2, At, {}, 78. }, { 3, At, {}, 78. }, { 4, At, {}, 78. } };
	Separate(Four, Focus, FVector::ForwardVector);
	for (int32 I = 1; I < 4; ++I)
	{
		TestTrue(TEXT("Distribute a crowded arc"), Four[I].Goal.Y - Four[I - 1].Goal.Y > 42.);
	}
	for (FBody& Body : Four)
	{
		Body.Previous = Body.Goal;
	}
	Separate(Four, Focus, -FVector::ForwardVector);
	for (const FBody& Body : Four)
	{
		TestTrue(TEXT("Hold positions across camera changes"), Body.Previous.Equals(Body.Goal, .01));
	}
	const FVector Footing(175., -175., 18.);
	FBody Broad[] = { { 1, Footing, {}, 96., 0., BroadArc }, { 2, Footing, {}, 96., 0., BroadArc },
		{ 3, Footing, {}, 96., 0., BroadArc }, { 4, Footing, {}, 96., 0., BroadArc } };
	Separate(Broad, Focus, FVector::ForwardVector);
	for (int32 I = 0; I < 4; ++I)
	{
		const FVector Gap = Broad[I].Goal;
		TestTrue(TEXT("Broad melee keeps its attack distance and elevation"),
			FMath::IsNearlyEqual((Footing + Gap).Size2D(), Footing.Size2D(), .01) && Gap.Z == 0.);
		TestTrue(TEXT("Stay inside the melee arc"), Gap.Size() <= BroadArc);
		if (I > 0)
		{
			TestTrue(TEXT("Separate four broad attackers"), (Gap - Broad[I - 1].Goal).Size() > 105.);
		}
	}
	TestTrue(TEXT("Finite arc at the centre"), BroadShift(FVector::ZeroVector, 0., BroadArc).IsZero());
	FBody Clear[] = { { 1, At, {}, 65. }, { 2, At * 2., {}, 65. } };
	Separate(Clear, Focus, FVector::ForwardVector);
	FBody Occluded[] = { { 1, At, -FVector::RightVector * 20., 77. }, { 2, At, FVector::RightVector * 20., 62. } };
	Separate(Occluded, Focus, FVector::RightVector);
	TestTrue(TEXT("Taller silhouette behind"), Occluded[0].Goal.Y > 0. && Occluded[1].Goal.Y < 0.);
	TestTrue(TEXT("Leave separated bodies in place"), Clear[0].Goal.IsZero() && Clear[1].Goal.IsZero());
	FBody Bison[] = { { 2, FVector(66., 0., -90.), {}, 75., AnimalSpacing(114.) } };
	Separate(Bison, Focus, FVector::ForwardVector);
	TestTrue(TEXT("Separate horns from a nearby target within the cap"), Bison[0].Goal.Equals(FVector(86., 0., 0.), .01));
	Bison[0].Point.X = 32.;
	Bison[0].Reach = AnimalSpacing(142.);
	Bison[0].Goal = FVector::ZeroVector;
	Separate(Bison, Focus, FVector::ForwardVector);
	TestTrue(TEXT("Do not shift beyond the retreat limit"), Bison[0].Goal.Equals(FVector(MaxRetreat, 0., 0.), .01));
	Bison[0].Point = At;
	Bison[0].Goal = FVector::ZeroVector;
	Separate(Bison, Focus, FVector::ForwardVector);
	TestTrue(TEXT("Keep natural contact distance"), Bison[0].Goal.IsZero());
	Bison[0].Point = FVector(0., 1., -90.);
	Separate(Bison, Focus, FVector::ForwardVector);
	TestTrue(TEXT("Do not flip when passing through the centre"), Bison[0].Goal.IsZero());
	FBody Herd[] = { { 1, FVector(92., 0., 0.), {}, 65., AnimalSpacing(111.) },
		{ 2, FVector(92., 0., 0.), {}, 66., AnimalSpacing(116.) } };
	Separate(Herd, Focus, FVector::ForwardVector);
	TestTrue(TEXT("Arc and depth share the budget"), Herd[0].Goal.Y < 0. && Herd[1].Goal.Y > 0. &&
		Herd[0].Goal.Size() <= MaxRetreat + .001 && Herd[1].Goal.Size() <= MaxRetreat + .001);
	const FVector From(0., -41., 0.);
	const FVector To(0., 55., 0.);
	TestEqual(TEXT("Projectile starts at shifted source"), ShotShift(From, To, 0., 200.), From);
	TestEqual(TEXT("Smooth intermediate flight"), ShotShift(From, To, 100., 100.).Y, 7.);
	TestEqual(TEXT("Projectile arrives at shifted target"), ShotShift(From, To, 200., 0.), To);
	const auto Free = [](const FVector&) { return true; };
	const auto Wall = [](const FVector&) { return false; };
	TestTrue(TEXT("Limit a large correction during a hitch"), Ease({}, Broad[0].Goal, .75f, Free).Size() < 21.);
	TestTrue(TEXT("Block a wide arc at a wall"), Ease({}, Broad[0].Goal, .75f, Wall).IsZero());
	TestTrue(TEXT("Never step through a wall"), Ease({}, Close[0].Goal, .1f, Wall).IsZero());
	TestTrue(TEXT("Interpolate on approach"), Ease({}, Close[0].Goal, 1.f / 30.f, Free).Size() < 11.);
	TestTrue(TEXT("Return to native position"), Ease(Close[0].Goal, {}, 1.f, Free).IsZero());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMmoRunBlendTest, "Mmo.Art.RunBlend", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMmoRunBlendTest::RunTest(const FString& Parameters)
{
	for (const TCHAR* Class : {TEXT("Knight"), TEXT("Mage"), TEXT("Archer")})
	{
		const auto* Move = LoadObject<UBlendSpace1D>(nullptr, *FString::Printf(TEXT("/Game/Characters/%s/BS_%s_Locomotion.BS_%s_Locomotion"), Class, Class, Class));
		if (!TestNotNull(FString::Printf(TEXT("%s locomotion blend space"), Class), Move))
		{
			return false;
		}
		TestTrue(FString::Printf(TEXT("%s eases the transition to and from a run"), Class), Move->bTargetWeightInterpolationEaseInOut);
		TestEqual(FString::Printf(TEXT("%s sample weight speed"), Class), Move->TargetWeightInterpolationSpeedPerSec, 7.f);
		const int32 Key = FCString::Strcmp(Class, TEXT("Knight")) == 0 ? UMmoEntityVisuals::KnightKey() : UMmoEntityVisuals::MageKey();
		TestTrue(FString::Printf(TEXT("%s walk sample matches the walking speed"), Class), Move->GetBlendSamples().ContainsByPredicate([&](const FBlendSample& Sample)
		{
			return FMath::IsNearlyEqual(Sample.SampleValue.X, UMmoEntityVisuals::WalkSpeed(Key), .1);
		}));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMmoStrideAfterSkillTest, "Mmo.Art.StrideAfterSkill", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMmoStrideAfterSkillTest::RunTest(const FString& Parameters)
{
	const UMmoEntityVisuals* Visuals = LoadObject<UMmoEntityVisuals>(nullptr, UMmoEntityVisuals::Path);
	if (!TestNotNull(TEXT("entity visuals"), Visuals))
	{
		return false;
	}
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	ON_SCOPE_EXIT
	{
		World->DestroyWorld(false);
	};
	for (const FMmoEntityVisual& Row : Visuals->Rows)
	{
		if (Row.Kind != UMmoEntityVisuals::PlayerKind())
		{
			continue;
		}
		USkeletalMeshComponent* Body = NewObject<USkeletalMeshComponent>(World->SpawnActor<AActor>());
		Body->SetSkeletalMesh(Row.Mesh.LoadSynchronous());
		Body->SetAnimInstanceClass(Row.Animation.LoadSynchronous());
		Body->RegisterComponentWithWorld(World);
		UMmoAnimInstance* Motion = Cast<UMmoAnimInstance>(Body->GetAnimInstance());
		if (!TestNotNull(TEXT("player animation"), Motion))
		{
			return false;
		}
		const auto Advance = [&](float Seconds)
		{
			for (float Left = Seconds; Left > 0.f; Left -= 1.f / 60.f)
			{
				Body->TickPose(1.f / 60.f, false);
				Body->RefreshBoneTransforms();
			}
		};
		// 걷다가 스킬을 쓰고 계속 걷는다. 다리와 상체의 이동 동작은 스킬이 끝난 뒤에도 같은 걸음이어야 한다.
		Motion->Speed = 200.f;
		Advance(1.f);
		UAnimSequence* Skill = Row.Skill.LoadSynchronous();
		Motion->PlayAction(Skill);
		Advance(Skill->GetPlayLength() + .5f);
		const auto Strides = [&]
		{
			TArray<float> Times;
			for (TFieldIterator<FStructProperty> Node(Motion->GetClass()); Node; ++Node)
			{
				if (Node->Struct->IsChildOf(FAnimNode_AssetPlayerBase::StaticStruct()))
				{
					Times.Add(Node->ContainerPtrToValuePtr<FAnimNode_AssetPlayerBase>(Motion)->GetAccumulatedTime());
				}
			}
			return Times;
		};
		const TArray<float> After = Strides();
		if (!TestEqual(TEXT("legs and upper body"), After.Num(), 2))
		{
			return false;
		}
		TestEqual(FString::Printf(TEXT("%s walks in step after a skill"), *Row.Mesh.GetAssetName()), After[0], After[1], .001f);
		// 조준한 채 물러나면 두 이동 동작이 함께 거꾸로 간다.
		Body->AddWorldOffset(-3. * Body->GetRightVector());
		Advance(1.f / 60.f);
		const TArray<float> Back = Strides();
		TestTrue(TEXT("steps backwards while retreating"), FMath::Frac(After[0] - Back[0] + 1.f) < .5f && FMath::IsNearlyEqual(Back[0], Back[1], .001f));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMmoCorpseTest, "Mmo.Art.Corpse", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMmoCorpseTest::RunTest(const FString& Parameters)
{
	// 멀리 있는 몸처럼 0.1초마다만 갱신해도 쓰러진 자세로 남고, 되살아나면 이동 동작으로 돌아간다.
	const UMmoEntityVisuals* Visuals = LoadObject<UMmoEntityVisuals>(nullptr, UMmoEntityVisuals::Path);
	const FMmoEntityVisual* Row = Visuals ? Visuals->Find(UMmoEntityVisuals::PlayerKind(), UMmoEntityVisuals::KnightKey()) : nullptr;
	if (!TestNotNull(TEXT("knight visuals"), Row))
	{
		return false;
	}
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	ON_SCOPE_EXIT
	{
		World->DestroyWorld(false);
	};
	USkeletalMeshComponent* Body = NewObject<USkeletalMeshComponent>(World->SpawnActor<AActor>());
	Body->SetSkeletalMesh(Row->Mesh.LoadSynchronous());
	Body->SetAnimInstanceClass(Row->Animation.LoadSynchronous());
	Body->RegisterComponentWithWorld(World);
	UMmoAnimInstance* Motion = Cast<UMmoAnimInstance>(Body->GetAnimInstance());
	UAnimSequence* Death = Row->Death.LoadSynchronous();
	if (!TestNotNull(TEXT("player animation"), Motion) || !TestNotNull(TEXT("death motion"), Death))
	{
		return false;
	}
	const auto Head = [Body] { return Body->GetSocketTransform(TEXT("head"), RTS_Component).GetLocation().Z; };
	const auto Advance = [Body](float Seconds)
	{
		for (float Left = Seconds; Left > 0.f; Left -= .1f)
		{
			Body->TickPose(.1f, false);
			Body->RefreshBoneTransforms();
		}
	};
	Advance(.2f);
	const double Standing = Head();
	for (const bool bAlreadyDown : { false, true })
	{
		Motion->PlayDeath(Death, bAlreadyDown);
		Advance(Death->GetPlayLength() + 2.f);
		TestTrue(TEXT("a corpse stays down between sparse updates"), Head() < Standing * .5);
		Motion->StandUp();
		Advance(1.f);
		TestTrue(TEXT("a revived body stands up"), Head() > Standing * .9);
	}
	// 시체는 누르기를 통과시키고, 되살아나면 다시 눌린다.
	AMmoEntityActor* Corpse = World->SpawnActor<AMmoEntityActor>();
	const auto Pressed = [World]
	{
		FHitResult Hit;
		return World->LineTraceSingleByChannel(Hit, FVector(500., 0., 90.), FVector(-500., 0., 90.), ECC_Visibility);
	};
	TestTrue(TEXT("a living body is pressed"), Pressed());
	Corpse->SetPickable(false);
	TestFalse(TEXT("a corpse lets presses through"), Pressed());
	Corpse->SetPickable(true);
	TestTrue(TEXT("a revived body is pressed again"), Pressed());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMmoFootRigTest, "Mmo.Art.FootRigs", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMmoFootRigTest::RunTest(const FString& Parameters)
{
	const UStaticMesh* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
	if (!Plane || !Plane->GetRenderData())
	{
		return false;
	}
	const auto& Geometry = Plane->GetRenderData()->LODResources[0].VertexBuffers;
	for (uint32 I = 0; I < Geometry.PositionVertexBuffer.GetNumVertices(); ++I)
	{
		const auto UV = Geometry.StaticMeshVertexBuffer.GetVertexUV(I, 0);
		const auto V = Geometry.PositionVertexBuffer.VertexPosition(I);
		TestTrue(TEXT("Footprint toes point forward"), FMath::IsNearlyEqual(UV.X, V.X * .01f + .5f));
	}
	FMmoStride Lead, Rear, Claw;
	const FVector Point = FVector::ZeroVector;
	TestFalse(TEXT("Raised claw does not press sand"), Claw.Advance({Point, 1, 9.}, 42.f, .58f, true, true));
	TestTrue(TEXT("Claw touches down"), Claw.Advance({Point, 1, 5.}, 5.f, .58f, true, true));
	TestTrue(TEXT("Front paw contacts"), Lead.Advance({Point, 1, 6.}, 38.f, .61f, true));
	TestTrue(TEXT("Hind paw contacts independently"), Rear.Advance({Point, 2, 9.}, 38.f, .61f, true));
	TestFalse(TEXT("Same front paw is held"), Lead.Advance({Point, 1, 6.}, 42.f, .61f, true));
	TestFalse(TEXT("Hind paw in flight"), Rear.Advance({Point, 3, 21.}, 42.f, .61f, true));
	TestTrue(TEXT("Hind paw lands"), Rear.Advance({Point, 3, 8.}, 6.f, .61f, true));
	TestTrue(TEXT("Merge overlapping impressions"), FMmoStride::Overlaps(Point, FVector(10., 0., 0.), .61f));
	TestFalse(TEXT("Keep adjacent tracks separate"), FMmoStride::Overlaps(Point, FVector(0., 25., 0.), .61f));
	const UMmoEntityVisuals* Visuals = LoadObject<UMmoEntityVisuals>(nullptr, UMmoEntityVisuals::Path);
	for (const auto& Example : TArray<TPair<int32, int32>>{ { 3, 4 }, { 5, 4 }, { 8, 2 }, { 9, 2 }, { 10, 2 }, { 25, 4 }, { 18, 6 }, { 19, 6 }, { 28, 6 } })
	{
		const auto* Row = Visuals ? Visuals->Find(UMmoEntityVisuals::MonsterKind(), Example.Key) : nullptr;
		const USkeletalMesh* Mesh = Row ? Row->Mesh.LoadSynchronous() : nullptr;
		if (!TestNotNull(TEXT("Grounded creature mesh"), Mesh))
		{
			return false;
		}
		const UMmoGroundContacts::FFootRig Rig(*Mesh);
		TestEqual(*FString::Printf(TEXT("%s ankle count"), *Mesh->GetName()), Rig.Feet.Num(), Example.Value);
		TestEqual(TEXT("Paired supports"), Rig.PairCount, Example.Value / 2);
		for (int32 Pair = 0; Pair < Rig.PairCount; ++Pair)
		{
			TestEqual(TEXT("Two contacts per pair"), int32(Algo::CountIf(Rig.Feet, [Pair](const auto& Joint)
			{
				return Joint.Pair == Pair;
			})), 2);
		}
		for (const auto& Joint : Rig.Feet)
		{
			const FString Bone = Mesh->GetRefSkeleton().GetBoneName(Joint.Index).ToString();
			TestFalse(TEXT("Skeleton arms excluded"), Bone.Contains(TEXT("_001")));
			if (Example.Key == 3 || Example.Key == 5 || Example.Key == 8)
			{
				TestTrue(TEXT("Use the end of the lower leg"), Bone.EndsWith(TEXT("_end")));
			}
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMmoCompanionTest, "Mmo.Art.Companions", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMmoCompanionTest::RunTest(const FString& Parameters)
{
	using MmoCompanionPlacement::Slide;
	const auto Clear = [](float) { return true; };
	const FVector Right = FVector::RightVector;
	const FVector Together(0., 0., -90.);
	TestEqual(TEXT("Owner capsule height ignored"), Slide(Together, Right, {}, .01f, Clear), 108.f);
	TestEqual(TEXT("Blocked side"), Slide(Together, Right, {}, .01f, [](float D) { return D < 0.f; }), -108.f);
	TestEqual(TEXT("Do not push into owner beside a wall"), Slide(FVector(0., 65., 0.), Right, {}, .01f, [](float D) { return D < 0.f; }), 0.f);
	TestEqual(TEXT("Use narrower clearance"), Slide(Together, Right, {}, .01f, [](float D) { return D > 0.f && D < 80.f; }), 108.f * .68f);
	TestEqual(TEXT("Both sides blocked"), Slide(Together, Right, {}, .01f, [](float) { return false; }), 0.f);
	TestEqual(TEXT("Keep previous side"), Slide(FVector(0., 2., 0.), Right, -108.f, .02f, Clear), -106.f);
	TestEqual(TEXT("No displacement during pursuit"), Slide(FVector(200., 0., 0.), Right, {}, .02f, Clear), 0.f);
	TestEqual(TEXT("Ease back after leaving owner"), Slide(FVector(200., 0., 0.), Right, 108.f, .1f, Clear), 44.f);
	using namespace MmoCompanionPlacement;
	TestEqual(TEXT("A summon leaves the rift small"), Swell(RevealSeconds), .5f);
	TestEqual(TEXT("A summon ends at its own size"), Swell(RevealSeconds + SettleSeconds), 1.f);

	using MmoCompanionPlacement::Detour;
	const FVector Origin = FVector::ZeroVector;
	const FVector People[] = { Origin, FVector(0., 300., 0.) };
	const auto Open = [](const FVector&) { return true; };
	const auto Left = [](const FVector& Shift) { return Shift.Y < 0.; };
	TestTrue(TEXT("Blocked both ways"), Detour(Origin, Right, People, 97.f, Origin, 1.f, [](const FVector&) { return false; }).IsZero());
	TestEqual(TEXT("Bypass on free side"), Detour(Origin, Right, People, 97.f, Origin, 1.f, Left).Y, -97.);
	TestEqual(TEXT("Keep side on centerline"), Detour(Origin, Right, People, 97.f, -Right * 97., .03f, Open).Y, -97.);
	TestTrue(TEXT("Pickup route returns to center"), Detour(Origin, Right, {}, 97.f, Right * 97., 1.f, Open).IsZero());
	for (const float Radius : { 97.f, 122.f })
	{
		FVector Last = Origin;
		double Nearest = 1000.;
		for (int32 I = -18; I <= 23; ++I)
		{
			const FVector Point(I * 20., 0., 0.);
			const FVector Shift = Detour(Point, Right, People, Radius, Last, 1.f / 30.f, Open);
			Nearest = FMath::Min(Nearest, (Point + Shift).Size2D());
			if (I == 9)
			{
				TestTrue(TEXT("Wait for overhead label"), Shift.Size() >= .95 * Radius);
			}
			TestTrue(TEXT("Bounded lateral movement"), (Shift - Last).Size() < 16.);
			Last = Shift;
		}
		TestTrue(TEXT("Keep clear throughout walk"), Nearest >= Radius - .1);
		TestTrue(TEXT("Return to path"), Last.IsZero());
	}
	const UMmoEntityVisuals* Visuals = LoadObject<UMmoEntityVisuals>(nullptr, UMmoEntityVisuals::Path);
	for (int32 Pet : { 1, 2 })
	{
		const FMmoEntityVisual* Row = Visuals ? Visuals->Find(UMmoEntityVisuals::PetKind(), Pet) : nullptr;
		USkeletalMesh* Mesh = Row ? Row->Mesh.LoadSynchronous() : nullptr;
		if (!TestNotNull(TEXT("Pet mesh"), Mesh))
		{
			return false;
		}
		const FName Joint(Pet == 1 ? TEXT("FootFront_L") : TEXT("Wing_L"));
		TestTrue(TEXT("Dedicated pet skeleton"), Mesh->GetRefSkeleton().FindBoneIndex(Joint) != INDEX_NONE);
		TestTrue(TEXT("Non-combat pet"), Row->Attack.IsNull() && Row->Death.IsNull());
		if (Pet == 2)
		{
			const FBox Box = Mesh->GetBounds().GetBox();
			TestTrue(TEXT("Flight fits the visible bounds"), Box.Max.Z >= 114. && Box.Min.X < -58. && Box.Max.X > 58.);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMmoFieldCameraTest, "Mmo.Art.FieldCamera", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMmoFieldCameraTest::RunTest(const FString& Parameters)
{
	const auto* Camera = GetDefault<AMmoCharacter>()->FindComponentByClass<UCameraComponent>();
	if (!TestNotNull(TEXT("Field camera"), Camera))
	{
		return false;
	}
	UBoxComponent* Box = NewObject<UBoxComponent>();
	FMmoMapObjectKind Kind;
	for (const bool bMovement : {false, true})
	{
		for (const bool bSight : {false, true})
		{
			Kind.bBlocks = bMovement;
			Kind.bBlocksCamera = bSight;
			Kind.SetBlocking(*Box);
			TestEqual(TEXT("Camera response is independent of walking"), Box->GetCollisionResponseToChannel(ECC_Camera),
				bSight ? ECR_Block : ECR_Ignore);
			TestEqual(TEXT("Walking matches the server grid"), Box->GetCollisionResponseToChannel(ECC_Pawn),
				bMovement ? ECR_Block : ECR_Ignore);
			TestEqual(TEXT("Sight-only geometry never blocks physics"), Box->GetCollisionEnabled(),
				bMovement ? ECollisionEnabled::QueryAndPhysics : bSight ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
			TestEqual(TEXT("Ignore mouse traces"), Box->GetCollisionResponseToChannel(ECC_Visibility), ECR_Ignore);
		}
	}
	for (const TCHAR* Tree : { TEXT("tree"), TEXT("SM_BattleFir"), TEXT("SM_BattleCherry"), TEXT("SM_BattleWillow"), TEXT("SM_BattleElderOak") })
	{
		Kind.MeshKey = Tree;
		TestEqual(TEXT("Feathered crown profile"), static_cast<uint8>(Kind.OccluderShape()), uint8(1));
	}
	for (const TCHAR* Column : { TEXT("SM_BattleStarColumn"), TEXT("SM_BattleSunPillar") })
	{
		Kind.MeshKey = Column;
		TestEqual(TEXT("Columns keep only the plinth"), static_cast<uint8>(Kind.OccluderShape()), uint8(2));
	}
	for (const TCHAR* StallKey : { TEXT("market_stall"), TEXT("market_stand") })
	{
		Kind.MeshKey = StallKey;
		TestEqual(TEXT("Market stalls preserve the counter"), static_cast<uint8>(Kind.OccluderShape()), uint8(3));
	}
	Kind.MeshKey = TEXT("SM_BattleOrrery");
	TestEqual(TEXT("Wide props retain their outline"), static_cast<uint8>(Kind.OccluderShape()), uint8(0));
	const FPostProcessSettings& Lens = Camera->PostProcessSettings;
	TestFalse(TEXT("Zone saturation reaches the final image"), Lens.bOverride_ColorSaturation != 0);
	TestFalse(TEXT("Zone shadow saturation reaches the final image"), Lens.bOverride_ColorSaturationShadows != 0);
	TestFalse(TEXT("Zone vignette reaches the final image"), Lens.bOverride_VignetteIntensity != 0);
	TestTrue(TEXT("Keep movement clear"), Lens.bOverride_MotionBlurAmount && Lens.MotionBlurAmount == 0.f);
	TestTrue(TEXT("Shadows stay dark around bright effects"), Lens.bOverride_LocalExposureShadowContrastScale && Lens.LocalExposureShadowContrastScale >= 1.f);
	TestFalse(TEXT("Ground texture stays soft"), Lens.bOverride_ColorContrastShadows || Lens.bOverride_ColorContrastMidtones);
	TestTrue(TEXT("Only light brighter than sunlit ground gains saturation"), Lens.ColorSaturationHighlights.W > 1. && Lens.bOverride_ColorCorrectionHighlightsMin && Lens.ColorCorrectionHighlightsMin >= 1.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMmoPlayerCoverTest, "Mmo.Art.PlayerCover", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMmoPlayerCoverTest::RunTest(const FString& Parameters)
{
	const FVector Body(0., 0., 90.);
	const FVector Eye(-2600., 0., 2400.);
	const FVector Diagonal(-2200., -2200., 2400.);
	const FVector Corner(-220., 0., 0.);
	TestFalse(TEXT("A square corner alone cannot hide a column"), MmoPlayerCover::ColumnBetween(Body, Diagonal, Corner, 140.));
	TestTrue(TEXT("A wide target may extend across the same edge"), MmoPlayerCover::ColumnBetween(Body, Diagonal, Corner, 166.));
	TestTrue(TEXT("Column in the line of sight"), MmoPlayerCover::ColumnBetween(Body, Diagonal, FVector(-185., -185., 0.), 140.));
	TestFalse(TEXT("Column behind the subject"), MmoPlayerCover::ColumnBetween(Body, Diagonal, FVector(170., 170., 0.), 140.));
	const auto Blocks = [&](double X, double Y, double Height)
	{
		return MmoPlayerCover::MayCover(Body, Eye, FBox(FVector(X - 37., Y - 37., 0.), FVector(X + 37., Y + 37., Height)));
	};
	TestTrue(TEXT("Ordinary attacker in front crosses the shoulders"), Blocks(-105., 0., 192.));
	TestTrue(TEXT("Boss can cover the player from further away"), Blocks(-355., 0., 395.));
	TestFalse(TEXT("Attacker behind the player"), Blocks(210., 0., 345.));
	TestFalse(TEXT("Visible but beside the player"), Blocks(-115., 287., 355.));
	TestFalse(TEXT("Camera looks over the distant monster"), Blocks(-354., 0., 151.));
	TestFalse(TEXT("Out of range"), Blocks(-900., 0., 960.));
	const FBox Tree(FVector(-636., -350., 0.), FVector(-270., 75., 660.));
	TestTrue(TEXT("Foliage in front of nearby attacker"), MmoPlayerCover::CrownBetween(Body, Eye, Tree));
	TestFalse(TEXT("Foliage past the attacker"), MmoPlayerCover::CrownBetween(FVector(-811., 0., 90.), Eye, Tree));
	TestFalse(TEXT("Foliage to the side"), MmoPlayerCover::CrownBetween(FVector(0., 470., 90.), Eye, Tree));
	const FBox Stall(FVector(-177., -150., 0.), FVector(-45., 150., 285.));
	TestTrue(TEXT("Awning between player and camera"), MmoPlayerCover::CrownBetween(Body, Eye, Stall));
	TestFalse(TEXT("Awning behind the customer"), MmoPlayerCover::CrownBetween(FVector(-195., 0., 90.), Eye, Stall));
	TestFalse(TEXT("Clear aisle past the awning"), MmoPlayerCover::CrownBetween(FVector(0., 221., 90.), Eye, Stall));
	const auto Wide = MmoPlayerCover::ScreenOffset(FVector2D(1230., 405.), 1920, 1080);
	const auto Narrow = MmoPlayerCover::ScreenOffset(FVector2D(704., 288.), 1024, 768);
	TestTrue(TEXT("Apertures use viewport height"), Wide.IsSet() && Narrow.IsSet()
		&& Wide.GetValue().Equals(FVector2f(.25f, -.125f)) && Narrow.GetValue().Equals(Wide.GetValue()));
	TestFalse(TEXT("No target off screen"), MmoPlayerCover::ScreenOffset(FVector2D(-8., 320.), 1280, 720).IsSet());
	TestFalse(TEXT("No opening without a viewport"), MmoPlayerCover::ScreenOffset(FVector2D::ZeroVector, 0, 0).IsSet());
	TestFalse(TEXT("No camera yet"), MmoPlayerCover::MayCover(Body, Body, FBox(Body, Body)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMmoCombatFacingTest, "Mmo.Art.CombatFacing", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMmoCombatFacingTest::RunTest(const FString& Parameters)
{
	constexpr float Frame = 1.f / 30.f;
	TOptional<FVector2D> Origin = FVector2D(100., 420.);
	const FVector2D Start = Origin.GetValue();
	using MmoCombatFacing::StayPlanted;
	TestTrue(TEXT("Stationary attack ends facing the shot"), StayPlanted(Origin, 4, 4, Start, 0.));
	TestTrue(TEXT("Tolerate small pose corrections"), StayPlanted(Origin, 4, 4, Start + FVector2D(1., 1.), 0.));
	TestFalse(TEXT("Movement releases the shot"), StayPlanted(Origin, 4, 4, Start, 32.));
	TestFalse(TEXT("Do not relock after stopping"), StayPlanted(Origin, 4, 4, Start, 0.));
	Origin = Start;
	TestFalse(TEXT("Target change releases the shot"), StayPlanted(Origin, 4, 12, Start, 0.));
	Origin = Start;
	TestFalse(TEXT("Lost target releases the shot"), StayPlanted(Origin, 0, 0, Start, 0.));
	Origin = Start;
	TestFalse(TEXT("Teleport releases the shot"), StayPlanted(Origin, 4, 4, Start + FVector2D(0., 15.), 0.));
	const float Crossing = MmoCombatFacing::Turn(179.f, -179.f, Frame, true);
	const float Arc = FMath::FindDeltaAngleDegrees(179.f, Crossing);
	TestTrue(TEXT("Crosses the seam on the short arc"), Arc > 0.f && Arc < 2.f);
	for (const int Rate : {24, 30, 60, 120})
	{
		const float Step = 1.f / Rate;
		float Yaw = 0.f;
		for (int Index = 0; Index < FMath::RoundToInt(.3f * Rate); ++Index)
		{
			const float Next = MmoCombatFacing::Turn(Yaw, 179.f, Step, true);
			TestTrue(TEXT("Aim speed capped"), FMath::Abs(FMath::FindDeltaAngleDegrees(Yaw, Next)) <= 960.f * Step + .01f);
			Yaw = Next;
		}
		TestTrue(TEXT("Faces target by impact"), FMath::Abs(FMath::FindDeltaAngleDegrees(Yaw, 179.f)) < 1.f);
		for (int Index = 0; Index < Rate / 2; ++Index)
		{
			const float Next = MmoCombatFacing::Turn(Yaw, 0.f, Step, false);
			TestTrue(TEXT("Gradual release"), FMath::Abs(FMath::FindDeltaAngleDegrees(Yaw, Next)) <= 720.f * Step + .01f);
			Yaw = Next;
		}
		TestTrue(TEXT("Returns to movement heading"), FMath::Abs(Yaw) < .5f);
	}
	TestTrue(TEXT("No jump after a frame hitch"), FMath::Abs(MmoCombatFacing::Turn(0.f, 179.f, .25f, true)) < 49.f);
	TestEqual(TEXT("Paused"), MmoCombatFacing::Turn(33.f, 170.f, 0.f, true), 33.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMmoNpcFacingTest, "Mmo.Art.NpcFacing", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMmoNpcFacingTest::RunTest(const FString& Parameters)
{
	const FVector East(-400., 800., 0.);
	const FVector West(-400., -800., 0.);
	const FVector Guest(-540., 650., 97.);
	TestTrue(TEXT("Idle merchants face the aisle from opposite sides"),
		MmoNpcFacing::Goal(East, FVector::ZeroVector, 0.) < -90. && MmoNpcFacing::Goal(West, FVector::ZeroVector, 0.) > 90.);
	const double Yaw = MmoNpcFacing::Goal(East, Guest, 12.);
	TestTrue(TEXT("Close merchant faces guest regardless of capsule yaw"), FMath::Abs(Yaw + 12. - (Guest - East).Rotation().Yaw) < .01);
	TestTrue(TEXT("No spin as guest passes through"), FMath::IsNearlyEqual(MmoNpcFacing::Goal(East, East, 0.), -107.));
	TestTrue(TEXT("Turning uses shortest arc"), FMath::Abs(FMath::FindDeltaAngleDegrees(178.f, MmoNpcFacing::Turn(178.f, -178.f, .04f))) < 1.f);
	float Slow = 107.f;
	float Fast = Slow;
	for (int32 Frame = 0; Frame < 30; ++Frame)
	{
		Slow = MmoNpcFacing::Turn(Slow, 19.f, 1.f / 30.f);
		Fast = MmoNpcFacing::Turn(Fast, 19.f, 1.f / 60.f);
		Fast = MmoNpcFacing::Turn(Fast, 19.f, 1.f / 60.f);
	}
	TestTrue(TEXT("Similar at 30 and 60 frames per second"), FMath::Abs(Slow - Fast) < 1.f && FMath::Abs(Slow - 19.f) < 2.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMmoFieldChartTest, "Mmo.Art.FieldChart", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMmoFieldChartTest::RunTest(const FString& Parameters)
{
	// 두 지도 모두 동일한 중심점으로 돌고 아래쪽 클릭을 가로채지 않는다.
	const auto CheckArrow = [this](const TCHAR* Package, FName Name)
	{
		auto* View = Cast<UWidgetBlueprintGeneratedClass>(MmoUiPaths::ClassOf(Package).TryLoadClass<UUserWidget>());
		UWidgetTree* Tree = View ? View->GetWidgetTreeArchetype() : nullptr;
		UMmoHudTrim* Arrow = Tree ? Tree->FindWidget<UMmoHudTrim>(Name) : nullptr;
		if (TestNotNull(Package, Arrow))
		{
			TestTrue(TEXT("Map bearing"), Arrow->Kind == EMmoTrim::Bearing);
			TestTrue(TEXT("Map marker stays centered"), Arrow->GetRenderTransformPivot().Equals(FVector2D(.5, .5)));
			TestTrue(TEXT("Marker passes clicks through"), Arrow->GetVisibility() == ESlateVisibility::HitTestInvisible);
		}
	};
	CheckArrow(*MmoUiPaths::Screen(MmoScreen::EScreen::Hud), TEXT("MinimapArrow"));
	CheckArrow(*MmoUiPaths::Screen(MmoScreen::EScreen::Map), TEXT("SelfArrow"));
	const TOptional<FMmoFieldLayout> Layout = FMmoFieldLayout::Load();
	UTexture2D* Chart = LoadObject<UTexture2D>(nullptr, UMmoMapStamp::Path);
	if (!TestTrue(TEXT("Game layout is available"), Layout.IsSet()) || !TestNotNull(TEXT("Map is available"), Chart))
	{
		return false;
	}
	const UMmoMapStamp* Stamp = Cast<UMmoMapStamp>(Chart->GetAssetUserDataOfClass(UMmoMapStamp::StaticClass()));
	if (!TestNotNull(TEXT("Field chart has a grid checksum"), Stamp))
	{
		return false;
	}
#if WITH_EDITORONLY_DATA
	// NullRHI에서는 렌더 리소스 크기가 0일 수 있으므로 디스크에 보존된 원본을 검사한다.
	TestEqual(TEXT("Map width"), static_cast<int32>(Chart->Source.GetSizeX()), Layout->Size * UMmoMapStamp::PixelsPerMetre);
	TestEqual(TEXT("Map height"), static_cast<int32>(Chart->Source.GetSizeY()), Layout->Size * UMmoMapStamp::PixelsPerMetre);
	TArray64<uint8> Pixels;
	const int32 Scale = UMmoMapStamp::PixelsPerMetre;
	const int32 Side = Layout->Size * Scale;
	if (!TestTrue(TEXT("Readable field chart"), Chart->Source.GetFormat() == TSF_BGRA8 && Chart->Source.GetMipData(Pixels, 0)
		&& Pixels.Num() == int64(Side) * Side * 4))
	{
		return false;
	}
	// 통행 체크섬만으로는 배치를 빠뜨린 그림도 통과한다. 설원의 어두운 나무와 마을의 붉은 지붕을 막힌 칸에서 찾는다.
	int32 Pine = 0;
	int32 Roof = 0;
	for (const auto& Zone : Layout->Zones)
	{
		if (Zone.Battle != 7 && Zone.Kind != 1)
		{
			continue;
		}
		for (int32 Z = Zone.Rect.Min.Y; Z < Zone.Rect.Max.Y; ++Z)
		{
			for (int32 X = Zone.Rect.Min.X; X < Zone.Rect.Max.X; ++X)
			{
				if (Layout->IsOpen(X, Z))
				{
					continue;
				}
				const int32 Col = (X - Layout->Min) * Scale + Scale / 2;
				const int32 Row = (Layout->Min + Layout->Size - 1 - Z) * Scale + Scale / 2;
				if (Col < 0 || Row < 0 || Col >= Side || Row >= Side)
				{
					continue;
				}
				const uint8* C = &Pixels[(Row * Side + Col) * 4];
				Pine += Zone.Battle == 7 && C[0] + C[1] + C[2] < 180;
				Roof += Zone.Kind == 1 && C[2] * 2 > C[1] * 3 && C[2] > 40;
			}
		}
	}
	TestTrue(TEXT("Snow-covered forest on blocked tiles"), Pine > 64);
	TestTrue(TEXT("Town roofs on blocked tiles"), Roof > 12);
#endif
	TestEqual(TEXT("Grid matches the current field"), Stamp->GridCrc, FCrc::MemCrc32(Layout->MapPixels.GetData(), Layout->MapPixels.Num()));
	return true;
}

#if WITH_EDITORONLY_DATA
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMmoStageContactsTest, "Mmo.Art.StageContacts", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMmoStageContactsTest::RunTest(const FString& Parameters)
{
	const UMaterialInterface* Hall = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/UI/Art/M_SelectionGallery.M_SelectionGallery"));
	UTexture* Bound = nullptr;
	if (!TestNotNull(TEXT("Gallery loads"), Hall) || !TestTrue(TEXT("Gallery has a shadow input"),
		Hall->GetTextureParameterValue(FMaterialParameterInfo(TEXT("StageShadows")), Bound)))
	{
		return false;
	}
	UTexture2D* Mask = Cast<UTexture2D>(Bound);
	TArray64<uint8> Data;
	if (!TestNotNull(TEXT("Stage mask is bound"), Mask) ||
		!TestTrue(TEXT("Stage mask is linear BGRA"), !Mask->SRGB && Mask->Source.GetFormat() == TSF_BGRA8 && Mask->Source.GetMipData(Data, 0)))
	{
		return false;
	}
	// 두 발 모두 접지해야 하고 직업별로 서로 다른 곳에 접점이 있어야 한다.
	const int32 Side = Mask->Source.GetSizeX();
	TSet<uint32> Keys;
	for (int32 Key : {UMmoEntityVisuals::KnightKey(), UMmoEntityVisuals::MageKey(), UMmoEntityVisuals::ArcherKey()})
	{
		const FLinearColor Channel = MmoStage::Channel(Key);
		const int32 Offset = Channel.R > .5f ? 2 : Channel.G > .5f ? 1 : 0;
		TArray<uint8> Plane;
		int32 Left = 0;
		int32 Right = 0;
		for (int32 I = Offset; I < Data.Num(); I += 4)
		{
			Plane.Add(Data[I]);
			if (Data[I] > 185)
			{
				(I / 4 / Side < Side / 2 ? Left : Right)++;
			}
		}
		TestTrue(TEXT("Two distinct feet"), Left > 64 && Right > 64);
		Keys.Add(FCrc::MemCrc32(Plane.GetData(), Plane.Num()));
	}
	TestEqual(TEXT("Each class has its own footprint"), Keys.Num(), 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMmoTownContactsTest, "Mmo.Art.TownContacts", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMmoTownContactsTest::RunTest(const FString& Parameters)
{
	UTexture2D* Mask = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Environment/T_GroundOcclusion.T_GroundOcclusion"));
	TArray64<uint8> Data;
	if (!TestNotNull(TEXT("Ground occlusion loads"), Mask) ||
		!TestTrue(TEXT("Occlusion pixels are readable"), Mask->Source.GetFormat() == TSF_BGRA8 && Mask->Source.GetMipData(Data, 0)))
	{
		return false;
	}
	TestFalse(TEXT("Linear occlusion retains alpha"), Mask->SRGB || Mask->CompressionNoAlpha);
	// 원래 필드의 가림과 다른 범위를 담은 알파에 접점, 감쇠 부분, 빈 바닥이 모두 남아야 한다.
	TestTrue(TEXT("Four independent field channels"), Mask->CompressionSettings == TC_BC7);
	TSet<uint8> Banks;
	int32 Field = 0;
	int32 Feet = 0;
	int32 Penumbra = 0;
	int32 Clear = 0;
	for (int64 I = 0; I + 3 < Data.Num(); I += 4)
	{
		Field += Data[I + 2] > 64;
		if (Data[I] > 100 && Data[I] < 154)
		{
			Banks.Add(Data[I + 1]);
		}
		const uint8 Alpha = Data[I + 3];
		Feet += Alpha < 80;
		Penumbra += Alpha > 120 && Alpha < 240;
		Clear += Alpha == 255;
	}
	TestTrue(TEXT("Field occlusion is intact"), Field > 1000);
	TestEqual(TEXT("Ten regional soil transitions"), Banks.Num(), 10);
	for (int32 Zone = 1; Zone <= 10; ++Zone)
	{
		TestTrue(TEXT("Soil identifier matches a battle zone"), Banks.Contains(Zone * 22));
	}
	TestTrue(TEXT("Plaza has distinct contacts, transitions and open ground"), Feet > 1000 && Penumbra > 1000 && Clear > 1000);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMmoSimpleShadowsTest, "Mmo.Art.SimpleShadows", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMmoSimpleShadowsTest::RunTest(const FString& Parameters)
{
	int32 OnPhone = 0;
	const UDeviceProfile* Phone = UDeviceProfileManager::Get().FindProfile(TEXT("Android_High"), false);
	TestTrue(TEXT("Android turns the simple shadows on"),
		Phone && Phone->GetConsolidatedCVarValue(TEXT("Mmo.SimpleShadows"), OnPhone) && OnPhone == 1);

	UStaticMesh* Fir = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Environment/Tripo/SM_BattleFir.SM_BattleFir"));
	IConsoleVariable* Setting = IConsoleManager::Get().FindConsoleVariable(TEXT("Mmo.SimpleShadows"));
	if (!TestNotNull(TEXT("fir"), Fir) || !TestNotNull(TEXT("setting"), Setting))
	{
		return false;
	}
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	const bool bBefore = Setting->GetBool();
	ON_SCOPE_EXIT
	{
		Setting->SetWithCurrentPriority(bBefore);
		World->DestroyWorld(false);
	};
	for (const bool bSimple : {false, true})
	{
		Setting->SetWithCurrentPriority(bSimple);
		AMmoMapObject* Tree = World->SpawnActor<AMmoMapObject>();
		Tree->Mesh().SetStaticMesh(Fir);
		Tree->DispatchBeginPlay();
		TArray<UStaticMeshComponent*> Meshes;
		Tree->GetComponents(Meshes);
		TestEqual(TEXT("only the simple shadows add a caster"), Meshes.Num(), bSimple ? 2 : 1);
		TestEqual(TEXT("exactly one mesh fills the shadow map"), Tree->Mesh().bCastDynamicShadow != 0, !bSimple);
		for (const UStaticMeshComponent* Caster : Meshes)
		{
			TestTrue(TEXT("the caster is the hidden third LOD"), Caster == &Tree->Mesh()
				|| (Caster->bHiddenInGame && Caster->bCastHiddenShadow && Caster->CastShadow && Caster->ForcedLodModel == 3
					&& Caster->GetCollisionEnabled() == ECollisionEnabled::NoCollision));
		}
	}
	return true;
}

static bool CheckFlowTexture(FAutomationTestBase& Test, const TCHAR* Path)
{
	UTexture2D* Surface = LoadObject<UTexture2D>(nullptr, Path);
	if (!Test.TestNotNull(Path, Surface))
	{
		return false;
	}
	Test.TestFalse(TEXT("Flow channels are linear"), Surface->SRGB);
	Test.TestTrue(TEXT("Flow masks use BC7"), Surface->CompressionSettings == TC_BC7);
	constexpr int32 Edge = 512;
	TArray64<uint8> Data;
	if (!Test.TestTrue(TEXT("Four flow channels"),
		Surface->Source.GetSizeX() == Edge && Surface->Source.GetSizeY() == Edge &&
		Surface->Source.GetFormat() == TSF_BGRA8 && Surface->Source.GetMipData(Data, 0) && Data.Num() == Edge * Edge * 4))
	{
		return false;
	}
	// 중앙과 가장자리의 이웃 차이를 비교한다. 주기 경계에서는 맞은편 픽셀까지 한 칸이다.
	for (int32 Channel = 0; Channel < 4; ++Channel)
	{
		int32 Interior = 0;
		int32 Seam = 0;
		for (int32 I = 0; I < Edge; ++I)
		{
			const int32 Row = I * Edge * 4 + Channel;
			const int32 Col = I * 4 + Channel;
			Seam += FMath::Abs(Data[Row] - Data[Row + (Edge - 1) * 4]);
			Seam += FMath::Abs(Data[Col] - Data[Col + (Edge - 1) * Edge * 4]);
			Interior += FMath::Abs(Data[Row + Edge * 2] - Data[Row + Edge * 2 + 4]);
			Interior += FMath::Abs(Data[Col + Edge * Edge * 2] - Data[Col + Edge * Edge * 2 + Edge * 4]);
		}
		Test.TestTrue(TEXT("Flow has detail and wraps continuously"), Interior > Edge && Seam < 2 * Interior);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMmoSurfaceWavesTest, "Mmo.Art.SurfaceWaves", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMmoSurfaceWavesTest::RunTest(const FString& Parameters)
{
	return CheckFlowTexture(*this, TEXT("/Game/Environment/Battles/T_SurfaceWaves.T_SurfaceWaves"));
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMmoMarshReflectionTest, "Mmo.Art.MarshReflection", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMmoMarshReflectionTest::RunTest(const FString& Parameters)
{
	UTexture2D* Mirror = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Environment/Battles/T_MarshMirror.T_MarshMirror"));
	TArray64<uint8> Pixels;
	constexpr int32 Edge = 1024;
	if (!TestTrue(TEXT("Marsh reflection atlas"), Mirror && !Mirror->SRGB && Mirror->CompressionSettings == TC_BC7 &&
		!Mirror->CompressionNoAlpha && Mirror->Source.GetSizeX() == Edge && Mirror->Source.GetSizeY() == Edge &&
		Mirror->Source.GetFormat() == TSF_BGRA8 && Mirror->Source.GetMipData(Pixels, 0) && Pixels.Num() == Edge * Edge * 4))
	{
		return false;
	}
	// 네 높이 모두에 구조물이 있어야 하고 빈 수면은 투명해야 한다.
	for (int32 Tile = 0; Tile < 4; ++Tile)
	{
		const int32 StartX = (Tile % 2) * Edge / 2;
		const int32 StartY = (Tile / 2) * Edge / 2;
		int32 Solid = 0;
		int32 Clear = 0;
		int32 Partial = 0;
		for (int32 Y = StartY; Y < StartY + Edge / 2; ++Y)
		{
			for (int32 X = StartX; X < StartX + Edge / 2; ++X)
			{
				const int32 A = Pixels[(Y * Edge + X) * 4 + 3];
				Solid += A == 255;
				Clear += A == 0;
				Partial += A > 0 && A < 255;
			}
		}
		TestTrue(TEXT("Opaque details, antialiased edges and clear water in every slice"), Solid > 512 && Partial > 256 && Clear > Edge * Edge / 8);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMmoFurnaceFlowTest, "Mmo.Art.FurnaceFlow", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMmoFurnaceFlowTest::RunTest(const FString& Parameters)
{
	if (!CheckFlowTexture(*this, TEXT("/Game/Environment/Battles/T_FurnaceFlow.T_FurnaceFlow")))
	{
		return false;
	}
	UTexture2D* Surface = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Environment/Battles/Battle09/ORM.ORM"));
	TArray64<uint8> Pixels;
	if (!TestTrue(TEXT("Foundry mask"), Surface && Surface->Source.GetFormat() == TSF_BGRA8 && Surface->Source.GetMipData(Pixels, 0)))
	{
		return false;
	}
	// 쇳물은 수로 안에서만 흐른다. 끝이 맵 가장자리의 흙까지 뻗거나 가마 바닥이 모두 금속이면 실패한다.
	const int32 Edge = Surface->Source.GetSizeX();
	if (!TestTrue(TEXT("Square foundry mask"), Edge > 0 && Edge == Surface->Source.GetSizeY() && Pixels.Num() == int64(Edge) * Edge * 4))
	{
		return false;
	}
	int32 Hot = 0;
	int32 OpenEnds = 0;
	int32 Iron = 0;
	for (int32 Y = 0; Y < Edge; ++Y)
	{
		for (int32 X = 0; X < Edge; ++X)
		{
			const int32 I = (Y * Edge + X) * 4;
			Iron += Pixels[I] >= 96;
			if (Pixels[I + 3] > 126)
			{
				++Hot;
				OpenEnds += FMath::Min(FMath::Min(X, Edge - X - 1), FMath::Min(Y, Edge - Y - 1)) < Edge / 20;
			}
		}
	}
	TestEqual(TEXT("Drain ends inside the pavement"), OpenEnds, 0);
	TestTrue(TEXT("Bounded hot area"), Hot > Edge * Edge / 50 && Hot < Edge * Edge / 10);
	TestTrue(TEXT("Separate iron and stone"), Iron > Edge && Iron < Edge * Edge / 10);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMmoPowderMasksTest, "Mmo.Art.PowderMasks", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMmoPowderMasksTest::RunTest(const FString& Parameters)
{
	// 실제 구역에 임포트한 지면에서 눈과 얼음, 모래와 금박이 갈라지는지 검사한다.
	for (const int32 Area : { 7, 8 })
	{
		const FString Path = FString::Printf(TEXT("/Game/Environment/Battles/Battle%02d/ORM.ORM"), Area);
		UTexture2D* Mask = LoadObject<UTexture2D>(nullptr, *Path);
		if (!TestNotNull(*Path, Mask))
		{
			return false;
		}
		TArray64<uint8> Pixels;
		if (!TestTrue(TEXT("Linear BGRA ground mask"), !Mask->SRGB && Mask->Source.GetFormat() == TSF_BGRA8 && Mask->Source.GetMipData(Pixels, 0)))
		{
			return false;
		}
		const int64 Count = int64(Mask->Source.GetSizeX()) * Mask->Source.GetSizeY();
		if (!TestTrue(TEXT("Complete surface channels"), Count > 0 && Pixels.Num() == Count * 4))
		{
			return false;
		}
		int64 Soft = 0;
		int64 Hard = 0;
		int64 Inlay = 0;
		int64 Mixed = 0;
		for (int64 I = 0; I < Pixels.Num(); I += 4)
		{
			const uint8 Amount = Pixels[I + (Area == 8 ? 3 : 1)];
			Soft += Amount > 200;
			Hard += Amount < 84;
			if (Area == 8 && Pixels[I] > 88)
			{
				++Inlay;
				Mixed += Amount > 146;
			}
		}
		TestTrue(TEXT("Hard and yielding ground are both present"), Soft > Count / 5 && Hard > Count / 2000);
		if (Area == 8)
		{
			TestTrue(TEXT("Temple has visible gold inlay"), Inlay > Count / 2000);
			TestEqual(TEXT("Thick sand suppresses metal"), Mixed, int64(0));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMmoWaterMasksTest, "Mmo.Art.WaterMasks", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMmoWaterMasksTest::RunTest(const FString& Parameters)
{
	// 물가와 구조물까지의 거리를 서로 다른 채널에서 읽는다. 발광량을 넣던 이전 지도와도 구분한다.
	for (const int32 Area : { 4, 6 })
	{
		const FString Path = FString::Printf(TEXT("/Game/Environment/Battles/Battle%02d/ORM.ORM"), Area);
		UTexture2D* Mask = LoadObject<UTexture2D>(nullptr, *Path);
		if (!TestNotNull(*Path, Mask))
		{
			return false;
		}
		TestFalse(TEXT("Water masks use linear values"), Mask->SRGB);
		TArray64<uint8> Pixels;
		if (!TestTrue(TEXT("Water mask has BGRA pixels"), Mask->Source.GetFormat() == TSF_BGRA8 && Mask->Source.GetMipData(Pixels, 0)))
		{
			return false;
		}
		// 지표 텍스처가 공용 지형과 섞이는 바깥 3 m에는 물이나 발걸음 파문이 남지 않는다.
		const int32 Edge = Mask->Source.GetSizeX();
		if (!TestTrue(TEXT("Water mask is square"), Edge == Mask->Source.GetSizeY() && Edge > 0 && Pixels.Num() == int64(Edge) * Edge * 4))
		{
			return false;
		}
		int32 Flooded = 0;
		for (int32 Y = 0; Y < Edge; ++Y)
		{
			for (int32 X = 0; X < Edge; ++X)
			{
				if (FMath::Min(FMath::Min(X, Edge - X - 1), FMath::Min(Y, Edge - Y - 1)) < Edge / 20)
				{
					Flooded += Pixels[(Y * Edge + X) * 4] >= 128;
				}
			}
		}
		TestEqual(TEXT("Outer bank is dry"), Flooded, 0);
		bool bOpen = false;
		bool bFoam = false;
		bool bDry = false;
		for (int64 I = 0; I + 3 < Pixels.Num(); I += 4)
		{
			const uint8 Depth = Pixels[I];
			const uint8 Contact = Pixels[I + 3];
			bOpen |= Depth > 155 && Contact == 0;
			bFoam |= Depth > 142 && Contact > 190 && Contact < 249;
			bDry |= Depth < 108;
			if (bOpen && bFoam && bDry)
			{
				break;
			}
		}
		TestTrue(TEXT("Dry shore, open water and structure foam are present"), bOpen && bFoam && bDry);
	}
	return true;
}
#endif

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMmoProjectilesTest, "Mmo.Art.Projectiles", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMmoProjectilesTest::RunTest(const FString& Parameters)
{
	const UMmoCues* Cues = LoadObject<UMmoCues>(nullptr, UMmoCues::Path);
	const UMmoEntityVisuals* Visuals = LoadObject<UMmoEntityVisuals>(nullptr, UMmoEntityVisuals::Path);
	if (!TestNotNull(TEXT("Combat cues load"), Cues) || !TestNotNull(TEXT("Entity visuals load"), Visuals))
	{
		return false;
	}
	const int32 Player = UMmoEntityVisuals::PlayerKind();
	const int32 Monster = UMmoEntityVisuals::MonsterKind();
	for (const FMmoCueRow& Row : Cues->Rows)
	{
		TestTrue(TEXT("No placeholder particle"), Row.Effect.IsNull());
	}
	TSet<FColor> FlightColors;
	const auto* Bolt = Cues->Find(EMmoCue::Projectile, 0, 201);
	const auto* Plain = Cues->Find(EMmoCue::Projectile, Player, UMmoEntityVisuals::MageKey());
	if (!TestTrue(TEXT("Magic bolt has its own flight"), Bolt && Plain && Bolt->Key == 201 && Bolt->Layers.Num() == 1 && Plain->Layers.Num() == 1))
	{
		return false;
	}
	TestTrue(TEXT("Magic bolt differs from the basic attack"), Bolt->Layers[0].Material.LoadSynchronous() && Bolt->Layers[0].Material != Plain->Layers[0].Material);
	for (const auto& Key : TArray<TPair<int32, int32>>{{Player, UMmoEntityVisuals::MageKey()}, {Monster, 22}, {Monster, 23}, {Monster, 0}, {0, 0}})
	{
		const auto* Cue = Cues->Find(EMmoCue::Projectile, Key.Key, Key.Value);
		if (!TestNotNull(TEXT("Projectile cue loads"), Cue) || !TestEqual(TEXT("One projectile mesh per flight"), Cue->Layers.Num(), 1))
		{
			return false;
		}
		const FMmoFxLayer& Layer = Cue->Layers[0];
		TestTrue(TEXT("Matched projectile"), Cue->Kind == Key.Key && Cue->Key == Key.Value);
		TestNotNull(TEXT("Bolt mesh is available"), Layer.Mesh.LoadSynchronous());
		TestNotNull(TEXT("Bolt material is available"), Layer.Material.LoadSynchronous());
		if (Key.Value == 0)
		{
			continue;
		}
		const FMmoCueRow* Focus = Cues->Find(EMmoCue::SpellFocus, Key.Key, Key.Value);
		if (!TestNotNull(TEXT("Spell focus cue loads"), Focus) || !TestFalse(TEXT("Focus has layers"), Focus->Layers.IsEmpty()))
		{
			return false;
		}
		for (const FMmoFxLayer& Rays : Focus->Layers)
		{
			TestTrue(TEXT("Focus matches projectile and uses launch timing"), Rays.Color == Layer.Color && Rays.bHold && !Rays.bGround);
			TestNotNull(TEXT("Focus mesh is available"), Rays.Mesh.LoadSynchronous());
			TestNotNull(TEXT("Focus material is available"), Rays.Material.LoadSynchronous());
		}
		FlightColors.Add((Layer.Color / Layer.Color.GetMax()).ToFColor(false));
		const auto* Look = Visuals->Find(Key.Key, Key.Value);
		const USkeletalMesh* Mesh = Look ? Look->Mesh.LoadSynchronous() : nullptr;
		const USkeletalMeshSocket* Socket = Mesh ? Mesh->FindSocket(UMmoEntityVisuals::FocusSocket) : nullptr;
		if (!TestNotNull(TEXT("Each staff has a focus socket"), Socket))
		{
			return false;
		}
		const FName Joint(Key.Key == Player ? TEXT("Weapon_R") : TEXT("Hand_R"));
		TestEqual(TEXT("Focus belongs to the rigid weapon bone"), Socket->BoneName, Joint);
		TestTrue(TEXT("Focus remains mesh-specific"), Socket->GetOuter() == Mesh && Mesh->GetRefSkeleton().FindBoneIndex(Joint) != INDEX_NONE);
		// FBX의 단위 보정이 뼈의 배율에 남을 수 있어 무기 소켓도 본 행렬을 거친 거리로 비교한다.
		const FMatrix Bind = Mesh->GetComposedRefPoseMatrix(Joint);
		const double Distance = FVector(Bind.TransformVector(Socket->RelativeLocation)).Size() * Look->Scale;
		AddInfo(FString::Printf(TEXT("%s focus at %.1f cm, bone scale %.2f"), *Mesh->GetName(), Distance, Bind.GetMaximumAxisScale()));
		TestTrue(*FString::Printf(TEXT("%s crystal is away from the grip"), *Mesh->GetName()), Distance > 20.);
	}
	TestEqual(TEXT("Different colors for all three casters"), FlightColors.Num(), 3);
	for (const auto& Key : TArray<TPair<int32, int32>>{{Player, UMmoEntityVisuals::ArcherKey()}, {Monster, 6}})
	{
		const auto* Look = Visuals->Find(Key.Key, Key.Value);
		if (!TestTrue(TEXT("Both archers use an arrow and a trail"), Look && Look->Arrow && Look->ArrowTrail))
		{
			return false;
		}
		if (Key.Key == Player)
		{
			const USkeletalMesh* Mesh = Look->Mesh.LoadSynchronous();
			const auto* Socket = Mesh ? Mesh->FindSocket(UMmoEntityVisuals::ArrowPoint) : nullptr;
			if (!TestTrue(TEXT("Arrow launch belongs to the archer mesh"), Socket && Socket->GetOuter() == Mesh && Socket->BoneName == TEXT("Weapon_L")))
			{
				return false;
			}
			const FBox Bounds = Look->Arrow->GetBoundingBox();
			TestTrue(TEXT("Elf arrow starts at the tip"), FMath::Abs(Bounds.Max.X) < .1 && FMath::IsNearlyEqual(Bounds.GetSize().X, 72., 1.));
			const UMaterialInterface* Flight = Look->Arrow->GetMaterial(0);
			TestTrue(TEXT("Elf arrow retains equipped material"), Flight && Mesh->GetMaterials().ContainsByPredicate(
				[Flight](const FSkeletalMaterial& Slot) { return Slot.MaterialInterface == Flight; }));
			const auto Bind = Mesh->GetComposedRefPoseMatrix(Socket->BoneName);
			const double Reach = FVector(Bind.TransformVector(Socket->RelativeLocation)).Size() * Look->Scale;
			TestTrue(TEXT("Arrow tip projects beyond the grip"), FMath::IsNearlyEqual(Reach, 12.2, .1));
			TestTrue(TEXT("Arrow clears the side of the bow"), Socket->RelativeLocation.X * Bind.GetMaximumAxisScale() * Look->Scale < -2.5);
			const FVector Start(70., -15., 60.);
			const FVector Forward = FVector::ForwardVector;
			const auto Left = MmoArrowFlight::Line(Start, Forward, 0., 600., -20.);
			const auto Midway = MmoArrowFlight::Line(Start, Forward, 300., 600., -20.);
			const auto End = MmoArrowFlight::Line(Start, Forward, 600., 600., -20.);
			TestTrue(TEXT("Line shot leaves from the bow"), Left.Offset.Equals(Start));
			TestTrue(TEXT("Line shot ends at the impact height"), End.Offset.Equals(FVector(0., 0., -20.)));
			TestTrue(TEXT("Line shot never dips before the target"), Midway.Offset.Equals((Left.Offset + End.Offset) * .5) && Left.Tangent.Equals(End.Tangent));
			TestTrue(TEXT("Close target never turns the arrow back"), MmoArrowFlight::Line(Start, Forward, 0., 40., 0.).Tangent.X > .2);
			TestTrue(TEXT("Line arrow stops at the body in its way"), FMath::IsNearlyEqual(MmoArrowFlight::Stop(FVector::ZeroVector, Forward, FVector(200., 0., 100.), 50., 400.), 150.));
			TestTrue(TEXT("Line arrow short of the body keeps flying"), MmoArrowFlight::Stop(FVector::ZeroVector, Forward, FVector(200., 0., 0.), 50., 90.) == 90.);
			TestTrue(TEXT("Line arrow passes bodies beside and behind"), MmoArrowFlight::Stop(FVector::ZeroVector, Forward, FVector(200., 51., 0.), 50., 400.) == 400.
				&& MmoArrowFlight::Stop(FVector::ZeroVector, Forward, FVector(-200., 0., 0.), 50., 400.) == 400.);
			TestTrue(TEXT("Early bolt covers the way evenly"), FMath::IsNearlyEqual(MmoArrowFlight::Close(100., 700., .2, .02), 160., .001)
				&& FMath::IsNearlyEqual(MmoArrowFlight::Close(160., 700., .18, .02), 220., .001));
			TestTrue(TEXT("Early bolt arrives with the news and never turns back"), MmoArrowFlight::Close(690., 700., 0., .016) == 700.
				&& MmoArrowFlight::Close(700., 650., .1, .016) == 700. && MmoArrowFlight::Close(100., 700., .2, 0.) == 100.);
			const FVector Shot = FVector(.6, .8, 0.);
			const FVector Foot(150., 87., 100.);
			const FTransform Lens = MmoArrowFlight::Lens(Foot, Start, Shot);
			for (const double Travel : { 31., 96. })
			{
				const FVector Point = Foot + Shot * Travel + MmoArrowFlight::Line(Start, Shot, Travel, 800., 0.).Offset;
				const FVector Local(Travel == 31. ? 0. : 100., 0., 0.);
				TestTrue(TEXT("Arrow passes through both lens centers"), Point.Equals(Lens.TransformPosition(Local), .001));
			}
			const FVector Draw = MmoArrowFlight::RainDraw;
			const auto Rise = MmoArrowFlight::Rise(Draw, MmoArrowFlight::RiseSeconds);
			TestTrue(TEXT("Rain launches from the nocked tip"), MmoArrowFlight::Rise(Draw, 0.).Offset.IsNearlyZero());
			TestTrue(TEXT("Rain travels upward before impact"), Rise.Offset.Z > 370. && Rise.Tangent.Z > 0.);
			TestTrue(TEXT("Short shot stays behind target"), MmoArrowFlight::Homing(Start, 45.).X < 45.);
			TestTrue(TEXT("Wind echo waits until the second release"), MmoArrowFlight::EchoTravel(.65f, 3000.) == 0.);
			TestTrue(TEXT("Wind echo uses the server speed"), FMath::IsNearlyEqual(MmoArrowFlight::EchoTravel(.7f, 3000.), 150., .001));
			TestTrue(TEXT("Wind echo ends as the bow drops"), MmoArrowFlight::EchoTravel(1.f, 3000.) == 375.);
		}
		const UMaterialInterface* Gold = Look->ArrowTrail->GetMaterial(0);
		TestTrue(TEXT("Arrow uses its own trailing material"), Gold && Gold->GetFName() == TEXT("M_ArrowWake"));
		TestTrue(TEXT("Arrow wake retains contrast over bright ground"), Gold && Gold->GetBlendMode() == BLEND_AlphaComposite);
		TestTrue(TEXT("Gold trail extends behind the fletching"), Look->ArrowTrail->GetBoundingBox().Min.X < -100.);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMmoStrikesTest, "Mmo.Art.Strikes", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMmoStrikesTest::RunTest(const FString& Parameters)
{
	using namespace MmoStrikes;
	// 스킬은 0초에 시작해 .28초에 맞고, 기사의 평타는 시작하고 .43초 뒤에 맞는다.
	const double Busy = .28 + FollowThrough;
	TestTrue(TEXT("An idle body swings at once"), Order(5., 0., 0., 5.43, false) == EJoin::Now);
	TestTrue(TEXT("A swing waits for the skill to land"), Order(.1, .28, Busy, .53, false) == EJoin::Wait);
	TestTrue(TEXT("A swing with no room left is not drawn"), Order(.01, .28, Busy, .44, false) == EJoin::Skip);
	TestTrue(TEXT("A swing follows a landed skill"), Order(Busy, .28, Busy, Busy + .43, false) == EJoin::Now);
	TestTrue(TEXT("A skill waits for a swing about to land"), Order(.35, .43, .43 + FollowThrough, .63, true) == EJoin::Wait);
	TestTrue(TEXT("A skill that lands first cuts the swing"), Order(.05, .43, .43 + FollowThrough, .33, true) == EJoin::Now);
	TestTrue(TEXT("A skill is always drawn"), Order(.2, .43, .43 + FollowThrough, .48, true) == EJoin::Now);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMmoQuakeTest, "Mmo.Art.Quake", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMmoQuakeTest::RunTest(const FString& Parameters)
{
	const UMmoCues* Cues = LoadObject<UMmoCues>(nullptr, UMmoCues::Path);
	const FMmoCueRow* Row = Cues ? Cues->Find(EMmoCue::SkillHit, 0, 901) : nullptr;
	if (!TestTrue(TEXT("Slam uses an explicit cue"), Row && Row->Key == 901))
	{
		return false;
	}
	int32 Count = 0;
	for (const FMmoFxLayer& Layer : Row->Layers)
	{
		if (Layer.Mesh.ToSoftObjectPath().GetAssetName() == TEXT("SM_SeismicScar"))
		{
			++Count;
			const UStaticMesh* Mesh = Layer.Mesh.LoadSynchronous();
			TestNotNull(TEXT("Slam material"), Layer.Material.LoadSynchronous());
			TestTrue(TEXT("Stationary ground layer"), Layer.bGround && Layer.From == Layer.To &&
				Layer.From.Z < -90. && Layer.From.Z > -100. && Layer.StartScale == FVector::OneVector && Layer.EndScale == Layer.StartScale);
			TestTrue(TEXT("Short impact after warning"), !Layer.bHold && Layer.Delay == 0.f && Layer.Duration < .8f);
			TestTrue(TEXT("Within the warning radius"), Mesh && Mesh->GetBounds().SphereRadius <= 500. &&
				Mesh->GetBounds().SphereRadius > 400.);
		}
	}
	TestEqual(TEXT("Only one fracture layer"), Count, 1);
	const UMmoEntityVisuals* Visuals = LoadObject<UMmoEntityVisuals>(nullptr, UMmoEntityVisuals::Path);
	const FMmoEntityVisual* Giant = Visuals ? Visuals->Find(UMmoEntityVisuals::MonsterKind(), 10) : nullptr;
	UAnimSequence* Slam = Giant ? Giant->SkillMotions.FindRef(901).LoadSynchronous() : nullptr;
	const USkeletalMesh* Body = Giant ? Giant->Mesh.LoadSynchronous() : nullptr;
	TestTrue(TEXT("Separate telegraphed strike"), Slam && Body && Slam != Giant->Attack.LoadSynchronous() &&
		Slam->GetSkeleton() == Body->GetSkeleton() && FMath::IsNearlyEqual(Slam->GetPlayLength() * .5f, .8f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMmoMeteorTest, "Mmo.Art.Meteor", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMmoMeteorTest::RunTest(const FString& Parameters)
{
	const UMmoCues* Cues = LoadObject<UMmoCues>(nullptr, UMmoCues::Path);
	const FMmoCueRow* Approach = Cues ? Cues->Find(EMmoCue::SkillApproach, 0, 202) : nullptr;
	const FMmoCueRow* Hit = Cues ? Cues->Find(EMmoCue::SkillHit, 0, 202) : nullptr;
	if (!TestTrue(TEXT("Targeted descent and separate impact"), Approach && Approach->Layers.Num() >= 2 && Hit && Hit->Key == 202 && !Hit->Layers.IsEmpty()))
	{
		return false;
	}
	const FMmoFxLayer& Rock = Approach->Layers[0];
	const FMmoFxLayer& Plume = Approach->Layers[1];
	TestTrue(TEXT("No sound or shake before confirmation"), Approach->Sound.IsNull() && Approach->Shake == 0.f &&
		Approach->Light.Intensity == 0.f && !Cues->Find(EMmoCue::SkillApproach, 0, 205));
	TestTrue(TEXT("Wake follows the rock"), Rock.From == Plume.From && Rock.To == Plume.To &&
		Rock.Duration == Plume.Duration && Rock.From.Z > 320. && Rock.To.Z < 0. && Rock.To.Size2D() < 1. &&
		Rock.Duration > .3f && Rock.Duration < 1.5f);
	TestTrue(TEXT("Impact without second fall"), Hit->Light.Delay == 0.f && Hit->Light.Intensity > 0.f &&
		!Hit->Layers.ContainsByPredicate([](const FMmoFxLayer& Layer) { return Layer.From.Z > 280. || Layer.Delay > .1f; }));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMmoPlayerBoonTest, "Mmo.Art.PlayerBoons", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMmoPlayerBoonTest::RunTest(const FString& Parameters)
{
	const UMmoCues* Cues = LoadObject<UMmoCues>(nullptr, UMmoCues::Path);
	const UMmoEntityVisuals* Visuals = LoadObject<UMmoEntityVisuals>(nullptr, UMmoEntityVisuals::Path);
	if (!TestNotNull(TEXT("Cue table"), Cues) || !TestNotNull(TEXT("Player visuals"), Visuals))
	{
		return false;
	}
	const struct FBoon { int32 Key; int32 Id; const TCHAR* Clip; } Cases[] = {
		{ UMmoEntityVisuals::KnightKey(), 103, TEXT("Aegis") },
		{ UMmoEntityVisuals::KnightKey(), 106, TEXT("Fury") },
		{ UMmoEntityVisuals::MageKey(), 203, TEXT("Heal") },
		{ UMmoEntityVisuals::ArcherKey(), 303, TEXT("Hawk") }
	};
	for (const FBoon& Item : Cases)
	{
		const FMmoEntityVisual* Look = Visuals->Find(UMmoEntityVisuals::PlayerKind(), Item.Key);
		UAnimSequence* Pose = Look ? Look->SkillMotions.FindRef(Item.Id).LoadSynchronous() : nullptr;
		TestTrue(TEXT("Dedicated support pose"), Pose && Pose->GetName().EndsWith(FString(TEXT("_")) + Item.Clip) &&
			Pose->GetPlayLength() > 1.f && Look->Skill.Get() != Pose);
	}
	const auto* Focus = Cues->Find(EMmoCue::SpellFocus, UMmoEntityVisuals::PlayerKind(), UMmoEntityVisuals::MageKey());
	TSet<FColor> Colors;
	for (int32 Id : {202, 203, 205, 206})
	{
		const auto* Charge = Cues->Find(EMmoCue::SpellFocus, 0, Id);
		if (!TestTrue(TEXT("Dedicated staff charge"), Charge && Charge->Key == Id && !Charge->Layers.IsEmpty() &&
			Focus && !Focus->Layers.IsEmpty() && Charge->Layers[0].bHold))
		{
			return false;
		}
		const auto& Layer = Charge->Layers[0];
		Colors.Add((Layer.Color / Layer.Color.GetMax()).ToFColor(false));
	}
	TestEqual(TEXT("Fire, life and spirit light the staff differently"), Colors.Num(), 3);
	const auto* Archer = Visuals->Find(UMmoEntityVisuals::PlayerKind(), UMmoEntityVisuals::ArcherKey());
	for (const TPair<int32, const TCHAR*>& Shot : { TPair<int32, const TCHAR*>{302, TEXT("_Snare")}, {305, TEXT("_Silence")}, {306, TEXT("_Star")} })
	{
		// 0.5초에 쏜 뒤 거두는 시간까지 있어야 한다.
		UAnimSequence* Motion = Archer ? Archer->SkillMotions.FindRef(Shot.Key).LoadSynchronous() : nullptr;
		TestTrue(TEXT("Each arrow skill has its own shot"), Motion && Motion->GetName().EndsWith(Shot.Value) && Motion->GetPlayLength() > 1.f);
	}
	// 평타와 색이 다른 화살은 당기는 빛도 제 색이어야 한다.
	const auto* Draw = Cues->Find(EMmoCue::SpellFocus, UMmoEntityVisuals::PlayerKind(), UMmoEntityVisuals::ArcherKey());
	for (int32 Id : { 302, 306 })
	{
		const auto* Own = Cues->Find(EMmoCue::SpellFocus, 0, Id);
		TestTrue(TEXT("Coloured arrows gather their own light"), Draw && Own && !Own->Layers.IsEmpty() && Own->Layers[0].Color != Draw->Layers[0].Color);
	}
	const auto* Knight = Visuals->Find(UMmoEntityVisuals::PlayerKind(), UMmoEntityVisuals::KnightKey());
	UAnimSequence* Smash = Knight ? Knight->SkillMotions.FindRef(102).LoadSynchronous() : nullptr;
	UAnimSequence* Low = Knight ? Knight->SkillMotions.FindRef(105).LoadSynchronous() : nullptr;
	TestTrue(TEXT("Hamstring has its own low sweep"), Low && Low->GetName().EndsWith(TEXT("_Hamstring")) && Low->GetPlayLength() > .9f);
	TestTrue(TEXT("The smash shows the sword instead of a shield"), Smash && Smash->GetName().EndsWith(TEXT("_Bash")));
	for (const auto& [Cue, Key] : { TPair<EMmoCue, int32>(EMmoCue::PickUp, 0), TPair<EMmoCue, int32>(EMmoCue::MoveMark, 0), TPair<EMmoCue, int32>(EMmoCue::Buffed, 3), TPair<EMmoCue, int32>(EMmoCue::Buffed, 4) })
	{
		const FMmoCueRow* Row = Cues->Find(Cue, 0, Key);
		TestTrue(TEXT("Everyday cues are drawn, and buffs stay while they last"), Row && !Row->Layers.IsEmpty() && Row->Layers[0].bHold == (Cue == EMmoCue::Buffed));
	}
	// 수호의 시전 방패가 스미기 전에 도는 방패가 나와야 빛이 비는 순간이 없다.
	const FMmoCueRow* Raise = Cues->Find(EMmoCue::SkillCast, 0, 103);
	const FMmoCueRow* Ward = Cues->Find(EMmoCue::Buffed, 0, 4);
	TestTrue(TEXT("Orbiting shields take over from the raised ones"), Raise && Ward && !Raise->Layers.IsEmpty() && !Ward->Layers.IsEmpty() && Ward->Layers[0].Mesh == Raise->Layers[0].Mesh
		&& Ward->Layers[0].Delay < Raise->Layers[0].Delay + Raise->Layers[0].Duration);
	for (EMmoCue Cue : { EMmoCue::Snared, EMmoCue::Dazed, EMmoCue::Rooted })
	{
		const FMmoCueRow* State = Cues->Find(Cue, 0, 0);
		if (!TestTrue(TEXT("Single held layer for a confirmed condition"), State && State->Layers.Num() == 1 && State->Layers[0].bHold))
		{
			return false;
		}
		if (Cue != EMmoCue::Dazed)
		{
			// 느려진 몸은 땅에 붙은 가닥이, 묶인 몸은 덩굴이 감는다.
			TestEqual(TEXT("Slows and roots look different"), State->Layers[0].Material.GetAssetName(), FString(Cue == EMmoCue::Snared ? TEXT("M_VfxMire") : TEXT("M_VfxVine")));
			continue;
		}
		const UStaticMesh* Mark = State->Layers[0].Mesh.LoadSynchronous();
		TestTrue(TEXT("Condition geometry and shader"), Mark && Mark->GetMaterial(0) &&
			Mark->GetMaterial(0) == State->Layers[0].Material.LoadSynchronous() &&
			Mark->GetNumTriangles(0) == 12);
		if (!Mark || !Mark->GetRenderData())
		{
			return false;
		}
		const auto& Geometry = Mark->GetRenderData()->LODResources[0];
		const auto Indices = Geometry.IndexBuffer.GetArrayView();
		const auto Slot = [&](int32 Index)
		{
			return FMath::FloorToInt(.5f * Geometry.VertexBuffers.StaticMeshVertexBuffer.GetVertexUV(Indices[Index], 0).Y);
		};
		for (int32 I = 0; I + 2 < Indices.Num(); I += 3)
		{
			if (Slot(I) != Slot(I + 1) || Slot(I) != Slot(I + 2))
			{
				AddError(TEXT("A condition triangle joins unrelated UV strips"));
				return false;
			}
		}
	}
	// 덩굴은 실제로 묶였다고 서버가 확인한 동안에만 나온다. 타격에도 있으면 묶이지 않는 보스에게도 감긴다.
	const FMmoCueRow* Snare = Cues->Find(EMmoCue::SkillHit, 0, 302);
	TestTrue(TEXT("The snare's hit has no vines of its own"), Snare && !Snare->Layers.IsEmpty()
		&& !Snare->Layers.ContainsByPredicate([](const FMmoFxLayer& Layer) { return Layer.Material.GetAssetName() == TEXT("M_VfxVine"); }));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMmoPlayerVfxTest, "Mmo.Art.PlayerVfx", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMmoPlayerVfxTest::RunTest(const FString& Parameters)
{
	const UMmoCues* Cues = LoadObject<UMmoCues>(nullptr, UMmoCues::Path);
	if (!TestNotNull(TEXT("Cue table"), Cues))
	{
		return false;
	}
	// 판정이 원인 스킬의 지름(m).
	const TMap<int32, double> Areas = { {104, 8.}, {202, 8.}, {204, 10.}, {304, 8.} };
	// 땅의 자국 없이 모양이 직접 범위를 그리는 스킬. 크기 1일 때의 지름(m)이다.
	const TMap<FName, double> Drawn = { {TEXT("M_VfxRain"), 8.} };
	const TSet<int32> Support = { 103, 106, 203, 206, 303 };
	// 화살과 치명타가 이 색을 따라간다. 화살비는 금빛, 고요의 화살은 보랏빛이다.
	const FLinearColor Rain = Cues->Find(EMmoCue::SkillHit, 0, 304)->Hue(), Quiet = Cues->Find(EMmoCue::SkillHit, 0, 305)->Hue();
	TestTrue(TEXT("Arrow rain strikes gold"), Rain.R > Rain.G && Rain.G > Rain.B * 1.5f);
	TestTrue(TEXT("The quiet arrow strikes violet"), Quiet.B > Quiet.R && Quiet.R > Quiet.G);
	for (const int32 First : { 101, 201, 301 })
	{
		for (int32 Id = First; Id < First + 6; ++Id)
		{
			const FMmoCueRow* Cast = Cues->Find(EMmoCue::SkillCast, 0, Id);
			const FMmoCueRow* Strike = Cues->Find(EMmoCue::SkillHit, 0, Id);
			if (!TestTrue(*FString::Printf(TEXT("%d has its own rows"), Id), Cast && Strike && Cast->Key == Id && Strike->Key == Id))
			{
				return false;
			}
			TestTrue(*FString::Printf(TEXT("%d keeps its sounds"), Id), !Cast->Sound.IsNull() && Strike->Sound.IsNull() == Support.Contains(Id));
			TestFalse(*FString::Printf(TEXT("%d is visible"), Id), Cast->Layers.IsEmpty() && Strike->Layers.IsEmpty());
			for (const EMmoCue Cue : { EMmoCue::SkillCharge, EMmoCue::SkillCast, EMmoCue::SkillApproach, EMmoCue::SkillHit, EMmoCue::SkillWound })
			{
				const FMmoCueRow* Row = Cues->Find(Cue, 0, Id);
				if (!Row || Row->Key != Id)
				{
					continue;
				}
				TestTrue(*FString::Printf(TEXT("%d uses shapes only"), Id), Row->Effect.IsNull());
				int32 Triangles = 0;
				for (const FMmoFxLayer& Layer : Row->Layers)
				{
					const UStaticMesh* Shape = Layer.Mesh.LoadSynchronous();
					const UMaterialInterface* Surface = Layer.Material.LoadSynchronous();
					if (!TestTrue(*FString::Printf(TEXT("%d layer has a mesh and a player material"), Id), Shape && Surface && Surface->GetName().StartsWith(TEXT("M_Vfx"))))
					{
						return false;
					}
					// 가산으로 겹치면 톤 커브가 흰색으로 빼는 밝기를 금세 넘는다.
					TestNotEqual(*FString::Printf(TEXT("%d %s covers what is behind it"), Id, *Surface->GetName()), static_cast<int32>(Surface->GetBlendMode()), static_cast<int32>(BLEND_Additive));
					Triangles += Shape->GetNumTriangles(0);
					TestEqual(*FString::Printf(TEXT("%d holds only while charging"), Id), Layer.bHold, Cue == EMmoCue::SkillCharge);
					TestTrue(*FString::Printf(TEXT("%d ends soon"), Id), Layer.bHold || Layer.Delay + Layer.Duration <= 2.5f);
				}
				TestTrue(*FString::Printf(TEXT("%d stays within twelve layers and 5000 triangles (%d)"), Id, Triangles), Row->Layers.Num() <= 12 && Triangles <= 5000);
			}
			if (const double* Width = Areas.Find(Id))
			{
				double Reach = 0.;
				for (const FMmoFxLayer& Layer : Strike->Layers)
				{
					const double* Shape = Drawn.Find(FName(Layer.Material.GetAssetName()));
					Reach = FMath::Max(Reach, Layer.bGround ? Layer.EndScale.X : Shape ? *Shape * Layer.EndScale.X : 0.);
				}
				TestTrue(*FString::Printf(TEXT("%d shows its real area (%.1f m)"), Id, Reach), Reach >= *Width && Reach <= *Width * 1.35);
			}
		}
	}
	// 냉기는 한 번에 솟아 멈췄다가 깨진다. 얼음은 층의 크기로 자라지 않고, 깨지는 충격과 냉기는 얼음이 서 있는 동안 늦게 온다.
	// 피는 칼이 닿을 시각이 아니라 피해가 들어온 때에만 나야 한다.
	const auto Bleeds = [Cues](EMmoCue Cue)
	{
		static const TSet<FString> Gore = { TEXT("M_VfxSpurt"), TEXT("M_VfxCrown"), TEXT("M_VfxGore"), TEXT("M_VfxMiasma"), TEXT("M_VfxSplatter") };
		const FMmoCueRow* Row = Cues->Find(Cue, 0, 105);
		return Row && Row->Key == 105 && Row->Layers.ContainsByPredicate([](const FMmoFxLayer& Layer) { return Gore.Contains(Layer.Material.GetAssetName()); });
	};
	TestTrue(TEXT("The hamstring cut bleeds only once damage lands"), Bleeds(EMmoCue::SkillWound) && !Bleeds(EMmoCue::SkillHit) && !Bleeds(EMmoCue::SkillCast));
	const TArray<FMmoFxLayer>& Frost = Cues->Find(EMmoCue::SkillHit, 0, 204)->Layers;
	const FMmoFxLayer* Spikes = Frost.FindByPredicate([](const FMmoFxLayer& Layer) { return Layer.Material.GetAssetName() == TEXT("M_VfxIce"); });
	TestTrue(TEXT("Frost springs up at once"), Spikes && Spikes->Delay == 0.f && Spikes->StartScale == Spikes->EndScale);
	TestTrue(TEXT("Frost holds and then shatters"), Spikes && Frost.ContainsByPredicate([Spikes](const FMmoFxLayer& Layer) { return Layer.Delay >= .5f && Layer.Delay < Spikes->Duration; }));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMmoSwordTest, "Mmo.Art.SwordWake", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMmoSwordTest::RunTest(const FString& Parameters)
{
	const UMmoCues* Cues = LoadObject<UMmoCues>(nullptr, UMmoCues::Path);
	const UMmoEntityVisuals* Visuals = LoadObject<UMmoEntityVisuals>(nullptr, UMmoEntityVisuals::Path);
	const int32 Player = UMmoEntityVisuals::PlayerKind();
	const int32 Knight = UMmoEntityVisuals::KnightKey();
	const FMmoEntityVisual* Look = Visuals ? Visuals->Find(Player, Knight) : nullptr;
	const USkeletalMesh* Mesh = Look ? Look->Mesh.LoadSynchronous() : nullptr;
	const USkeletalMeshSocket* Socket = Mesh ? Mesh->FindSocket(UMmoEntityVisuals::SwordPoint) : nullptr;
	if (!TestNotNull(TEXT("Sword tip socket exists"), Socket) || !TestNotNull(TEXT("Cue table loads"), Cues) ||
		!TestEqual(TEXT("Sword tip is on the weapon"), Socket->BoneName, FName(TEXT("Weapon_R"))))
	{
		return false;
	}
	const FMatrix Bind = Mesh->GetComposedRefPoseMatrix(Socket->BoneName);
	const double Reach = FVector(Bind.TransformVector(Socket->RelativeLocation)).Size() * Look->Scale;
	TestTrue(TEXT("Tip is at blade length"), Reach > 70. && Reach < 105.);
	TestTrue(TEXT("An early hit waits for the blade"), UMmoSwordWake::AboutToLand(.25f, .28f, .55f));
	TestFalse(TEXT("A landed blade does not wait"), UMmoSwordWake::AboutToLand(.28f, .28f, .55f));
	TestFalse(TEXT("A far blade does not hold the hit"), UMmoSwordWake::AboutToLand(.1f, .28f, .55f));
	TestFalse(TEXT("A whirl hits all the way round"), UMmoSwordWake::AboutToLand(.75f, .8f, .8f));
	for (int32 Skill : {0, 101, 105})
	{
		const FMmoCueRow* Row = Skill ? Cues->Find(EMmoCue::SkillHit, 0, Skill) : Cues->Find(EMmoCue::Hit, Player, Knight);
		if (!TestTrue(TEXT("Impact layers remain"), Row && !Row->Layers.IsEmpty()))
		{
			return false;
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMmoHitTest, "Mmo.Art.HitCues", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMmoHitTest::RunTest(const FString& Parameters)
{
	const UMmoCues* Cues = LoadObject<UMmoCues>(nullptr, UMmoCues::Path);
	const UStaticMesh* Chips = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Effects/SM_HitSplinters.SM_HitSplinters"));
	const UMaterialInterface* Shader = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Effects/M_HitSplinters.M_HitSplinters"));
	if (!TestNotNull(TEXT("Cue table loads"), Cues) || !TestNotNull(TEXT("Impact mesh loads"), Chips) ||
		!TestNotNull(TEXT("Impact material loads"), Shader))
	{
		return false;
	}
	for (const int32 Skill : { 101, 102, 105, 201, 205, 301, 302, 305, 306 })
	{
		const FMmoCueRow* Hit = Cues->Find(EMmoCue::SkillHit, 0, Skill);
		int32 Impacts = 0;
		for (const FMmoFxLayer& Layer : Hit ? Hit->Layers : TArray<FMmoFxLayer>())
		{
			Impacts += Layer.bImpact;
			TestFalse(TEXT("A layer bursts on the body or lies on the ground"), Layer.bImpact && Layer.bGround);
		}
		TestTrue(*FString::Printf(TEXT("Skill %d bursts where it hits"), Skill), Impacts > 0);
	}
	// 강타의 빛의 대검은 손에 든 칼에 겹치고, 휘두르는 동작(0.55초)이 끝나기 전에 사라진다. 남으면 실제 칼과 갈라진다.
	const FMmoCueRow* Slam = Cues->Find(EMmoCue::SkillCast, 0, 102);
	if (TestTrue(TEXT("The slam has a sword of light"), Slam && !Slam->Layers.IsEmpty()))
	{
		for (const FMmoFxLayer& Layer : Slam->Layers)
		{
			TestTrue(TEXT("The sword of light stays on the held sword"), Layer.bHeld && Layer.Delay + Layer.Duration <= .55f);
		}
	}
	// 큰 몸에서 퍼지는 거리만 늘리려면 굵기를 덜어 낼 값이 재질에 있어야 한다.
	const UMaterialInterface* Sparks = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Effects/M_VfxBurst.M_VfxBurst"));
	float Slim = -1.f;
	TestTrue(TEXT("Sparks keep their width on large bodies"), Sparks && Sparks->GetScalarParameterDefaultValue(FName(TEXT("Slim")), Slim) && Slim == 0.f);
	TSet<FColor> Colors;
	const int32 Player = UMmoEntityVisuals::PlayerKind();
	for (const auto& Pair : TArray<TPair<int32, int32>>{
		{Player, UMmoEntityVisuals::KnightKey()}, {Player, UMmoEntityVisuals::MageKey()},
		{Player, UMmoEntityVisuals::ArcherKey()}, {UMmoEntityVisuals::MonsterKind(), 0}, {0, 0}})
	{
		const FMmoCueRow* Hit = Cues->Find(EMmoCue::Hit, Pair.Key, Pair.Value);
		if (!TestNotNull(TEXT("Hit cue exists"), Hit))
		{
			return false;
		}
		TestEqual(TEXT("Expected source kind"), Hit->Kind, Pair.Key);
		TestEqual(TEXT("Expected source key"), Hit->Key, Pair.Value);
		if (Pair.Key == Player)
		{
			if (!TestFalse(TEXT("Player hit has layers"), Hit->Layers.IsEmpty()))
			{
				return false;
			}
			for (const FMmoFxLayer& Layer : Hit->Layers)
			{
				TestTrue(TEXT("Short player hit"), !Layer.bHold && Layer.Delay + Layer.Duration <= .7f);
			}
			Colors.Add((Hit->Layers[0].Color / Hit->Layers[0].Color.GetMax()).ToFColor(false));
			const FMmoCueRow* Critical = Cues->Find(EMmoCue::Critical, Pair.Key, Pair.Value);
			if (!TestTrue(TEXT("Critical has its own row"), Critical && Critical->Key == Pair.Value && !Critical->Layers.IsEmpty()))
			{
				return false;
			}
			// 섬광이나 참격 하나를 키우면 대상이 가려진다. 무게는 겹 전체의 크기로 본다.
			const auto Reach = [](const FMmoCueRow& Row)
			{
				double Total = 0.;
				for (const FMmoFxLayer& Layer : Row.Layers)
				{
					Total += Layer.EndScale.X;
				}
				return Total;
			};
			TestTrue(TEXT("Critical reaches farther with a brief flash in the class color"), Reach(*Critical) > 1.5 * Reach(*Hit) &&
				Critical->Layers[0].Duration <= .3f && Critical->Layers[0].Color == Hit->Layers[0].Color);
			TestTrue(TEXT("Critical has its own sound"), !Critical->Sound.IsNull() && Critical->Sound != Hit->Sound);
			continue;
		}
		int32 Count = 0;
		for (const FMmoFxLayer& Layer : Hit->Layers)
		{
			if (Layer.Mesh.ToSoftObjectPath() != FSoftObjectPath(Chips))
			{
				continue;
			}
			++Count;
			TestTrue(TEXT("Impact uses chip material"), Layer.Material.ToSoftObjectPath() == FSoftObjectPath(Shader));
			TestTrue(TEXT("Short independent burst"), Layer.Duration > .1f && Layer.Duration < .6f && !Layer.bHold);
			TestTrue(TEXT("Gravity after ejection"), Layer.To.Z < Layer.From.Z && Layer.EndScale.Z > Layer.StartScale.Z);
		}
		TestEqual(TEXT("One burst per hit"), Count, 1);
	}
	TestEqual(TEXT("Distinct player hit colors"), Colors.Num(), 3);

	// 칼만 벤 자국을 남긴다. 이빨, 둔기, 화살, 마법은 평타와 치명타 모두 다른 모양이다.
	const int32 Monster = UMmoEntityVisuals::MonsterKind();
	for (const auto& [Kind, Key, bCuts] : TArray<TTuple<int32, int32, bool>>{ { Player, UMmoEntityVisuals::KnightKey(), true }, { Player, UMmoEntityVisuals::ArcherKey(), false },
		{ Player, UMmoEntityVisuals::MageKey(), false }, { Monster, 8, true }, { Monster, 5, false }, { Monster, 9, false }, { Monster, 6, false }, { Monster, 23, false } })
	{
		for (const EMmoCue Cue : { EMmoCue::Hit, EMmoCue::Critical })
		{
			const FMmoCueRow* Blow = Cues->Find(Cue, Kind, Key);
			const bool bFound = Blow && Blow->Layers.ContainsByPredicate([](const FMmoFxLayer& Layer)
			{
				const FString Look = Layer.Material.ToSoftObjectPath().GetAssetName();
				return Look == TEXT("M_VfxFlash") || Look == TEXT("M_VfxSlash");
			});
			TestEqual(*FString::Printf(TEXT("Attacker %d:%d leaves a cut"), Kind, Key), bFound, bCuts);
			TestTrue(TEXT("Every blow is heard"), Blow && !Blow->Sound.IsNull());
		}
	}

	// 같은 둔기라도 수정, 바닷물, 쇳물로 된 몸은 그 재료가 함께 튄다.
	for (const auto& [Key, Look] : TMap<int32, FString>{ { 10, TEXT("M_VfxShard") }, { 19, TEXT("M_VfxFountain") }, { 29, TEXT("M_VfxFountain") } })
	{
		const FMmoCueRow* Blow = Cues->Find(EMmoCue::Hit, Monster, Key);
		TestTrue(TEXT("The body's matter splashes"), Blow && Blow->Layers.Last().Material.ToSoftObjectPath().GetAssetName() == Look);
	}

	const int32 Summon = UMmoEntityVisuals::SummonKind();
	const FMmoCueRow* Spirit = Cues->Find(EMmoCue::Hit, Summon, 12);
	const FMmoCueRow* Base = Cues->Find(EMmoCue::Hit, 0, 0);
	int32 Rows = 0;
	for (const FMmoCueRow& Row : Cues->Rows)
	{
		Rows += Row.Kind == Summon && Row.Key == 0 && Row.Cue == EMmoCue::Hit;
	}
	TestEqual(TEXT("One summon fallback"), Rows, 1);
	if (!TestTrue(TEXT("Summon hit resolves to independent layers"), Spirit && Spirit->Kind == Summon && Spirit->Layers.Num() == 2))
	{
		return false;
	}
	const FMmoFxLayer& Flash = Spirit->Layers[0];
	const FMmoFxLayer& Rise = Spirit->Layers[1];
	TestTrue(TEXT("Impact audio is shared"), Base && Spirit->Sound == Base->Sound);
	TestTrue(TEXT("Spirit uses the same burst mesh"), Rise.Mesh.ToSoftObjectPath() == FSoftObjectPath(Chips));
	TestTrue(TEXT("Spirit light keeps the hand palette"), Flash.Color.G > 3 * Flash.Color.R &&
		Rise.Color.B > 3 * Rise.Color.R && Rise.Color.G > Rise.Color.B);
	TestTrue(TEXT("Flecks float away after flash"), Rise.To.Z > Rise.From.Z &&
		Flash.Duration < Rise.Duration && Rise.Duration <= .45f && !Rise.bHold);
	return true;
}

#endif
