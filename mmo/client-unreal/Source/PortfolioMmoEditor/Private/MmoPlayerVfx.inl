// 세 직업의 기본 공격과 스킬 18개의 연출. MmoCreateEffectAssetsCommandlet.cpp의 머티리얼 생성 함수와 메시 빌더를 공유한다.
//
// 재료는 셋이다. 땅의 판(마법진, 균열, 충격파, 타는 땅), 도형(참격, 기둥, 돔, 폭발, 얼음), 카메라를 보는 띠 묶음(불티, 번개, 나선…).
// 띠 묶음은 메시 하나가 여러 가닥을 한 번에 그린다. UV.x의 짝수 몫이 가닥의 번호, 나머지가 가닥을 따르는 자리, UV.y가 폭이다.
// 정점 셰이더가 번호와 진행도(Phase)로 가닥마다의 길을 계산하므로 입자마다의 CPU 비용이 없다.

constexpr int32 SwarmStrandSegments = 16;

UStaticMesh* BuildSwarm(const TCHAR* Path, int32 Count, int32 Segments, UMaterialInterface& Material)
{
	TArray<FVector3f> Points;
	TArray<FVector2f> UVs;
	TArray<int32> Triangles;
	for (int32 Id = 0; Id < Count; ++Id)
	{
		for (int32 I = 0; I <= Segments; ++I)
		{
			const float S = static_cast<float>(I) / Segments;
			for (const float V : { 0.f, 1.f })
			{
				// 셰이더가 같은 식으로 이 자리를 빼고 가닥의 자리로 옮긴다. 상자는 화면 밖 컬링의 범위가 된다.
				Points.Emplace((S - .5f) * 400.f, (V - .5f) * 400.f, (V - .5f) * 360.f);
				UVs.Emplace(2.f * Id + S, V);
			}
			if (I)
			{
				const int32 N = Points.Num() - 4;
				Triangles.Append({ N, N + 1, N + 2, N + 2, N + 1, N + 3 });
			}
		}
	}
	return MmoMeshBuilder::Create(Path, Points, UVs, Triangles, &Material, false);
}

/**
 * 사각 판에서 투명한 자리를 잘라 낸 묶음. Outlines는 판마다 가운데에서 본 꼭짓점(s, v. 0–1)이고, 판이 모자라면 마지막 것을 쓴다.
 * 셰이더는 사각 판과 같은 좌표를 받으므로 남은 자리의 그림은 같다. 메시의 UV는 16비트라 꼭짓점은 1/32의 배수에 둔다(판 32개까지 정확함).
 */
UStaticMesh* BuildCut(const TCHAR* Path, int32 Count, TConstArrayView<TArray<FVector2f>> Outlines, UMaterialInterface& Material)
{
	TArray<FVector3f> Points;
	TArray<FVector2f> UVs;
	TArray<int32> Triangles;
	const auto Corner = [&](int32 Id, const FVector2f& At)
	{
		// 자리는 BuildSwarm의 사각 판과 같은 식이다.
		Points.Emplace((At.X - .5f) * 400.f, (At.Y - .5f) * 400.f, (At.Y - .5f) * 360.f);
		UVs.Emplace(2.f * Id + At.X, At.Y);
	};
	for (int32 Id = 0; Id < Count; ++Id)
	{
		const TArray<FVector2f>& Outline = Outlines[FMath::Min(Id, Outlines.Num() - 1)];
		const int32 Hub = Points.Num(), Sides = Outline.Num();
		Corner(Id, FVector2f(.5f, .5f));
		for (int32 I = 0; I < Sides; ++I)
		{
			Corner(Id, Outline[I]);
			Triangles.Append({ Hub, Hub + 1 + I, Hub + 1 + (I + 1) % Sides });
		}
	}
	return MmoMeshBuilder::Create(Path, Points, UVs, Triangles, &Material, false);
}

/** 섬광의 판 둘. 둥근 빛과 네 끝의 빛줄기만 덮는다. 둘째 판의 그림은 45도 돌아 1/1.7로 줄어 있다(Burst, Flash). */
UStaticMesh* BuildFlares(UMaterialInterface& Material)
{
	TArray<TArray<FVector2f>> Outlines;
	for (const float Scale : { 1.f, 1.f / 1.7f })
	{
		TArray<FVector2f>& Outline = Outlines.AddDefaulted_GetRef();
		for (int32 I = 0; I < 24; ++I)
		{
			// 빛은 반지름 0.85 밖에서 화면의 한 단계보다 어둡고, 빛줄기만 1까지 간다.
			const float Turns[] = { 0.f, 8.f, 26.5f, 45.f, 63.5f, 82.f };
			const float Angle = FMath::DegreesToRadians(Turns[I % 6] + 90.f * (I / 6) + (Scale < 1.f ? 45.f : 0.f));
			const float R = (I % 6 ? .875f : 1.f) * Scale;
			const auto Snap = [](float X) { return FMath::Clamp(FMath::RoundToFloat((X * .5f + .5f) * 256.f) / 256.f, 0.f, 1.f); };
			Outline.Emplace(Snap(R * FMath::Cos(Angle)), Snap(R * FMath::Sin(Angle)));
		}
	}
	return BuildCut(TEXT("/Game/Effects/SM_VfxFlares"), 2, Outlines, Material);
}

/** 플립북(art/effects/source/fluid.py)의 연기나 폭발을 덮는 판. Cells는 칸에서 그림이 있는 자리(가로, 위에서 세로. 1/32)의 꼭짓점이다. */
UStaticMesh* BuildPuffs(const TCHAR* Path, std::initializer_list<FVector2f> Cells, UMaterialInterface& Material)
{
	TArray<FVector2f> Outline;
	for (const FVector2f& Cell : Cells)
	{
		Outline.Emplace(1.f - Cell.Y / 32.f, Cell.X / 32.f);
	}
	return BuildCut(Path, 18, { Outline }, Material);
}

/**
 * 빛나는 겹의 색을 달군 쇠처럼 다듬는다. 약한 빛은 짙고 어둡게 눌러 가는 선만 남기고, 셀수록 밝은 색을 거쳐 흰 심이 된다.
 * 밝기를 고르게 올리면 물감처럼 평평해지고, 가산으로 겹치면 필름 톤 커브가 흰색으로 빼서 파스텔색이 된다. 그래서 밝은 만큼만 뒤를 가린다.
 * 화면을 여러 번 덮는 계산이라 휴대폰에서 빠른 16비트(half)로 한다. 자리와 난수는 32비트로 둔다.
 */
FString Vivid(const TCHAR* Code, bool bFloat4)
{
	FString Out(Code);
	const int32 At = Out.Find(TEXT("return "), ESearchCase::CaseSensitive, ESearchDir::FromEnd);
	check(At != INDEX_NONE && Out.EndsWith(TEXT(";")));
	const FString Value = Out.Mid(At + 7).LeftChop(1);
	return Out.Left(At) + (bFloat4 ? TEXT("half4 lit_ = ") + Value + TEXT(";\n") : TEXT("half4 lit_ = half4(") + Value + TEXT(",0.);\n")) + TEXT(
		"half white_ = min(lit_.r,min(lit_.g,lit_.b)); lit_.rgb -= white_;\n"
		"half peak_ = max(lit_.r,max(lit_.g,lit_.b)), heat_ = 1.3*peak_+1.9*white_;\n"
		"half3 hue_ = pow(lit_.rgb/max(peak_,.0001),lerp(1.7,.74,smoothstep(.5,10.,heat_)));\n"
		"lit_.a = max(lit_.a,.6*(1.-exp(-.35*heat_)));\n"
		"half glow_ = heat_*lerp(.22,1.,smoothstep(0.,5.5,heat_));\n"
		"lit_.rgb = hue_*10.*(1.-exp(-glow_/9.))+16.*smoothstep(9.5,15.,heat_);\n"
		"return lit_;");
}

/**
 * 띠 묶음의 머티리얼. Path는 e(가닥을 따르는 자리 0–1)와 t(진행도)로 p(cm)를, Size는 w(반폭)와 h(양 끝을 늘이는 길이)를 정한다.
 * Size는 판의 모서리 corner(−1–1)도 바꿀 수 있다. 둘 다 r(가닥마다의 난수 넷)과 id를 쓴다. Pixel은 s(0–1), v(−1–1), r, id로 색을 돌려준다.
 * Cell이 있으면 플립북이다. 판마다 한 번이면 되는 계산을 정점에서 하고, Pixel은 r 대신 Seed(앞뒤 칸의 자리)와 Cell(칸 안의 자리, 섞는 비율, 세기)을 쓴다.
 */
UMaterial* MakeSwarm(const TCHAR* Name, bool bStrand, const TCHAR* Path, const TCHAR* Size, const TCHAR* Pixel,
	EBlendMode Blend = BLEND_Additive, UTexture2D* Noise = nullptr, float SoftEdge = 0.f, const TCHAR* Cell = nullptr)
{
	const FString Motion = TEXT("float id = floor(UV.x*.5+.01), s = saturate(UV.x-2.*id), t = Phase;\n") + SwarmRandom +
		(bStrand ? TEXT("float ends[3] = { s-.0625, s, s+.0625 };\n") : TEXT("float ends[3] = { 0., s, 1. };\n")) +
		TEXT("float3 q[3]; float w = 0., h = 0.; float2 corner = float2(UV.y,s)*2.-1.;\n"
			"for (int k = 0; k < 3; ++k) {\nfloat e = ends[k]; float3 p = 0;\n") + Path + TEXT("\nq[k] = p; }\n{\n") + Size + TEXT(
			"\n}\n"
			"float scale = length(TransformLocalVectorToWorld(Parameters, float3(1.,0.,0.)));\n"
			"float3 home = float3((s-.5)*400.,(UV.y-.5)*400.,(UV.y-.5)*360.);\n"
			"float3 at = TransformLocalVectorToWorld(Parameters, q[1]-home);\n"
			"float3 along = TransformLocalVectorToWorld(Parameters, q[2]-q[0]);\n"
			"float3 look = ResolvedView.ViewForward;\n"
			"along -= look*dot(along,look);\n"
			"float span = length(along);\n"
			"along = span > .01 ? along/span : ResolvedView.ViewUp;\n"
			"return at + (cross(along,look)*corner.x*w + along*corner.y*h)*scale;");
	const FString Shade = Cell ? FString(Pixel) : FString(TEXT("float id = floor(UV.x*.5+.01), s = saturate(UV.x-2.*id), v = UV.y*2.-1., t = Phase;\nfloat4 r = Seed;\n")) + Pixel;
	return Blend == BLEND_Additive
		? MakeStreakMaterial(Name, *Vivid(*Shade, false), 0.f, false, BLEND_AlphaComposite, Noise, *Motion, true)
		: MakeStreakMaterial(Name, *Shade, 0.f, false, Blend, Noise, *Motion, true, SoftEdge, Cell);
}

/** 바깥 지름 1 m의 초승달. U는 휘두르는 쪽(오른쪽 → 왼쪽), V는 안 → 바깥이다. 가운데가 두껍고 양 끝이 뾰족하다. */
UStaticMesh* BuildSlash(UMaterialInterface& Material)
{
	TArray<FVector3f> Points;
	TArray<FVector2f> UVs;
	TArray<int32> Triangles;
	constexpr int32 Steps = 48;
	for (int32 I = 0; I <= Steps; ++I)
	{
		const float U = static_cast<float>(I) / Steps;
		const float Angle = FMath::DegreesToRadians(118.f - 236.f * U);
		const float Thick = .30f * FMath::Pow(FMath::Sin(PI * FMath::Clamp(U, .004f, .996f)), .7f);
		for (const float V : { 0.f, .5f, 1.f })
		{
			const float R = 50.f - 100.f * Thick * (1.f - V);
			Points.Emplace(R * FMath::Cos(Angle), R * FMath::Sin(Angle), 5.f * FMath::Square(1.f - V));
			UVs.Emplace(U, V);
		}
		if (I)
		{
			const int32 N = 3 * I;
			for (const int32 K : { 0, 1 })
			{
				Triangles.Append({ N + K - 3, N + K - 2, N + K, N + K, N + K - 2, N + K + 1 });
			}
		}
	}
	return MmoMeshBuilder::Create(TEXT("/Game/Effects/SM_VfxSlash"), Points, UVs, Triangles, &Material, false);
}

/** 바닥이 원점인 지름 1 m, 높이 1 m의 열린 통. 위로 조금 벌어진다. */
UStaticMesh* BuildTube(UMaterialInterface& Material)
{
	TArray<FVector3f> Points;
	TArray<FVector2f> UVs;
	TArray<int32> Triangles;
	constexpr int32 Steps = 40;
	for (int32 I = 0; I <= Steps; ++I)
	{
		const float U = static_cast<float>(I) / Steps;
		for (const float V : { 0.f, 1.f })
		{
			const float R = 42.f + 8.f * V;
			Points.Emplace(R * FMath::Cos(TWO_PI * U), R * FMath::Sin(TWO_PI * U), 100.f * V);
			UVs.Emplace(U, V);
		}
		if (I)
		{
			const int32 N = 2 * I - 2;
			Triangles.Append({ N, N + 1, N + 2, N + 2, N + 1, N + 3 });
		}
	}
	return MmoMeshBuilder::Create(TEXT("/Game/Effects/SM_VfxTube"), Points, UVs, Triangles, &Material, false);
}

/**
 * 바깥으로 기운 얼음 가시. 지름 1 m의 원에서 가운데의 시전자 자리를 비우고 큰 가시 여덟 둘레에 작은 것이 뭉친다. 굵기와 모서리가 고르지 않고 끝이 뾰족하다.
 * 큰 가시는 비스듬히 부러질 덩어리로 나뉘고 속에 잔 조각을 숨긴다. 정점 색이 덩어리의 중심(알파는 튀는 세기)이라 셰이더가 덩어리째 날린다. U의 정수부는 면의 번호, 소수부는 면을 가로지르는 자리, V는 높이다.
 */
UStaticMesh* BuildCrystals(UMaterialInterface& Material)
{
	constexpr int32 Sides = 6;
	TArray<FVector3f> Points, Normals;
	TArray<FVector2f> UVs;
	TArray<FColor> Hearts;
	TArray<int32> Triangles;
	FRandomStream Rng(204);
	int32 Face = 0;
	const auto Spike = [&](float Angle, float Distance, float Height, float Lean, const TArray<float>& Levels)
	{
		const FVector3f Out(FMath::Cos(Angle), FMath::Sin(Angle), 0.f), Side(-Out.Y, Out.X, 0.f);
		const FVector3f Axis = (FVector3f::UpVector + Out * Lean + Side * Rng.FRandRange(-.25f, .25f)).GetSafeNormal();
		const FVector3f Right = FVector3f::CrossProduct(Axis, Out).GetSafeNormal(), Front = FVector3f::CrossProduct(Right, Axis);
		// 솟으며 조금 지나칠 때 밑동이 드러나지 않게 땅속에서 시작한다.
		constexpr float Root = 6.f;
		const float Width = Height * Rng.FRandRange(.19f, .27f);
		float Rough[Sides], Turn[Sides];
		for (int32 K = 0; K < Sides; ++K)
		{
			Rough[K] = Rng.FRandRange(.68f, 1.25f);
			Turn[K] = TWO_PI * (K + Rng.FRandRange(-.22f, .22f)) / Sides;
		}
		TArray<FVector3f> Centers;
		TArray<TArray<FVector3f>> Rings;
		const auto Pack = [](const FVector3f& Heart, uint8 Burst)
		{
			const FVector3f Unit = (Heart + FVector3f(60.f, 60.f, 10.f)) / FVector3f(120.f, 120.f, 60.f) * 255.f;
			return FColor(FMath::RoundToInt(Unit.X), FMath::RoundToInt(Unit.Y), FMath::RoundToInt(Unit.Z), Burst);
		};
		for (const float V : Levels)
		{
			const float Slant = V > 0.f && V < 1.f ? Width * .55f : 0.f;
			const FVector3f Bend = (Right * Rng.FRandRange(-.16f, .16f) + Front * Rng.FRandRange(-.16f, .16f)) * (Width * V);
			Centers.Add(Out * Distance + Axis * ((Height + Root) * V - Root) + Bend);
			TArray<FVector3f>& Ring = Rings.AddDefaulted_GetRef();
			for (int32 K = 0; K < Sides; ++K)
			{
				const float Radius = Width * FMath::Pow(1.f - V, .8f) * Rough[K] * Rng.FRandRange(.86f, 1.14f);
				Ring.Add(Centers.Last() + (Right * FMath::Cos(Turn[K]) + Front * FMath::Sin(Turn[K])) * Radius + Axis * Rng.FRandRange(-Slant, Slant));
			}
		}
		for (int32 L = 0; L + 1 < Levels.Num(); ++L)
		{
			const FColor Packed = Pack((Centers[L] + Centers[L + 1]) * .5f, 0);
			const auto Add = [&](const FVector3f& Point, const FVector3f& Normal, int32 K, float U, float V)
			{
				Points.Add(Point);
				Normals.Add(Normal);
				UVs.Emplace((Face + K) % 32 + U, V);
				Hearts.Add(Packed);
			};
			for (int32 K = 0; K < Sides; ++K)
			{
				const int32 Next = (K + 1) % Sides, N = Points.Num();
				const FVector3f A = Rings[L][K], B = Rings[L][Next], C = Rings[L + 1][K], D = Rings[L + 1][Next];
				const FVector3f OutA = (A - Centers[L]).GetSafeNormal(), OutB = (B - Centers[L]).GetSafeNormal();
				FVector3f Flat = FVector3f::CrossProduct(B - A, C - A).GetSafeNormal();
				Flat *= FMath::Sign(FVector3f::DotProduct(Flat, OutA + OutB));
				// 모서리를 반쯤 둥글려 깎은 보석이 아니라 녹은 얼음처럼 만든다.
				const FVector3f Left = (Flat + OutA * .9f).GetSafeNormal(), Far = (Flat + OutB * .9f).GetSafeNormal();
				Add(A, Left, K, .02f, Levels[L]);
				Add(B, Far, K, .98f, Levels[L]);
				Add(C, Left, K, .02f, Levels[L + 1]);
				Add(D, Far, K, .98f, Levels[L + 1]);
				Triangles.Append({ N, N + 2, N + 1 });
				if (L + 2 < Levels.Num())
				{
					Triangles.Append({ N + 1, N + 2, N + 3 });
				}
			}
			// 깨진 자리의 단면. 붙어 있을 때는 서로 가린다.
			for (const int32 Cut : { L, L + 1 })
			{
				if (Cut == 0 || Cut + 1 == Levels.Num())
				{
					continue;
				}
				const int32 N = Points.Num();
				for (int32 K = 0; K < Sides; ++K)
				{
					Add(Rings[Cut][K], Cut == L ? -Axis : Axis, 0, .5f + .3f * FMath::Cos(Turn[K]), Levels[Cut] + .12f * FMath::Sin(Turn[K]));
				}
				for (int32 K = 1; K + 1 < Sides; ++K)
				{
					Triangles.Append({ N, N + K, N + K + 1 });
				}
			}
		}
		Face += Sides;
		// 깨질 때만 드러나는 잔 조각(사면체).
		for (int32 I = 0; I < 2 * (Levels.Num() - 2); ++I)
		{
			const float V = Rng.FRandRange(.2f, .7f), Size = Width * (1.f - V) * Rng.FRandRange(.35f, .6f);
			const FVector3f Center = Out * Distance + Axis * ((Height + Root) * V - Root);
			const FVector3f Corners[] = { FVector3f(1.f, 1.f, 1.f), FVector3f(1.f, -1.f, -1.f), FVector3f(-1.f, 1.f, -1.f), FVector3f(-1.f, -1.f, 1.3f) };
			for (int32 Skip = 0; Skip < 4; ++Skip, ++Face)
			{
				const FVector3f Normal = -Corners[Skip].GetSafeNormal();
				for (int32 K = 0; K < 4; ++K)
				{
					if (K != Skip)
					{
						Triangles.Add(Points.Num());
						Points.Add(Center + Corners[K] * Size);
						Normals.Add(Normal);
						UVs.Emplace(Face % 32 + .2f * K + .2f, V + .06f * K);
						Hearts.Add(Pack(Center, 255));
					}
				}
			}
		}
	};
	for (int32 I = 0; I < 8; ++I)
	{
		const float Angle = TWO_PI * (I + Rng.FRandRange(-.26f, .26f)) / 8.f, Distance = Rng.FRandRange(19.f, 27.f);
		Spike(Angle, Distance, Rng.FRandRange(18.f, 25.f), Rng.FRandRange(.3f, .6f), { 0.f, .32f, .5f, .7f, 1.f });
		for (const float Way : { -1.f, 1.f })
		{
			Spike(Angle + Way * Rng.FRandRange(.16f, .34f), Distance + Rng.FRandRange(-3.f, 9.f), Rng.FRandRange(9.f, 16.f), Rng.FRandRange(.4f, .9f), { 0.f, .58f, 1.f });
			Spike(Angle + Way * Rng.FRandRange(.05f, .4f), Distance + Rng.FRandRange(6.f, 14.f), Rng.FRandRange(4.f, 8.f), Rng.FRandRange(.6f, 1.1f), { 0.f, 1.f });
		}
	}
	for (int32 I = 0; I < 14; ++I)
	{
		Spike(TWO_PI * (I + Rng.FRandRange(-.4f, .4f)) / 14.f, Rng.FRandRange(38.f, 46.f), Rng.FRandRange(3.5f, 7.5f), Rng.FRandRange(.5f, 1.f), { 0.f, 1.f });
	}
	return MmoMeshBuilder::Create(TEXT("/Game/Effects/SM_VfxCrystals"), Points, UVs, Triangles, &Material, false, Normals, Hearts);
}

/** 겹 하나를 이어 적는다. */
struct FVfx
{
	FMmoFxLayer Layer;

	FVfx& At(const FVector& From, const FVector& To) { Layer.From = From; Layer.To = To; return *this; }
	FVfx& At(const FVector& Place) { return At(Place, Place); }
	FVfx& Turn(double Pitch, double Yaw, double Roll) { Layer.Rotation = FRotator(Pitch, Yaw, Roll); return *this; }
	FVfx& Spin(float Speed) { Layer.Spin = Speed; return *this; }
	FVfx& Late(float Delay) { Layer.Delay = Delay; return *this; }
	/** 자리와 크기, 도는 방향까지 좌우를 뒤집는다. 왼쪽에서 오른쪽으로 베는 스킬에 쓴다. */
	FVfx& Mirror()
	{
		for (FVector* Side : { &Layer.From, &Layer.To, &Layer.StartScale, &Layer.EndScale })
		{
			Side->Y = -Side->Y;
		}
		Layer.Rotation.Yaw = -Layer.Rotation.Yaw;
		Layer.Rotation.Roll = -Layer.Rotation.Roll;
		Layer.Spin = -Layer.Spin;
		return *this;
	}
	FVfx& Fade(float In, float Out) { Layer.FadeIn = In; Layer.FadeOut = Out; return *this; }
	FVfx& Hold() { Layer.bHold = true; return *this; }
	FVfx& Impact(bool bAt) { Layer.bImpact = bAt; return *this; }
};

struct FVfxKit
{
	TMap<FName, UMaterial*> Surfaces;
	TMap<FName, UStaticMesh*> Shapes;

	bool Build();

	FVfx Layer(const TCHAR* Shape, const TCHAR* Surface, const FLinearColor& Color, float Duration, const FVector& From, const FVector& To) const
	{
		FVfx Out;
		Out.Layer.Mesh = Shapes.FindChecked(Shape);
		Out.Layer.Material = Surfaces.FindChecked(Surface);
		Out.Layer.Color = Color;
		Out.Layer.Duration = Duration;
		Out.Layer.StartScale = From;
		Out.Layer.EndScale = To;
		Out.Fade(.03f, Duration * .4f);
		return Out;
	}
	/** 땅에 눕는 판. 크기는 지름(m)이다. */
	FVfx Ground(const TCHAR* Surface, const FLinearColor& Color, double From, double To, float Duration) const
	{
		FVfx Out = Layer(TEXT("Plane"), Surface, Color, Duration, FVector(From, From, 1.), FVector(To, To, 1.));
		Out.Layer.bGround = true;
		return Out.At(FVector(0., 0., -94.));
	}
	/** 원점에서 터지는 점과 가닥. 나머지는 셰이더가 땅(원점에서 94 cm 아래)을 기준으로 놓는다. */
	static bool Bursts(const FString& Surface)
	{
		return Surface == TEXT("Burst") || Surface == TEXT("Spray") || Surface == TEXT("Lightning") || Surface == TEXT("Gather");
	}
	/** 작은 점들. Size 1이면 셰이더에 적은 cm 그대로다. */
	FVfx Dots(const TCHAR* Surface, const FLinearColor& Color, double Size, float Duration) const
	{
		return Layer(FCString::Strcmp(Surface, TEXT("Dust")) ? TEXT("Dots") : TEXT("Smoke"), Surface, Color, Duration, FVector(Size), FVector(Size)).Impact(Bursts(Surface));
	}
	/** 길게 휘는 가닥들. */
	FVfx Strands(const TCHAR* Surface, const FLinearColor& Color, double Size, float Duration) const
	{
		return Layer(TEXT("Strands"), Surface, Color, Duration, FVector(Size), FVector(Size)).Impact(Bursts(Surface));
	}
	/** 번쩍이는 별빛. */
	FVfx Flare(const FLinearColor& Color, double Size, float Duration) const
	{
		return Layer(TEXT("Flares"), TEXT("Flare"), Color, Duration, FVector(Size * .55), FVector(Size)).Fade(.02f, Duration * .7f).Impact(true);
	}
	/** 평타와 치명타가 맞는 순간의 섬광. 첫 프레임부터 가장 밝다. 칼은 Flash, 둔기는 Smash, 마법은 Swirl이다. */
	FVfx Flash(const FLinearColor& Color, double Size, float Duration, const TCHAR* Surface = TEXT("Flash")) const
	{
		return Layer(TEXT("Flares"), Surface, Color, Duration, FVector(Size * .85), FVector(Size)).Fade(0.f, Duration * .5f);
	}
	/** 시전자의 몸에서 터지는 섬광. 캐릭터가 앞에 보인다. */
	FVfx Halo(const FLinearColor& Color, double Size, float Duration) const
	{
		return Layer(TEXT("Flares"), TEXT("Halo"), Color, Duration, FVector(Size * .55), FVector(Size)).Fade(.02f, Duration * .7f);
	}
	/** 땅에서 솟는 빛의 통. */
	FVfx Pillar(const FLinearColor& Color, double Width, double Height, float Duration) const
	{
		return Layer(TEXT("Tube"), TEXT("Pillar"), Color, Duration, FVector(Width * .7, Width * .7, Height), FVector(Width, Width, Height)).At(FVector(0., 0., -96.));
	}
	/** 초승달 참격. Roll로 베는 면을 기울인다. */
	FVfx Slash(const FLinearColor& Color, double Size, double Roll, float Duration) const
	{
		return Layer(TEXT("Slash"), TEXT("Slash"), Color, Duration, FVector(Size * .86, Size * .86, Size), FVector(Size)).Turn(0., 0., Roll).Fade(0.f, Duration * .3f);
	}
	/** 시뮬레이션한 불과 연기의 폭발. From과 To는 지름(m)이다. */
	FVfx Blast(const FLinearColor& Color, double From, double To, float Duration) const
	{
		return Layer(TEXT("Blast"), TEXT("Blast"), Color, Duration * 1.7f, FVector(From * .2 + To * .24), FVector(To * .42)).Fade(0.f, Duration * .5f).Impact(true);
	}
};

bool FVfxKit::Build()
{
	UTexture2D* Noise = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Effects/Textures/noise.noise"));
	UTexture2D* Fissure = ImportParticle(TEXT("cracks"));
	UTexture2D* FluidBlast = ImportParticle(TEXT("fluid_blast"));
	UTexture2D* FluidSmoke = ImportParticle(TEXT("fluid_smoke"));
	if (!Noise || !Fissure || !FluidBlast || !FluidSmoke)
	{
		return false;
	}
	bool bGood = true;
	const auto Keep = [&](const TCHAR* Key, UMaterial* Material)
	{
		Surfaces.Add(Key, Material);
		bGood &= Material != nullptr;
	};

	// 땅 ----------------------------------------------------------------------------------------------------------------------------------
	for (const TCHAR* Class : { TEXT("knight"), TEXT("archer"), TEXT("mage") })
	{
		UTexture2D* Drawing = ImportParticle(*FString::Printf(TEXT("seal_%s"), Class));
		// 세 고리가 따로 돌며 시계 방향으로 그어진다. 문양의 뒤를 어둡게 눌러 밝은 풀밭에서도 선이 선다. 빛은 선과 그 둘레에만 둔다.
		// 판 전체에 옅은 빛을 깔면 납작한 색 원판으로 보여 문양이 뭉개진다.
		Keep(*FString::Printf(TEXT("Seal_%s"), Class), Drawing ? MakeStreakMaterial(*FString::Printf(TEXT("M_VfxSeal_%s"), Class), *Vivid(TEXT(
			"float2 p = UV*2.-1.; float r = length(p);\n"
			"float3 turn = float3(.55,-.9,1.5)*Phase;\n"
			"float3 c = cos(turn), n = sin(turn);\n"
			"float3 ink;\n"
			"ink.x = Texture2DSample(Noise,NoiseSampler,float2(c.x*p.x-n.x*p.y,n.x*p.x+c.x*p.y)*.5+.5).r;\n"
			"ink.y = Texture2DSample(Noise,NoiseSampler,float2(c.y*p.x-n.y*p.y,n.y*p.x+c.y*p.y)*.5+.5).g;\n"
			"ink.z = Texture2DSample(Noise,NoiseSampler,float2(c.z*p.x-n.z*p.y,n.z*p.x+c.z*p.y)*.5+.5).b;\n"
			"float around = frac(atan2(p.y,p.x)*.159155+.25);\n"
			"float3 drawn = smoothstep(around,around+.12,Phase*float3(4.6,6.,8.));\n"
			"ink = smoothstep(.045,.40,ink); float thread = dot(ink*drawn,1.);\n"
			"float pulse = exp2(-46.*pow(r-frac(Phase*2.2)*1.25,2.));\n"
			"float inside = 1.-smoothstep(.94,1.,r);\n"
			"float bleed = dot(Texture2DSampleLevel(Noise,NoiseSampler,UV,3.).rgb,.5);\n"
			"float3 light = Tint*(thread*(.95+1.5*pulse)+bleed*.10) + pow(min(thread,1.),3.)*.42*pulse;\n"
			"return Power*inside*float4(light,saturate(.5*thread+.46*(1.-smoothstep(.30,.98,r))));"), true), 0.f, false, BLEND_AlphaComposite, Drawing) : nullptr);
	}
	// 가운데에서 바깥으로 갈라지며 하얗게 달았다가 식는다.
	Keep(TEXT("Cracks"), MakeStreakMaterial(TEXT("M_VfxCracks"), *Vivid(TEXT(
		"float2 p = UV*2.-1.; float r = length(p);\n"
		"float3 ink = Texture2DSample(Noise,NoiseSampler,UV).rgb;\n"
		"float open = 1.-smoothstep(Phase*9.-.06,Phase*9.+.02,r);\n"
		"float heat = saturate(1.3-Phase*1.75-r*.45);\n"
		"float thread = ink.r*open;\n"
		"float core = smoothstep(.45,.95,ink.r)*open;\n"
		"float glow = exp2(-7.*r)*open*(.2+.8*ink.b)*exp2(-7.*Phase);\n"
		"float3 light = Tint*(thread*thread*heat*.75+core*heat*1.2+glow*.8)+float3(1.,.94,.8)*pow(core,3.)*heat*heat*3.4;\n"
		"float dark = (1.-smoothstep(.42,.82,Phase))*saturate(core*.9+(.30+.45*ink.b+.4*thread)*open*(1.-smoothstep(.25,.95,r)));\n"
		"return Power*(1.-smoothstep(.9,1.,r))*float4(light,dark);"), true), 0.f, false, BLEND_AlphaComposite, Fissure));
	// 앞선 고리와 뒤따르는 고리, 그 사이를 긁는 바퀴살.
	Keep(TEXT("Shock"), MakeStreakMaterial(TEXT("M_VfxShock"), *Vivid(TEXT(
		"float2 p = UV*2.-1.; float r = length(p), a = atan2(p.y,p.x)*.159155;\n"
		"float go = 1.-pow(1.-saturate(Phase*1.25),2.6);\n"
		"float n = Texture2DSample(Noise,NoiseSampler,float2(a*3.,r*.4-Phase*.6)).r;\n"
		"float m = Texture2DSample(Noise,NoiseSampler,float2(a*9.,r*.22-Phase*.4)).g;\n"
		"float d = r-go*.93+(n-.5)*.05, e = r-go*.66+(m-.5)*.09;\n"
		"float torn = .15+1.25*smoothstep(.34,.72,n*.6+m*.45);\n"
		"float ring = (exp2(-2600.*d*d)*1.5+exp2(-420.*d*d)*.38)*torn+exp2(-900.*e*e)*.22*m;\n"
		"float rays = smoothstep(.50,.86,m)*smoothstep(-.52,-.02,d)*(1.-smoothstep(-.02,.02,d))*1.15;\n"
		"float wash = saturate(1.+d*2.4)*(1.-smoothstep(-.02,.03,d))*.12*n;\n"
		"float die = pow(1.-Phase,1.7)*(1.-smoothstep(.93,1.,r));\n"
		"return Power*die*(Tint*(ring+rays+wash)+exp2(-3400.*d*d)*torn*1.1);"), false), 0.f, false, BLEND_AlphaComposite, Noise));
	// 남아서 이글거리다가 노이즈로 갉아먹히는 땅.
	Keep(TEXT("Scorch"), MakeStreakMaterial(TEXT("M_VfxScorch"), *Vivid(TEXT(
		"float2 p = UV*2.-1.; float r = length(p);\n"
		"float2 flow = Texture2DSample(Noise,NoiseSampler,UV*1.1+Phase*.12).rg-.5;\n"
		"float n = Texture2DSample(Noise,NoiseSampler,UV*2.3+flow*.22-Phase*float2(.05,.16)).b;\n"
		"float m = Texture2DSample(Noise,NoiseSampler,UV*4.7-flow*.3).r;\n"
		"float body = saturate(1.12-r-.35*Phase)*(1.-smoothstep(.8,1.,r+.16*(n-.5)));\n"
		"float eat = smoothstep(Phase*.95-.28,Phase*.95+.10,n*.62+m*.5);\n"
		"float vein = exp2(-1500.*pow(n-.5,2.))+.5*exp2(-1900.*pow(m-.52,2.));\n"
		"float cool = 1.-Phase*.72;\n"
		"float3 light = Tint*(vein*1.05+.02)*cool+float3(1.,.85,.6)*vein*vein*cool*cool*.8;\n"
		"return Power*body*eat*float4(light,.74*body);"), true), 0.f, false, BLEND_AlphaComposite, Noise));

	// 도형 --------------------------------------------------------------------------------------------------------------------------------
	// 머리가 먼저 지나가고 꼬리는 노이즈로 찢긴다. 바깥 날은 희고 안쪽은 색이 짙다.
	Keep(TEXT("Slash"), MakeStreakMaterial(TEXT("M_VfxSlash"), *Vivid(TEXT(
		"float u = UV.x, v = UV.y;\n"
		"float head = Phase*3.1;\n"
		"float n = Texture2DSample(Noise,NoiseSampler,float2(u*1.3-Phase*.5,v*.34)).r;\n"
		"float m = Texture2DSample(Noise,NoiseSampler,float2(u*.6-Phase*.8,v*3.4)).g;\n"
		"float show = 1.-smoothstep(head-.10,head,u);\n"
		"float torn = smoothstep(Phase*1.75-.75,Phase*1.75-.30,u*.55+.55*n+.22*v);\n"
		"float tip = exp2(-26.*pow(max(head-u,0.),2.))*show;\n"
		"float age = saturate((head-u)*.85), edge = exp2(-1000.*pow(v-.955,2.))*(1.-.6*age), bleed = exp2(-90.*pow(v-.90,2.))*(1.-.6*age);\n"
		"float body = pow(v,1.8)*(.05+1.25*smoothstep(.46,.80,m)*smoothstep(.20,.62,n))*(1.-.55*age);\n"
		"float wire = exp2(-700.*pow(v-.62-.12*(n-.5),2.))+.7*exp2(-900.*pow(v-.40+.16*(m-.5),2.));\n"
		"float close = smoothstep(0.,.10,u)*(1.-smoothstep(.90,1.,u));\n"
		"float3 light = Tint*(body*.52+wire*.34*(1.-.6*age)+bleed*.40+edge*.5)+float3(1.,.95,.86)*edge*(5.4+3.*tip)+Tint*tip*body*1.1;\n"
		"return Power*show*torn*close*float4(light,saturate(.85*body+.2*bleed));"), true), 0.f, false, BLEND_AlphaComposite, Noise));
	Keep(TEXT("Pillar"), MakeStreakMaterial(TEXT("M_VfxPillar"), *Vivid(TEXT(
		"float u = UV.x, v = UV.y;\n"
		"float n = Texture2DSample(Noise,NoiseSampler,float2(u*3.,v*.35-Phase*1.6)).r;\n"
		"float m = Texture2DSample(Noise,NoiseSampler,float2(u*7.,v*.16-Phase*2.3)).g;\n"
		"float rise = 1.-smoothstep(Phase*5.-.25,Phase*5.,v);\n"
		"float tall = pow(1.-v,1.7)*rise;\n"
		"float streak = smoothstep(.42,.86,m)*.95+smoothstep(.46,.8,n)*.5;\n"
		"float foot = exp2(-20.*v)*.5*smoothstep(.40,.80,m);\n"
		"float face = smoothstep(.04,.5,abs(dot(normalize(Parameters.TangentToWorld[2].xy),normalize(Parameters.CameraVector.xy))));\n"
		"float gone = 1.-smoothstep(.55,1.,Phase+.35*(n-.5));\n"
		"return Power*gone*face*(Tint*(tall*(.025+streak)+foot*rise)+tall*streak*streak*.7);"), false), 0.f, false, BLEND_AlphaComposite, Noise));
	// 시선과 비스듬한 가장자리와 벌집의 이음매가 빛나고 아래에서 위로 켜진다.
	Keep(TEXT("Dome"), MakeStreakMaterial(TEXT("M_VfxDome"), *Vivid(TEXT(
		"float3 N = normalize(Parameters.TangentToWorld[2]), V = Parameters.CameraVector;\n"
		"float rim = pow(1.-abs(dot(N,V)),2.6);\n"
		"float2 g = float2(UV.x*22.,UV.y*13.)*float2(1.,.8660254*1.3333);\n"
		"float2 step1 = float2(1.,1.7320508);\n"
		"float2 a = g-step1*floor(g/step1)-step1*.5, b = (g+step1*.5)-step1*floor((g+step1*.5)/step1)-step1*.5;\n"
		"float2 cell = dot(a,a) < dot(b,b) ? a : b;\n"
		"cell = abs(cell);\n"
		"float hex = max(cell.x,dot(cell,float2(.5,.8660254)));\n"
		"float seam = smoothstep(.40,.49,hex);\n"
		"float up = 1.-UV.y, lit = 1.-smoothstep(Phase*4.4-.18,Phase*4.4,up);\n"
		"float sweep = exp2(-90.*pow(up-frac(Phase*2.1)*1.3,2.));\n"
		"float n = Texture2DSample(Noise,NoiseSampler,UV*float2(5.,2.5)+Phase*.3).r;\n"
		"float flash = exp2(-9.*Phase)*.35;\n"
		"return Power*lit*(Tint*(rim*1.15+seam*(.16+.9*sweep+.45*rim)+flash*n+.03)+rim*rim*.6+seam*sweep*.8);"), false), 0.f, false, BLEND_AlphaComposite, Noise));
	// 얼음의 박자는 셰이더가 1.3초(204의 층 길이) 안에서 정한다: 0.07초에 솟고, 0.75초까지 멈췄다가, 덩어리로 깨져 날아간다.
	const TCHAR* IceMotion = TEXT("float T = Phase*1.3, b = max(T-.75,0.);\n"
		"float3 home = Parameters.PreSkinnedPosition, heart = Parameters.VertexColor.rgb*float3(120.,120.,60.)-float3(60.,60.,10.);\n"
		"float4 r = frac(sin(dot(heart,float3(12.98,78.23,37.72))*float4(1.,1.7,2.3,3.1))*437.58);\n"
		"float up = T < .07 ? 1.12*T/.07 : 1.+.12*exp(-32.*(T-.07))*cos(38.*(T-.07));\n"
		"float3 at = home; at.z -= (1.-up)*34.;\n"
		// 터지기 직전에 잘게 떤다.
		"at.xy += (b > 0. ? 0. : smoothstep(.62,.75,T))*.22*sin(T*190.+r.xy*6.2832);\n"
		"if (b <= 0.) return at-home;\n"
		"float3 axis = normalize(r.wxy-.5+.01), q = at-heart; float a = (1.-exp(-5.*b))*(2.+5.*r.w), c = cos(a), s = sin(a);\n"
		"q = q*c+cross(axis,q)*s+axis*dot(axis,q)*(1.-c);\n"
		"q *= 1.-smoothstep(.10+.2*r.x,.34+.2*r.x,b);\n"
		"float chip = Parameters.VertexColor.a; float2 away = normalize(heart.xy+(r.xy-.5)*lerp(14.,60.,chip)+.01)*(1.-exp(-9.*b))*(6.+14.*r.z)*(1.+.8*chip);\n"
		"return heart+q+float3(away,(45.+60.*r.y)*(1.+.5*chip)*b-150.*b*b)-home;");
	Keep(TEXT("Ice"), MakeStreakMaterial(TEXT("M_VfxIce"), TEXT(
		"float3 N = normalize(Parameters.TangentToWorld[2]), V = Parameters.CameraVector, L = float3(-.45,-.42,.79);\n"
		"float k = floor(UV.x), across = UV.x-k, tone = frac(k*.618), T = Phase*1.3;\n"
		// 노이즈는 선형값이라 가운데가 0.2다. 제곱근을 취해 0.45로 옮긴다.
		"float n = sqrt(Texture2DSample(Noise,NoiseSampler,float2(across*.22+tone*3.,UV.y*.7)).r), m = sqrt(Texture2DSample(Noise,NoiseSampler,float2(across*.5+tone,UV.y*1.7)).g);\n"
		"float g = sqrt(Texture2DSample(Noise,NoiseSampler,float2(across*1.3+tone*2.,UV.y*5.3)).b);\n"
		"N = normalize(N+float3(n-.45,m-.45,n-m)*1.1+float3(g-.44,.44-g,0.)*.7);\n"
		"float lit = saturate(dot(N,L)*.6+.4), rim = pow(1.-saturate(abs(dot(N,V))),3.), shine = pow(saturate(dot(reflect(-V,N),L)),30.);\n"
		// 속은 옅은 청록이고 가운데가 기포로 뿌옇다. 밑동, 위를 본 면, 닳은 모서리에는 결이 거친 흰 서리가 앉고 흰 금이 가로지른다.
		"float burst = smoothstep(.62,.75,T), side = min(across,1.-across), grain = smoothstep(.36,.58,g), worn = exp2(-160.*side*side)*grain;\n"
		"float frost = saturate(smoothstep(.55,.10,UV.y+(n-.45)*.8+(g-.44)*.7)+.8*smoothstep(.45,.95,N.z+(m-.45)*.9)*(.4+.6*grain)+.85*worn)*(1.-.45*burst);\n"
		"float milk = smoothstep(.05,.45,side+(n-.45)*.6)*smoothstep(.30,.60,m*.6+g*.4);\n"
		"float flaw = exp2(-2600.*pow(n-.47,2.))+.7*exp2(-2200.*pow(m-.45,2.))*grain;\n"
		"float3 body = lerp(float3(.018,.085,.13),float3(.17,.50,.70),saturate(.95*lit*lit+.12*tone));\n"
		"body = lerp(body,float3(.50,.70,.78)*(.35+.75*lit),.55*milk)+flaw*float3(.26,.34,.38);\n"
		"body = lerp(body,float3(.84,1.06,1.22)*(.24+1.15*lit*lit),frost*.9);\n"
		"return body+rim*float3(.20,.36,.44)+shine*(.4+.6*grain)*float3(2.6,2.8,2.9)+burst*float3(.12,.16,.18);"),
		0.f, false, BLEND_Opaque, Noise, IceMotion));
	// 땅에 번지는 흰 서리. 바깥으로 뻗은 결을 따라 순식간에 퍼지고 천천히 녹는다.
	Keep(TEXT("Frost"), MakeStreakMaterial(TEXT("M_VfxFrost"), TEXT(
		"float2 p = UV*2.-1.; float r = length(p), a = atan2(p.y,p.x)*.1592;\n"
		"float n = sqrt(Texture2DSample(Noise,NoiseSampler,UV*1.7).r), m = sqrt(Texture2DSample(Noise,NoiseSampler,UV*5.3+.37).g);\n"
		"float needle = sqrt(Texture2DSampleLevel(Noise,NoiseSampler,float2(a*5.,r*.45),0.).b);\n"
		"float front = 1.05*(1.-exp(-34.*Phase)), edge = 1.-smoothstep(front-.34,front,r+(needle-.45)*.8);\n"
		"float g = sqrt(Texture2DSample(Noise,NoiseSampler,UV*13.+.61).b), rime = edge*smoothstep(.12,.90,.36+1.4*(needle-.42)+1.2*(m-.42)+1.9*(g-.44)+.12*(1.-r))*smoothstep(Phase*1.1-.45,Phase*1.1-.15,n*.6+m*.4);\n"
		"return Power*float4(float3(.46,.66,.80)*(.45+.9*m)*rime,.62*rime);"), 0.f, false, BLEND_AlphaComposite, Noise));

	// 띠 묶음 -----------------------------------------------------------------------------------------------------------------------------
	const TCHAR* Spark = TEXT("half x = s*2.-1., d = saturate(1.-v*v)*saturate(1.-x*x);\n"
		"half hot = pow(d,5.);\n"
		"return Power*(Tint*d*d*1.25+hot*(Tint*.8+1.1));");
	// 기체 시뮬레이션의 플립북(art/effects/source/fluid.py)에서 f번째 칸을 앞뒤 칸과 섞어 읽는다. 가닥마다 조금 기울이고 뒤집는다.
	const FString Frame = TEXT("float2 q = float2(v,1.-2.*s); float c_ = cos((r.y-.5)*1.5), n_ = sin((r.y-.5)*1.5);\n"
		"q = float2(c_*q.x-n_*q.y,n_*q.x+c_*q.y); q.x *= r.x < .5 ? -1. : 1.; q = clamp(q*.5+.5,.004,.996);\n"
		"float f0 = floor(f), f1 = min(f0+1.,63.);\n"
		"float3 S = lerp(Texture2DSample(Noise,NoiseSampler,(float2(fmod(f0,8.),floor(f0/8.))+q)/8.).rgb,"
		"Texture2DSample(Noise,NoiseSampler,(float2(fmod(f1,8.),floor(f1/8.))+q)/8.).rgb,frac(f));\n");
	// 그림은 칸의 일부만 채운다. 판을 f번째 칸의 그림(lo_–hi_)에 맞춰 줄여(Tight) 투명한 자리를 그리지 않는다. 기울임과 뒤집기도 판의 모서리에서 한다.
	const FString SmokeCell = TEXT("float2 lo_ = float2(.235-.0035*f,.345-.0055*f), hi_ = min(.996,float2(.70+.0075*f,.825+.0055*f));\n");
	const FString BlastCell = TEXT("float2 lo_ = max(.004,float2(.28-.0058*f,.35-.0078*f)), hi_ = min(float2(.996,.87),float2(.72+.0095*f,.78+.006*f));\n");
	const FString Tight = TEXT("float2 k_ = lerp(lo_,hi_,float2(corner.x,-corner.y)*.5+.5)*2.-1.; k_.x *= r.x < .5 ? -1. : 1.;\n"
		"float c_ = cos((r.y-.5)*1.5), n_ = sin((r.y-.5)*1.5); corner = float2(c_*k_.x+n_*k_.y,n_*k_.x-c_*k_.y);");
	// 정점에서 구하는 칸의 자리(q)와 앞뒤 칸의 왼쪽 위 모서리. 판 안에서 곧게 변하므로 픽셀마다 구한 것과 같다.
	const FString Snug = TEXT("float2 q = lerp(lo_,hi_,float2(v*.5+.5,1.-s)); float f0 = floor(f), f1 = min(f0+1.,63.);\n"
		"tile = float4(fmod(f0,8.),floor(f0/8.),fmod(f1,8.),floor(f1/8.))*.125;\n");
	const FString Cells = TEXT("float2 at = float2(Cell.xy)*.125;\n"
		"half3 S = lerp(Texture2DSample(Noise,NoiseSampler,float2(Seed.xy)+at).rgb,Texture2DSample(Noise,NoiseSampler,float2(Seed.zw)+at).rgb,Cell.z);\n");
	// 불덩이 몇 개가 겹쳐 부풀고, 하얗게 달았다가 색을 거쳐 그을린 연기로 식는다.
	Keep(TEXT("Blast"), MakeSwarm(TEXT("M_VfxBlast"), false, TEXT(
		"float a = r.x*6.2832, y = 1.-pow(1.-t,2.5);\n"
		"p = float3(cos(a)*(.4+r.y),sin(a)*(.4+r.y),(r.z-.4)*1.2)*(id < 1. ? 0. : 66.)*(.4+.6*y); p.z += 34.+70.*t;"),
		*(TEXT("w = (id < 6. ? 1. : 0.)*(id < 1. ? 185. : 92.+70.*r.w)*(.78+.34*t); h = w; float f = 1.+50.*saturate(t*1.12-r.z*.12);\n") + BlastCell + Tight), *(Cells + TEXT(
		"half y = Cell.w, fire = saturate(S.r*(1.45-y*2.3))*(.35+.9*S.g), core = smoothstep(.50,1.05,fire);\n"
		"half die = 1.-smoothstep(.55,1.,y);\n"
		"half3 light = Tint*(fire*fire*1.25+.02*S.g*S.b*saturate(1.-2.5*y))+half3(1.,.80,.48)*core*core*6.+half3(.085,.074,.072)*S.g*S.g*S.b;\n"
		"return Power*die*half4(light,saturate(S.b*.92));")), BLEND_AlphaComposite, FluidBlast, 60.f,
		*(TEXT("float y = saturate(t*1.12-r.z*.12), f = 1.+y*50.;\n") + BlastCell + Snug + TEXT("cell = float4(q,frac(f),y);"))));
	// 떠오르며 흔들리고 깜박이는 불씨. 큰 기술이 지나간 자리에 남는다.
	Keep(TEXT("Ember"), MakeSwarm(TEXT("M_VfxEmber"), false, TEXT(
		"float y = saturate((t-r.z*.35)*1.55)-e*.012, a = r.x*6.2832, d = (30.+150.*r.y)*(.6+.5*y);\n"
		"p = float3(cos(a)*d+16.*sin(y*7.+r.w*20.),sin(a)*d+16.*cos(y*6.+r.z*20.),-90.+(70.+260.*r.w)*pow(max(y,0.),.8));"),
		TEXT("float y = saturate((t-r.z*.35)*1.55); w = (1.1+2.3*r.y*r.y)*smoothstep(0.,.08,y)*(1.-y)*(.55+.45*sin(t*60.+r.x*40.)); h = w;"), Spark));
	const TCHAR* Glint = TEXT("half x = s*2.-1., d = saturate(1.-length(half2(x,v)));\n"
		"half cross4 = exp2(-26.*abs(x))*(1.-abs(v))+exp2(-26.*abs(v))*(1.-abs(x));\n"
		"return Power*(Tint*(d*d*.9+cross4*d*2.2)+pow(d,6.)*2.6+cross4*d*d*1.1);");
	// 사방으로 튀는 불티. 저항으로 느려지고 떨어진다. 셋 중 둘은 짧은 부스러기로 흩어져 가시처럼 고르게 뻗지 않는다.
	Keep(TEXT("Burst"), MakeSwarm(TEXT("M_VfxBurst"), false, TEXT(
		"float chip = step(.34,frac(r.w*7.3)), a = r.x*6.2832, z = r.y*.95-.12, c = sqrt(1.-z*z), y = max(t-e*lerp(.03+.13*r.z*r.z,.012+.02*r.z,chip),0.);\n"
		"float g = (1.-exp2(-lerp(6.5,3.4,chip)*y))*(60.+lerp(340.*r.z*r.z,210.*r.z,chip));\n"
		"a += chip*(r.w-.5)*1.6*y; p = float3(cos(a)*c,sin(a)*c,z)*g; p.z -= lerp(170.,330.,chip)*y*y;"),
		TEXT("float chip = step(.34,frac(r.w*7.3)); w = lerp(1.2+4.2*r.w*r.w,1.+2.4*r.y,chip)*(1.-t*t)*(chip > 0. ? .65+.5*sin(t*40.+r.x*30.) : 1.); h = w;"), Spark));
	// 앞(+X)으로 좁게 뿜는 불티.
	Keep(TEXT("Spray"), MakeSwarm(TEXT("M_VfxSpray"), false, TEXT(
		"float a = r.x*6.2832, c = .10+.42*r.y, y = max(t-e*(.05+.07*r.w),0.);\n"
		"float g = (1.-exp2(-4.5*y))*(120.+420.*r.z);\n"
		"p = normalize(float3(1.,cos(a)*c,sin(a)*c))*g; p.z -= 90.*y*y;"),
		TEXT("w = (1.4+3.*r.w)*(1.-t*t); h = w;"), Spark));
	// 몸 둘레에서 감겨 올라가는 빛 알갱이.
	Keep(TEXT("Rise"), MakeSwarm(TEXT("M_VfxRise"), false, TEXT(
		"float y = saturate((t-r.z*.5)*2.)-e*.03, a = r.x*6.2832+y*(1.2+2.4*r.y), d = (30.+120.*r.w)*(1.-.4*y);\n"
		"p = float3(cos(a)*d,sin(a)*d,-94.+(110.+230.*r.y)*y);"),
		TEXT("float y = saturate((t-r.z*.5)*2.); w = (3.+8.*r.w*r.w)*sin(3.1416*y); h = w*1.5;"), Glint));
	// 둘레에서 가운데로 빨려 드는 빛.
	Keep(TEXT("Gather"), MakeSwarm(TEXT("M_VfxGather"), false, TEXT(
		"float y = saturate(frac(t*1.9+r.z)-e*.10), left = pow(1.-y,1.5), a = r.x*6.2832+y*3., z = r.y*2.-1., c = sqrt(1.-z*z);\n"
		"p = float3(cos(a)*c,sin(a)*c,z*.8)*(90.+150.*r.w)*left;"),
		TEXT("float y = frac(t*1.9+r.z); w = (1.6+3.*r.y)*smoothstep(0.,.25,y)*(1.-smoothstep(.93,1.,y)); h = w;"), Spark));
	// 흔들리며 솟는 불꽃 덩이.
	Keep(TEXT("Flame"), MakeSwarm(TEXT("M_VfxFlame"), false, TEXT(
		"float y = saturate((t-r.z*.55)*2.2), a = r.x*6.2832+.7*sin(y*4.+r.w*6.), d = (24.+92.*r.y)*(1.-.45*y);\n"
		"p = float3(cos(a)*d,sin(a)*d,-92.+(110.+190.*r.w)*pow(y,1.3)-e*14.);"),
		TEXT("float y = saturate((t-r.z*.55)*2.2); w = (id < 44. ? 1. : 0.)*(26.+30.*r.w)*smoothstep(0.,.12,y)*(1.-y*.45)*step(y,.999); h = w*1.25;"), *(TEXT(
		"float y = saturate((t-r.z*.55)*2.2), f = 1.+y*22.;\n") + Frame + TEXT(
		"float fire = saturate(S.r*1.3*(1.15-y)), core = smoothstep(.5,1.,fire);\n"
		"return Power*float4(Tint*fire*fire*1.1+float3(1.,.78,.42)*core*core*3.,S.b*(1.-y)*.55);")), BLEND_AlphaComposite, FluidBlast, 30.f));
	// 땅을 따라 밀려나는 먼지와 연기.
	Keep(TEXT("Dust"), MakeSwarm(TEXT("M_VfxDust"), false, TEXT(
		"float y = 1.-pow(1.-t,2.8), a = (id+r.x*.8)*.3491, d = 24.+(80.+80.*r.y)*y;\n"
		"p = float3(cos(a)*d,sin(a)*d,-84.+(16.+50.*r.z)*y);"),
		*(TEXT("w = (id < 18. ? 1. : 0.)*(36.+34.*r.w)*(.55+.75*t); h = w; float f = 15.+t*46.;\n") + SmokeCell + Tight), *(Cells + TEXT(
		"half a = S.b*S.b*Cell.w;\n"
		"return Power*half4(Tint*a*(.10+1.05*S.g),a);")), BLEND_AlphaComposite, FluidSmoke, 60.f,
		*(TEXT("float f = 15.+t*46.;\n") + SmokeCell + Snug + TEXT("cell = float4(q,frac(f),(1.-smoothstep(.2,1.,t))*(.55+.3*r.w)*smoothstep(0.,.05,t));"))));
	// 휘돌며 날리는 잎과 깃털.
	Keep(TEXT("Leaf"), MakeSwarm(TEXT("M_VfxLeaf"), false, TEXT(
		"float y = 1.-pow(1.-t,2.), a = r.x*6.2832+(1.6+1.8*r.w)*y-e*.10, d = 25.+(70.+180.*r.y)*y;\n"
		"p = float3(cos(a)*d,sin(a)*d,-60.+(40.+190.*r.z)*y-70.*t*t+12.*sin(t*9.+r.w*20.)-e*7.*(r.y-.5));"),
		TEXT("float turn = .25+.75*abs(cos(t*8.+r.z*20.)); w = (id < 90. ? 1. : 0.)*(4.2+5.*r.w)*turn*(1.-t*t*t); h = (9.+9.*r.w);"), TEXT(
		"float x = s*2.-1., half_ = (1.-x*x)*(1.-.35*x);\n"
		"float in_ = smoothstep(0.,.18,half_-abs(v)), rib = exp2(-60.*v*v)*in_;\n"
		// 한쪽 날은 그늘지고, 잎맥과 가장자리만 빛난다. 다섯에 하나는 빛을 받아 반짝인다.
		"float side = v > 0. ? 1. : .30, rim = in_*(1.-smoothstep(.10,.42,half_-abs(v)));\n"
		"float barb = .72+.28*sin(x*34.-abs(v)*16.), wink = step(.8,r.z)*pow(abs(cos(t*8.+r.z*20.)),6.);\n"
		"return Power*float4(Tint*in_*(side*barb*(.13+.16*r.x)+rim*.22+.9*wink)+rib*(Tint*.30+.12),in_*.9);"), BLEND_AlphaComposite));
	// 포물선으로 튀는 돌과 얼음 조각.
	Keep(TEXT("Shard"), MakeSwarm(TEXT("M_VfxShard"), false, TEXT(
		"float a = r.x*6.2832, y = max(t-e*.012,0.), d = 20.+(60.+190.*r.y)*y;\n"
		"p = float3(cos(a)*d,sin(a)*d,-94.+(260.+420.*r.z)*y-(420.+300.*r.z)*y*y);"),
		TEXT("w = (id < 72. ? 1. : 0.)*(3.+7.*r.w*r.w)*(1.-smoothstep(.8,1.,t)); h = w*1.25;"), TEXT(
		"float x = s*2.-1., k = abs(v)*(1.+.6*r.x)+abs(x)*(1.-.3*r.x);\n"
		"float in_ = 1.-smoothstep(.86,.98,k);\n"
		"float face = v+x*.6*(r.y-.5) > 0. ? 1. : .35;\n"
		"float rim = smoothstep(.55,.9,k)*in_;\n"
		"return Power*in_*float4(Tint*(.10*face+.75*rim*(1.-t)),.95);"), BLEND_AlphaComposite));
	// 가운데에서 사방으로 갈라지는 번개.
	const TCHAR* Bolt = TEXT("float beat = floor(t*13.), on = step(.42,frac(sin(id*7.13+beat*3.71)*413.7));\n"
		"float thread = exp2(-60.*v*v), glow = exp2(-5.*v*v)*(1.-v*v), ends_ = smoothstep(0.,.06,s)*(1.-smoothstep(.75,1.,s));\n"
		"return Power*on*ends_*(Tint*(glow*.7+thread*1.2)+thread*2.8);");
	Keep(TEXT("Lightning"), MakeSwarm(TEXT("M_VfxLightning"), true, TEXT(
		"float beat = floor(t*13.), k = floor(e*15.+.5);\n"
		"float2 j = frac(sin(float2(k*17.3+id*3.1+beat*5.7,k*29.1+id*7.7+beat*11.3))*417.31)-.5;\n"
		"float a = r.x*6.2832+beat*.9, z = r.y*.9-.1;\n"
		"float3 d = float3(cos(a),sin(a),z);\n"
		"p = d*e*(120.+110.*r.z)+(float3(-d.y,d.x,0.)*j.x+float3(0.,0.,1.)*j.y)*62.*smoothstep(0.,.2,e);"),
		TEXT("w = 7.*(1.-s*.7);"), Bolt));
	// 하늘에서 내리꽂히는 번개 다섯 줄기.
	Keep(TEXT("Thunder"), MakeSwarm(TEXT("M_VfxThunder"), true, TEXT(
		"float beat = floor(t*13.), k = floor(e*15.+.5);\n"
		"float2 j = frac(sin(float2(k*17.3+id*3.1+beat*5.7,k*29.1+id*7.7+beat*11.3))*417.31)-.5;\n"
		"p = float3(j*78.*smoothstep(0.,.25,e)+(r.xy-.5)*90.*e,-94.+e*620.);"),
		TEXT("w = (id < 5. ? 1. : 0.)*(id < 1. ? 22. : 11.);"), Bolt));
	const TCHAR* Ribbon = TEXT("half soft = 1.-v*v, thread = exp2(-22.*v*v), taper = sin(3.1416*s);\n"
		"return Power*taper*(Tint*(soft*soft*.55+thread*1.1)+thread*taper*.75);");
	// 몸을 감고 오르는 빛의 띠.
	Keep(TEXT("Helix"), MakeSwarm(TEXT("M_VfxHelix"), true, TEXT(
		"float y = t*1.6-e*.55-r.z*.25, a = r.x*6.2832+y*6.5, d = (62.+46.*r.y)*(1.-.35*saturate(y));\n"
		"p = float3(cos(a)*d,sin(a)*d,-94.+300.*y);"),
		TEXT("float y = t*1.6-s*.55-r.z*.25; w = (id < 12. ? 1. : 0.)*(3.+5.*r.w)*smoothstep(0.,.08,y)*(1.-smoothstep(.75,1.,y));"), Ribbon));
	// 바닥 가까이를 크게 도는 바람.
	Keep(TEXT("Vortex"), MakeSwarm(TEXT("M_VfxVortex"), true, TEXT(
		"float a = r.x*6.2832-t*(7.+3.*r.w)+e*(1.2+1.1*r.y), d = (70.+130.*r.y)*(.75+.3*t);\n"
		"p = float3(cos(a)*d,sin(a)*d,-82.+120.*r.z*r.z+12.*sin(a*2.));"),
		TEXT("w = (3.+9.*r.w)*sin(3.1416*saturate(t*1.1));"), Ribbon));
	// 땅을 뚫고 나와 가운데로 말리는 덩굴. 가시와 잎이 돋는다.
	Keep(TEXT("Vine"), MakeSwarm(TEXT("M_VfxVine"), true, TEXT(
		"float y = saturate(e)*(1.-pow(1.-saturate(t*3.2-r.z*.35),3.)), a = r.x*6.2832+y*(2.4+1.6*r.w), d = 78.*pow(1.-y,1.6)+34.+12.*sin(y*9.+r.y*6.);\n"
		"p = float3(cos(a)*d,sin(a)*d,-97.+(170.+130.*r.y)*y);"),
		TEXT("w = (id < 11. ? 1. : 0.)*(9.*(1.-s*.72)+4.*pow(abs(sin(s*21.+r.x*9.)),6.))*smoothstep(0.,.08,t);"), TEXT(
		"float edge = 1.-smoothstep(.55,.95,abs(v)), round_ = sqrt(saturate(1.-v*v));\n"
		"float flow = exp2(-70.*pow(frac(s*1.6-t*2.6+r.y)-.5,2.));\n"
		"float vein = exp2(-110.*v*v);\n"
		"float knot = .55+.45*sin(s*46.+v*2.5+r.x*20.), top = saturate(.45-.75*v)*round_;\n"
		"float3 bark = lerp(float3(.012,.036,.010),float3(.23,.38,.09),top)*(.55+.6*knot);\n"
		"return Power*edge*float4(bark+Tint*(vein*(.02+.75*flow)+.03*pow(saturate(1.-round_),2.)),.97);"), BLEND_AlphaComposite));
	// 앞(+X)으로 뻗는 광선 다발.
	Keep(TEXT("Beam"), MakeSwarm(TEXT("M_VfxBeam"), true, TEXT(
		"float y = t*1.5-r.z*.3-e*.42, a = r.x*6.2832+y*5., d = (id < 3. ? 0. : 8.+36.*r.y);\n"
		"p = float3(820.*y,cos(a)*d,sin(a)*d);"),
		TEXT("float y = t*1.5-r.z*.3-s*.42; w = (id < 3. ? 17. : 3.+4.*r.w)*smoothstep(0.,.04,y)*(1.-smoothstep(.8,1.,y));"), Ribbon));
	// 날아가는 것의 머리와 뒤로 꼬이는 꼬리. 진행도는 날아온 거리(m)다.
	Keep(TEXT("Comet"), MakeSwarm(TEXT("M_VfxComet"), true, TEXT(
		"float reach = min(t*85.,330.), a = r.x*6.2832-t*2.6+e*7., d = (id < 2. ? 0. : (4.+20.*r.y)*sin(3.1416*min(e*.75+.12,1.)));\n"
		"p = float3(20.-e*reach*(id < 2. ? .72 : .5+.5*r.z),cos(a)*d,sin(a)*d);"),
		TEXT("w = id < 1. ? 25.*pow(1.-s,1.6)+1. : id < 2. ? 11.*(1.-s) : (id < 15. ? 1. : 0.)*(2.+3.5*r.w)*(1.-s*.8);"), TEXT(
		"float soft = (1.-v*v), thread = exp2(-12.*v*v), tip = smoothstep(0.,.06,s), fade = pow(1.-s,1.4);\n"
		"return Power*tip*fade*(Tint*(soft*soft*.65+thread*.8)+thread*fade*(id < 2. ? 2.6 : .9));")));
	// 운석을 뒤따르는 불의 꼬리. 떨어져 온 쪽(−X, +Z)으로 늘어난다.
	Keep(TEXT("Tail"), MakeSwarm(TEXT("M_VfxTail"), false, TEXT(
		"float y = frac(r.z+t*2.4), a = r.x*6.2832+y*2.5, d = (14.+40.*r.y)*(1.-.35*y);\n"
		"p = normalize(float3(-.36,0.,1.))*(y*(190.+230.*r.w)-22.)+float3(cos(a)*d,sin(a)*d,0.);"),
		TEXT("float y = frac(r.z+t*2.4); w = (id < 56. ? 1. : 0.)*(30.+30.*r.w)*smoothstep(0.,.10,y)*(1.-.55*y); h = w*1.35;"), *(TEXT(
		"float y = frac(r.z+t*2.4), f = 2.+y*34.;\n") + Frame + TEXT(
		"float fire = saturate(S.r*(1.35-y*1.1)), core = smoothstep(.55,1.05,fire), die = 1.-smoothstep(.6,1.,y);\n"
		"return Power*die*float4(Tint*fire*fire*1.5+float3(1.,.74,.36)*core*core*5.+float3(.05,.04,.038)*S.g*S.b,S.b*.62);")), BLEND_AlphaComposite, FluidBlast));
	// 등 뒤에서 펼쳐지는 빛의 날개. 가닥 하나가 깃 하나다. 보는 쪽에서 늘 좌우로 펼쳐지게 화면의 축으로 자리를 잡는다.
	Keep(TEXT("Wing"), MakeSwarm(TEXT("M_VfxWing"), true, TEXT(
		"float k = floor(id*.5)/9., side = id-2.*floor(id*.5) < .5 ? -1. : 1.;\n"
		"float open = 1.-pow(1.-saturate(t*3.4-k*.25),3.), beat = .10*sin(t*9.)*open;\n"
		"float a = lerp(-1.1,lerp(1.0,-.42,k)+beat,open), len = lerp(225.,100.,k)*(.35+.65*open);\n"
		"float3 o = ResolvedView.ViewRight*side*(14.+cos(a)*len*e)+ResolvedView.ViewUp*(38.+sin(a)*len*e-36.*e*e*(1.-k*.4))+ResolvedView.ViewForward*(45.+4.*k);\n"
		"float3 X = TransformLocalVectorToWorld(Parameters,float3(1.,0.,0.)), Y = TransformLocalVectorToWorld(Parameters,float3(0.,1.,0.)), Z = TransformLocalVectorToWorld(Parameters,float3(0.,0.,1.));\n"
		"p = float3(dot(o,X)/dot(X,X),dot(o,Y)/dot(Y,Y),dot(o,Z)/dot(Z,Z));"),
		TEXT("float k = floor(id*.5)/9.; w = (id < 20. ? 1. : 0.)*(15.-4.*k)*pow(sin(3.1416*min(s*.86+.10,1.)),.6);"), TEXT(
		"float rib = exp2(-90.*v*v), in_ = 1.-smoothstep(.72,1.,abs(v));\n"
		"float barb = .6+.4*sin(s*85.-abs(v)*17.), flow = exp2(-40.*pow(s-frac(t*1.7)*1.4,2.));\n"
		"float tip = smoothstep(.45,1.,s);\n"
		"return Power*in_*(Tint*(.20+.38*barb*(.4+tip)+1.1*flow+rib*.8)+rib*.9+flow*.5);")));
	const TCHAR* Burst = TEXT(
		"half2 q = half2(s*2.-1.,v); half c = cos(id*.785), n = sin(id*.785);\n"
		"q = half2(c*q.x-n*q.y,n*q.x+c*q.y)*(id < 1. ? 1. : 1.7);\n"
		"half d = saturate(1.-length(q));\n"
		"half rays = exp2(-95.*abs(q.x))*pow(saturate(1.-abs(q.y)),3.)+exp2(-95.*abs(q.y))*pow(saturate(1.-abs(q.x)),3.);\n"
		"return Power*(Tint*(pow(d,7.)*.42+rays*1.5)+(pow(d,13.)*8.+rays*rays*3.));");
	// 크기에 비례해 카메라 쪽으로 당긴다. 제자리에 두면 아래쪽이 땅에 수평으로 잘린다.
	const TCHAR* Near = TEXT(
		"float3 f = ResolvedView.ViewForward;\n"
		"p = -55.*float3(dot(f,normalize(TransformLocalVectorToWorld(Parameters,float3(1.,0.,0.)))),"
		"dot(f,normalize(TransformLocalVectorToWorld(Parameters,float3(0.,1.,0.)))),dot(f,normalize(TransformLocalVectorToWorld(Parameters,float3(0.,0.,1.)))));");
	Keep(TEXT("Flare"), MakeSwarm(TEXT("M_VfxFlare"), false, Near, TEXT("w = 100.; h = 100.;"), Burst));
	// 맞는 순간의 섬광. 가운데가 뾰족한 별로 하얗게 탔다가 오므라들고, 십자 빛줄기와 비스듬한 색 줄기가 남는다. 둥글면 전구처럼 보인다.
	Keep(TEXT("Flash"), MakeSwarm(TEXT("M_VfxFlash"), false, Near, TEXT("w = 100.; h = 100.;"), TEXT(
		"half2 q = half2(s*2.-1.,v); if (id > .5) q = half2(q.x-q.y,q.x+q.y)*1.2;\n"
		"q = abs(q); half d = length(q), main_ = id > .5 ? 0. : 1.;\n"
		"half2 tip = saturate(1.-q), thin = saturate(1.-q.yx/(.055*tip*tip+.0005));\n"
		"half rays = dot(thin*thin,tip), wide = lerp(.30,.05,t);\n"
		"half star = pow(pow(q.x+.0001,.62)+pow(q.y+.0001,.62),1.613);\n"
		"half core = 1.-smoothstep(wide*.35,wide,star*(id > .5 ? 1.7 : 1.));\n"
		"return Power*(Tint*(main_*pow(saturate(1.-d),7.)*.8+rays*1.5)+core*12.+main_*rays*rays*5.);")));
	// 둔기에 맞는 순간. 하얗게 눌린 자리에서 길이가 제각각인 뾰족한 파편이 튀고 끊긴 충격이 밀려 나간다.
	// 안쪽을 채우면 주황 공이, 닫힌 고리를 두르면 바퀴가 맞는 캐릭터를 덮는다.
	Keep(TEXT("Smash"), MakeSwarm(TEXT("M_VfxSmash"), false, Near, TEXT("w = id < .5 ? 100. : 0.; h = w;"), TEXT(
		"float2 q = float2(s*2.-1.,v); float d = length(q), a = atan2(q.y,q.x)*.159155+.5, go = 1.-pow(1.-t,3.);\n"
		"float c = floor(a*19.), u = abs(frac(a*19.)*2.-1.); float2 k = frac(sin(float2(c*12.99+r.x*78.,c*7.31+r.y*50.))*437.5);\n"
		"float len = (.34+.62*k.x*k.x)*go+.02, reach = 1.-d/len, hole = .58*t*len;\n"
		"float shard = step(.22,k.y)*smoothstep(0.,.22,reach-u)*smoothstep(hole,hole+.10,d);\n"
		"float2 e2 = frac(sin(float2(floor(a*7.),fmod(floor(a*7.)+1.,7.))*7.31+r.y*50.)*91.7); float jag = lerp(e2.x,e2.y,smoothstep(0.,1.,frac(a*7.)));\n"
		"float rim = go*(.52+.22*jag), arc = exp2(-(d < rim ? 420. : 2400.)*pow(d-rim,2.))*smoothstep(.76,.95,jag);\n"
		"float core = (1.-smoothstep(.08,.24,d*(.62+.9*jag)+.30*t))*pow(1.-t,2.);\n"
		"return Power*pow(1.-t,1.2)*(Tint*(shard*1.5+arc*.55+core)+shard*saturate(reach)*4.5+arc*arc*.5+core*8.);")));
	// 마법에 맞는 순간. 작은 빛덩이가 풀리며 초승달 셋이 휘감겨 나가고 그 안쪽을 끊긴 글자 띠가 따른다.
	// 가운데를 채우면 맞는 캐릭터가 가려지고, 테두리를 둥글게 닫으면 비눗방울로 보인다.
	Keep(TEXT("Swirl"), MakeSwarm(TEXT("M_VfxSwirl"), false, Near, TEXT("w = id < .5 ? 100. : 0.; h = w;"), TEXT(
		"float2 q = float2(s*2.-1.,v); float d = length(q), a = atan2(q.y,q.x)*.159155;\n"
		"float R = .22+.66*(1.-pow(1.-t,2.6)), u = frac(a*3.+r.x-t*.6), x = d-R*(.70+.32*u), on = smoothstep(.05,.80,u)*(1.-smoothstep(.88,1.,u));\n"
		"float rim = exp2(-lerp(9000.,900.,u*u)*x*x)*on, band = exp2(-3200.*pow(d-R*(.54+.32*u),2.))*on;\n"
		"float glyph = band*smoothstep(.30,.42,frac(a*22.+t*.8))*step(.35,frac(sin(floor(a*22.+t*.8)*5.17)*61.3));\n"
		"float arm = pow(.5+.5*cos(6.2832*(a*4.+d*1.9-t*1.3)),22.)*(x < 0. ? exp2(-12.*x*x) : 0.)*smoothstep(.05,.3,d);\n"
		"float glow = exp2(-44.*d*d)*pow(1.-t,2.), core = exp2(-140.*d*d)*pow(1.-t,3.);\n"
		"return Power*(1.-t)*(Tint*(rim*1.1+glyph*1.2+arm*.55+glow*.6)+rim*rim*.9+glyph*glyph*.5+core*8.);")));
	// 맵에 늘 놓여 있는 불과 빛(MmoMapCommandlets의 AddAmbient). 진행도 대신 시계로 되풀이하고, 진행도 칸은 물체마다 어긋나는 시차로 쓴다.
	const auto Loop = [](const TCHAR* Rate) { return FString::Printf(TEXT("float y = frac(ResolvedView.GameTime*(%s)+r.z+t);\n"), Rate); };
	const FString Hearth = Loop(TEXT(".55+.35*r.w")), Cinder = Loop(TEXT(".16+.12*r.w")), Mist = Loop(TEXT(".035+.02*r.w")), Drift = Loop(TEXT(".26+.22*r.w")), Smoke = Loop(TEXT(".10+.03*r.w"));
	Keep(TEXT("Hearth"), MakeSwarm(TEXT("M_VfxHearth"), false, *(Hearth + TEXT(
		"float a = r.x*6.2832+.8*sin(y*4.+r.w*6.), d = (5.+26.*r.y)*(1.-.75*y);\n"
		"p = float3(cos(a)*d+7.*y*sin(ResolvedView.GameTime*2.1+t*9.),sin(a)*d,(95.+75.*r.w)*pow(y,1.15)-e*12.);")),
		*(Hearth + TEXT("w = (id < 24. ? 1. : 0.)*(50.+30.*r.w)*smoothstep(0.,.10,y)*(1.-.58*y); h = w*1.6;")), *(Hearth + TEXT("float f = 2.+y*21.;\n") + Frame + TEXT(
		"float fire = saturate(S.r*1.75*(1.12-y)), core = smoothstep(.45,1.,fire);\n"
		"return Power*float4(Tint*fire*1.9+float3(1.,.74,.36)*core*core*3.6,S.b*(1.-y)*.45);")), BLEND_AlphaComposite, FluidBlast, 14.f));
	Keep(TEXT("Cinder"), MakeSwarm(TEXT("M_VfxCinder"), false, *(Cinder + TEXT(
		"y = max(y-e*.012,0.); float a = r.x*6.2832+y*1.3, d = (8.+66.*r.y)*(.35+y);\n"
		"p = float3(cos(a)*d+13.*sin(y*9.+r.w*20.),sin(a)*d+13.*cos(y*8.+r.z*20.),20.+(150.+260.*r.w)*pow(y,.85));")),
		*(Cinder + TEXT("w = (id < 46. ? 1. : 0.)*(2.6+3.6*r.y*r.y)*smoothstep(0.,.06,y)*(1.-y)*(.6+.4*sin(ResolvedView.GameTime*9.+r.x*40.)); h = w;")), Spark));
	// 전리품에서 오르는 반짝임과 발치의 빛. 진행도 칸의 정수부가 1이면 고급 이상이라 가는 빛기둥을 세운다. 세기 칸에는 개체의 페이드(사라진 정도)가 들어온다.
	Keep(TEXT("Loot"), MakeSwarm(TEXT("M_VfxLoot"), false, *(Drift + TEXT(
		"float a = r.x*6.2832, d = 5.+24.*r.y;\n"
		"p = id < 1. ? float3(0.,0.,118.) : id < 2. ? float3(0.,0.,9.) : float3(cos(a)*d,sin(a)*d,4.+(34.+58.*r.w)*y);")),
		*(Drift + TEXT("w = id < 1. ? 11.*step(1.,t) : id < 2. ? 44. : (id < 13. ? 1. : 0.)*(3.2+3.*r.y)*sin(3.1416*y); h = id < 1. ? 118.*step(1.,t) : id < 2. ? 26. : w;")), TEXT(
		"float x = s*2.-1.;\n"
		"if (id < 1.) {\n"
		"    float fade = pow(1.-s,1.5)*smoothstep(0.,.07,s), beat = .82+.18*sin(ResolvedView.GameTime*2.3+t*20.);\n"
		"    return (1.-Power)*float4((Tint*(exp2(-9.*v*v)*(1.-v*v)*.55+exp2(-90.*v*v)*1.5)+exp2(-160.*v*v)*fade*1.3)*fade*beat,0.);\n"
		"}\n"
		"float d = saturate(1.-length(float2(x,v)));\n"
		"if (id < 2.) { return (1.-Power)*float4(Tint*d*d*.5,0.); }\n"
		"float cross4 = exp2(-26.*abs(x))*(1.-abs(v))+exp2(-26.*abs(v))*(1.-abs(x));\n"
		"return (1.-Power)*float4(Tint*(d*d*.8+cross4*d*2.)+pow(d,6.)*2.2,0.);"), BLEND_AlphaComposite));
	Keep(TEXT("Mist"), MakeSwarm(TEXT("M_VfxMist"), false, *(Mist + TEXT(
		"float a = r.x*6.2832, d = 40.+190.*sqrt(r.y);\n"
		"p = float3(cos(a)*d+(y-.5)*170.,sin(a)*d+(y-.5)*80.,16.+18.*r.w);")),
		*(Mist + TEXT("w = (id < 9. ? 1. : 0.)*(190.+90.*r.w); h = w*.62; float f = 14.+36.*y;\n") + SmokeCell + Tight), *(Cells + TEXT(
		"half a = S.b*Cell.w;\n"
		"return Power*half4(Tint*a*(.35+.9*S.g),a);")), BLEND_AlphaComposite, FluidSmoke, 90.f,
		*(Mist + TEXT("float f = 14.+36.*y;\n") + SmokeCell + Snug + TEXT("cell = float4(q,frac(f),sin(3.1416*y)*(.45+.35*r.w));"))));
	// 굴뚝에서 오르며 바람에 눕는 연기.
	Keep(TEXT("Smoke"), MakeSwarm(TEXT("M_VfxSmoke"), false, *(Smoke + TEXT(
		"p = float3(150.*y*y+14.*sin(y*9.+r.x*6.)*y,60.*y*y+12.*cos(y*7.+r.y*6.)*y,330.*pow(y,.86));")),
		*(Smoke + TEXT("w = (id < 12. ? 1. : 0.)*(26.+120.*y)*(.8+.4*r.w); h = w; float f = 4.+46.*y;\n") + SmokeCell + Tight), *(Cells + TEXT(
		"half a = S.b*Cell.w;\n"
		"return Power*half4(Tint*a*(.35+.9*S.g),a);")), BLEND_AlphaComposite, FluidSmoke, 30.f,
		*(Smoke + TEXT("float f = 4.+46.*y;\n") + SmokeCell + Snug + TEXT("cell = float4(q,frac(f),smoothstep(0.,.10,y)*(1.-y)*(1.-y)*.85);"))));
	// 나뭇잎과 창 사이로 비껴드는 빛줄기. 해(create_content.py의 Sun: 피치 -35, 요 69)가 있는 쪽으로 곧게 뻗는다.
	// 해가 카메라 뒤에 있어 길이가 화면에서 0.4배로 줄어 보인다. 폭이 넓으면 줄기가 아니라 땅에 번진 얼룩이 되므로 가늘게 여러 가닥을 둔다.
	Keep(TEXT("Shaft"), MakeSwarm(TEXT("M_VfxShaft"), false, TEXT(
		"p = float3((r.x-.5)*560.,(r.y-.5)*380.,0.)+float3(-.294,-.765,.574)*(e*(1100.+500.*r.w)-40.);"),
		TEXT("w = (id < 18. ? 1. : 0.)*(12.+38.*r.z*r.z); h = 0.;"), TEXT(
		"float soft = pow(1.-abs(v),1.6), breath = .55+.45*sin(ResolvedView.GameTime*(.21+.17*r.w)+r.x*30.);\n"
				"return Power*float4(Tint*soft*breath*smoothstep(0.,.5,s)*(1.-smoothstep(.42,1.,s))*.8,0.);"), BLEND_AlphaComposite, nullptr, 90.f));
	// 자기 몸에서 터지는 섬광은 캐릭터를 가리지 않게 제자리에 둔다.
	Keep(TEXT("Halo"), MakeSwarm(TEXT("M_VfxHalo"), false, TEXT("p = 0.;"), TEXT("w = 100.; h = 100.;"), Burst));
	if (!bGood)
	{
		return false;
	}
	UMaterialInterface& Base = *Surfaces[TEXT("Burst")];
	Shapes.Add(TEXT("Plane"), LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane")));
	Shapes.Add(TEXT("Sphere"), LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")));
	Shapes.Add(TEXT("Dots"), BuildSwarm(TEXT("/Game/Effects/SM_VfxDots"), 110, 1, Base));
	Shapes.Add(TEXT("Flares"), BuildFlares(Base));
	// 플립북 64칸에서 비지 않은 자리를 모두 덮는 다각형이다. 그림이나 칸의 자리(SmokeCell, BlastCell)를 바꾸면 art/effects/source/cut.py로 다시 구한다.
	Shapes.Add(TEXT("Smoke"), BuildPuffs(TEXT("/Game/Effects/SM_VfxSmoke"), { {32.f,16.f}, {32.f,32.f}, {20.f,32.f}, {13.f,27.f}, {5.f,25.f}, {2.f,22.f},
		{2.f,15.f}, {0.f,11.f}, {6.f,1.f}, {13.f,0.f}, {15.f,1.f}, {22.f,0.f}, {28.f,1.f}, {32.f,13.f} }, *Surfaces[TEXT("Dust")]));
	Shapes.Add(TEXT("Blast"), BuildPuffs(TEXT("/Game/Effects/SM_VfxBlast"), { {32.f,17.f}, {32.f,31.f}, {19.f,29.f}, {16.f,32.f}, {10.f,30.f}, {4.f,26.f},
		{0.f,22.f}, {0.f,10.f}, {4.f,5.f}, {9.f,0.f}, {12.f,0.f}, {19.f,1.f}, {29.f,3.f}, {29.f,11.f} }, *Surfaces[TEXT("Blast")]));
	Shapes.Add(TEXT("Strands"), BuildSwarm(TEXT("/Game/Effects/SM_VfxStrands"), 24, SwarmStrandSegments, Base));
	Shapes.Add(TEXT("Slash"), BuildSlash(*Surfaces[TEXT("Slash")]));
	Shapes.Add(TEXT("Tube"), BuildTube(*Surfaces[TEXT("Pillar")]));
	Shapes.Add(TEXT("Crystals"), BuildCrystals(*Surfaces[TEXT("Ice")]));
	for (const auto& Shape : Shapes)
	{
		bGood &= Shape.Value != nullptr;
	}
	return bGood;
}
