// 세 직업의 기본 공격과 스킬 18개의 연출. MmoCreateEffectAssetsCommandlet.cpp의 머티리얼 생성 함수와 메시 빌더를 공유한다.
//
// 재료는 셋이다. 땅의 판(쓸리는 결, 균열, 타는 땅), 도형(참격, 기둥, 돔, 폭발, 얼음), 카메라를 보는 띠 묶음(불티, 번개, 나선…).
// 결은 모두 art/effects/streaks.png 한 장에서 읽는다. 곧은 선과 매끈한 고리를 수식으로 그리면 벡터 그림처럼 평평해진다.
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
 * 눈, 모래, 물, 흰 돌이 깔린 맵은 자동 노출이 마을의 3분의 1까지 내려간다. bRegain이면 내려간 만큼 되돌린다. 빛만 되돌리면 흰 땅 위에서 희게 날아가므로 뒤를 더 가려 색을 남긴다.
 */
FString Vivid(const TCHAR* Code, bool bFloat4, bool bRegain = true)
{
	FString Out(Code);
	const int32 At = Out.Find(TEXT("return "), ESearchCase::CaseSensitive, ESearchDir::FromEnd);
	check(At != INDEX_NONE && Out.EndsWith(TEXT(";")));
	const FString Value = Out.Mid(At + 7).LeftChop(1);
	return Out.Left(At) + (bFloat4 ? TEXT("half4 lit_ = ") + Value + TEXT(";\n") : TEXT("half4 lit_ = half4(") + Value + TEXT(",0.);\n")) + TEXT(
		"half white_ = min(lit_.r,min(lit_.g,lit_.b)); lit_.rgb -= white_;\n"
		"half peak_ = max(lit_.r,max(lit_.g,lit_.b)), heat_ = 1.3*peak_+1.9*white_;\n"
		"half3 hue_ = pow(lit_.rgb/max(peak_,.0001),lerp(1.7,.74,smoothstep(.5,10.,heat_)));\n"
		"half dim_ = ") + (bRegain ? ExposureRegain : TEXT("1.")) + TEXT(";\n"
		"lit_.a = max(lit_.a,(.4+.2*dim_)*(1.-exp(-.35*heat_*dim_)));\n"
		"half glow_ = heat_*lerp(.22,1.,smoothstep(0.,5.5,heat_));\n"
		"lit_.rgb = hue_*10.*(1.-exp(-glow_/9.))+16.*smoothstep(9.5,15.,heat_);\n"
		"lit_.rgb *= sqrt(dim_);\n"
		"return lit_;");
}

/** 재질 코드의 마지막 return을 이름 붙은 값으로 바꾸고, tex(자리)와 texl(자리, 밉)을 결 텍스처 읽기로 푼다. */
FString Finish(const TCHAR* Code, const TCHAR* Type, const FString& Tail)
{
	FString Out(Code);
	const int32 At = Out.Find(TEXT("return "), ESearchCase::CaseSensitive, ESearchDir::FromEnd);
	check(At != INDEX_NONE && Out.EndsWith(TEXT(";")));
	Out = Out.Left(At) + Type + TEXT(" lit_ = ") + Type + TEXT("(") + Out.Mid(At + 7).LeftChop(1) + TEXT(");\n") + Tail;
	Out.ReplaceInline(TEXT("texl("), TEXT("Texture2DSampleLevel(Noise,NoiseSampler,"), ESearchCase::CaseSensitive);
	Out.ReplaceInline(TEXT("tex("), TEXT("Texture2DSample(Noise,NoiseSampler,"), ESearchCase::CaseSensitive);
	return Out;
}

/**
 * 스스로 빛나는 겹이 맵의 노출과 상관없이 같은 밝기로 찍히게 하는 배율(셰이더). 설원에서는 같은 빛이 초원의 11분의 1로 찍혀 번쩍임이 사라졌다.
 * ExposureRegain의 제곱근(최대 1.6배)으로는 모자란다. 흙, 피, 연기처럼 빛나지 않는 겹은 그대로 ExposureRegain을 쓴다.
 */
constexpr const TCHAR* LightRegain = TEXT("clamp(1./max(ResolvedView.PreExposure,.05),1.,10.)");

/**
 * 세기 하나(heat_)로 색을 정한다. 약하면 짙은 그늘색, 세지면 제 색, 가장 센 곳은 가늘고 흰 심이다. 한 색을 고르게 칠하면 물감처럼 평평해진다.
 * 그늘색은 초록을 눌러 옆 색으로 돌리고 탁하게 한다(금빛 → 진홍, 하늘빛 → 남색, 비취 → 짙은 청록). 이펙트마다 둘째 색이 생긴다.
 * 눈밭처럼 노출이 내려간 밝은 맵에서는 짙은 그늘색이 진흙처럼 더러워 보이므로 제 색을 조금 섞는다. 흰색을 많이 섞으면 창백해진다.
 * 밝은 만큼 뒤를 가려 밝은 풀밭에서도 색을 지키고, 자동 노출이 내려간 맵에서는 내려간 만큼 되돌린다(LightRegain).
 */
const FString HeatRamp = FString(TEXT("half dim_ = ")) + ExposureRegain + TEXT(";\n"
	"half snow_ = saturate((dim_-1.)*.9); veil_ *= 1.-.75*snow_;\n"
	"half3 hue_ = pow(max(Tint,0.)/max(max(Tint.r,max(Tint.g,Tint.b)),.0001),1.3);\n"
	"half3 deep_ = hue_*hue_*half3(.62,.24,.66); deep_ = lerp(deep_,dot(deep_,.3333),.38);\n"
	"deep_ = lerp(deep_,lerp(hue_,1.,.2),snow_*.4);\n"
	"half3 tone_ = lerp(deep_,hue_,smoothstep(.06,.42,heat_)); tone_ = max(tone_,.03*smoothstep(.40,.90,heat_));\n"
	// 금빛과 불빛은 빨강과 초록만 넘치면 샛노란 물감이 된다. 달아오를수록 파랑이 초록을 따라오게 해 주황에서 살구빛, 흰색으로 넘어간다.
	// 성스러운 옅은 금빛(pale_)은 그만큼 낮추면 분홍이 되므로 덜 낮춘다.
	"half pale_ = smoothstep(.42,.60,hue_.g), fire_ = 1.-smoothstep(.22,.28,hue_.g);\n" // 불빛(fire_)은 파랑을 금빛만큼 올리면 분홍으로 뜬다. 주황에서 바로 희어진다.
	"tone_.b = max(tone_.b,tone_.g*(.64-.22*pale_-.28*fire_)*smoothstep(.22,.65,heat_)*saturate((tone_.r-tone_.g)*4.));\n"
	// 눈밭의 차가운 색 보정은 식는 불을 분홍으로 민다(파랑/초록이 풀밭 0.68, 눈밭 0.93). 밝은 맵에서만 식는 쪽의 파랑을 낮추고, 샛노래지지 않게 초록도 조금 낮춘다.
	// 식어 가는 금빛은 초록을 먼저 낮춰 주황으로 가라앉힌다. 초록이 남으면 줄마다 레몬색 테가 돈다.
	"tone_.g *= lerp(1.,.80+.10*pale_+.14*fire_,(1.-smoothstep(.50,1.,heat_))*saturate((hue_.r-hue_.g)*4.)*saturate((hue_.g-hue_.b)*8.));\n"
	"half warm_ = snow_*saturate((tone_.r-tone_.b)*1.4)*(1.-smoothstep(.55,1.05,heat_)); tone_.gb *= half2(1.-.16*warm_,1.-.42*warm_);\n"
	// 흰 심은 제 색 그대로 화면이 그릴 수 있는 밝기의 수백 배로 올린다. 희게 빼는 일은 톤 커브가 하고, 둘레로 번지는 블룸은 제 색을 지킨다.
	// 심에 흰색을 섞거나 밝기를 수십에서 묶으면 블룸이 희끄무레하고 흐리다. 0.12는 한 채널만 넘쳐 샛노랗게 잘리는 것을 막는 바닥이다.
	// 붉은빛과 보랏빛은 같은 값이라도 휘도가 청록의 3분의 1이라 덜 번진다. 휘도로 나눠 어느 색이든 고르게 번쩍이게 한다.
	// 결의 골은 어둡게 두고 센 획만 여섯제곱으로 치솟게 한다. 번지는 빛은 센 획에서만 나와, 쨍하게 번쩍이면서도 형체 그림의 붓 결이 남는다. 중간 세기를 고르게 올리면 결까지 넘쳐 흰 윤곽만 남고, 고르게 낮추면 번쩍임이 죽는다.
	// 화면으로 옮기는 필름 곡선은 채널마다 따로 눌러, 밝을수록 약한 두 채널이 따라 올라와 진홍이 연어색, 보라가 연보라가 된다. 밝아지는 만큼 색을 미리 진하게 해서
	// 심만 희고 둘레로 번지는 빛은 맑은 제 색으로 남긴다. 흰색을 6%만 섞어도 번짐이 파스텔색이 된다. 금빛과 불빛만 파랑을 받쳐 레몬색으로 잘리지 않게 한다.
	"half gold_ = saturate((hue_.g-.12)*8.)*saturate((hue_.r-hue_.g)*8.);\n"
	"tone_ = lerp(tone_,pow(tone_,1.7),smoothstep(.35,1.,heat_)*(1.-gold_));\n"
	// 금빛은 제곱하면 초록이 먼저 꺼져 붉게 번지고, 거기에 파랑을 많이 받치면 살구색이 된다. 초록을 지켜 금빛으로 번지게 한다. 옅은 금빛일수록 더 지킨다.
	// 불빛(fire_)도 지키지 않으면 심의 초록이 절반 아래로 꺼져, 주황이 아니라 분홍빛 붉은 번짐이 된다.
	"half3 pure_ = max(pow(tone_,2.),.010+.035*smoothstep(.72,1.05,heat_)); pure_.g = max(pure_.g,tone_.g*(.42+.48*pale_+.40*fire_)*gold_); pure_.b = max(pure_.b,pure_.g*(.44-.22*fire_-.12*pale_)*gold_);\n"
	"half h2_ = heat_*heat_, glow_ = heat_*(1.9+5.9*h2_)*(1.+1.4*snow_), core_ = min(300.*h2_*h2_*h2_*(1.+1.4*snow_),640.)*clamp(.5/dot(hue_,half3(.21,.72,.07)),.6,1.8);\n"
	"return half4((tone_*glow_+pure_*core_)*") + LightRegain + TEXT(",max(veil_,(.4+.2*dim_)*(1.-exp(-1.1*(glow_+core_)*dim_))));");

/** 세기와 가림(뒤를 어둡게 덮는 비율)을 돌려주는 코드에. 층의 색이 셀수록 세기도 커진다(6이 기준). */
FString Tone(const TCHAR* Code)
{
	return Finish(Code, TEXT("half2"), TEXT("half heat_ = lit_.x*max(Tint.r,max(Tint.g,Tint.b))*.1667, veil_ = lit_.y;\n") + HeatRamp);
}

/** 그을음처럼 검어야 하는 것(Tone과 Hot의 결과에). 밝은 맵에서도 가림을 줄이지 않는다. */
FString Sooty(FString Code)
{
	verify(Code.ReplaceInline(TEXT("1.-.75*snow_"), TEXT("1.-.12*snow_"), ESearchCase::CaseSensitive) == 1);
	return Code;
}

/**
 * 날이 끈 결. Head가 u(호를 따라), v(안쪽 0, 날 1), age(머리에서 멀어진 정도), show(보이는 곳), late(풀린 정도), fresh(마지막까지 남는 쪽), flow(흐름)를
 * 정한다. 바깥 날만 가늘고 희며 안쪽은 올과 어두운 자락이라 평평한 초승달로 보이지 않는다.
 */
FString Blade(const TCHAR* Head)
{
	return Tone(*(FString(Head) + TEXT(
		"float3 a = tex(float2(u*.85-flow*.5,v*.62+.13)), b = tex(float2(u*.34-flow*.9,v*.36+.61));\n"
		"float eat = smoothstep(late*1.35-.35,late*1.35,.50*b.g+.30*a.b+.45*fresh);\n"
		"float edge = exp2(-lerp(5200.,1900.,b.g)*pow(v-.960,2.))*saturate(.5+1.3*a.b), lip = exp2(-260.*pow(v-.945,2.));\n"
		// 붓 자국마다 번지는 길이가 다르다. 안쪽 끝이 고르면 띠로 보인다.
		"float smear = smoothstep(.98-(.16+.95*b.g)*(1.-.35*age),1.02,v), dry = saturate(a.r*.62+b.g*b.g*.75+a.b*a.b*.35);\n"
		// 머리가 지나간 곳은 바로 식어 유리처럼 비치고, 바깥 날의 가는 선만 오래 남는다. 안쪽까지 밝게 두면 크림색 띠로 멈춰 보인다.
		// 칼이 지나간 면은 제 색의 짙은 빛으로 차고 바깥 날만 희다. 면이 비면 가는 선 하나로만 보인다.
		"float sheet = smoothstep(.02,.85,v)*(.30+.70*b.g)*(.55+.45*a.r)*exp2(-(1.9*age+3.*late))*.42;\n"
		"float heat = sheet+edge*(1.85-.85*age)*(1.-late*late)+lip*.30*exp2(-3.*age)+smear*dry*(.30+.95*v*v)*exp2(-(4.6*age+5.*late))+exp2(-60.*age)*v*v*.60;\n"
		// 빛이 먼저 풀리고, 지나간 자리는 검은 연기로 식어 조금 더 남는다.
		"float soot = smoothstep(late*1.10-.30,late*1.10+.06,.60*b.g+.25*a.r+.45*fresh+.10);\n"
		"return Power*show*float2(heat*eat*(1.-.45*late),saturate(smear*(.30+.70*b.g)*lerp(.50*eat,.52*soot,smoothstep(0.,.35,late))));")));
}

/** 색을 곱한 빛을 돌려주는 코드에. */
FString Hot(const TCHAR* Code, bool bFloat4)
{
	return Finish(Code, bFloat4 ? TEXT("half4") : TEXT("half3"), FString(TEXT("half heat_ = max(lit_.r,max(lit_.g,lit_.b))*.11, veil_ = ")) + (bFloat4 ? TEXT("lit_.a") : TEXT("0.")) + TEXT(";\n") + HeatRamp);
}

/** 가산으로 적은 띠 묶음의 색을 다듬는 방법. 맵에 놓인 불씨와 공기는 예전 색(Vivid)을 지킨다. */
enum class ESwarmColor { Hot, Vivid, VividFlat };

/**
 * 띠 묶음의 머티리얼. Path는 e(가닥을 따르는 자리 0–1)와 t(진행도)로 p(cm)를, Size는 w(반폭)와 h(양 끝을 늘이는 길이)를 정한다.
 * Size는 판의 모서리 corner(−1–1)도 바꿀 수 있다. 둘 다 r(가닥마다의 난수 넷)과 id를 쓴다. Pixel은 s(0–1), v(−1–1), r, id로 색을 돌려준다.
 * Cell이 있으면 플립북이다. 판마다 한 번이면 되는 계산을 정점에서 하고, Pixel은 r 대신 Seed(앞뒤 칸의 자리)와 Cell(칸 안의 자리, 섞는 비율, 세기)을 쓴다.
 */
UMaterial* MakeSwarm(const TCHAR* Name, bool bStrand, const TCHAR* Path, const TCHAR* Size, const TCHAR* Pixel,
	EBlendMode Blend = BLEND_Additive, UTexture2D* Noise = nullptr, float SoftEdge = 0.f, const TCHAR* Cell = nullptr, ESwarmColor Coloring = ESwarmColor::Hot)
{
	const FString Motion = TEXT("float id = floor(UV.x*.5+.01), s = saturate(UV.x-2.*id), t = Phase;\n") + SwarmRandom +
		(bStrand ? TEXT("float ends[3] = { s-.0625, s, s+.0625 };\n") : TEXT("float ends[3] = { 0., s, 1. };\n")) +
		TEXT("float3 q[3]; float w = 0., h = 0.; float2 corner = float2(UV.y,s)*2.-1.;\n"
			// 경로는 제 블록에 둔다. 경로가 k라는 이름을 다시 쓰면 q[k]가 엉뚱한 칸에 써진다.
			"for (int k = 0; k < 3; ++k) {\nfloat e = ends[k]; float3 p = 0;\n{\n") + Path + TEXT("\n}\nq[k] = p; }\n{\n") + Size + TEXT(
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
		? MakeStreakMaterial(Name, Coloring == ESwarmColor::Hot ? *Hot(*Shade, false) : *Vivid(*Shade, false, Coloring == ESwarmColor::Vivid), 0.f, BLEND_AlphaComposite, Noise, *Motion, true)
		: MakeStreakMaterial(Name, *Shade, 0.f, Blend, Noise, *Motion, true, SoftEdge, Cell);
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
		const float Thick = .42f * FMath::Pow(FMath::Sin(PI * FMath::Clamp(U, .004f, .996f)), .7f);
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
		constexpr float Root = 11.f;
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

/**
 * 땅에 꽂히는 대검(cm). 날 끝이 원점이고 +Z로 손잡이가 선다. 넓은 면이 +Y를 본다. 면의 법선은 셰이더가 화면에서 구한다.
 * U는 가운데 0에서 날의 가장자리 1까지, V는 날 끝 0에서 날밑 1까지이고 날밑과 손잡이는 1보다 크다. 타들어 가는 자리가 매끄럽게 날을 고르게 나눈다.
 */
UStaticMesh* BuildGreatsword(UMaterialInterface& Material)
{
	TArray<FVector3f> Points;
	TArray<FVector2f> UVs;
	TArray<int32> Triangles;
	const auto Loft = [&](const TArray<TArray<FVector3f>>& Rings, const TArray<TArray<FVector2f>>& Coords)
	{
		for (int32 L = 0; L + 1 < Rings.Num(); ++L)
		{
			const int32 Sides = Rings[L].Num();
			for (int32 K = 0; K < Sides; ++K)
			{
				const int32 Next = (K + 1) % Sides, N = Points.Num();
				Points.Append({ Rings[L][K], Rings[L][Next], Rings[L + 1][K], Rings[L + 1][Next] });
				UVs.Append({ Coords[L][K], Coords[L][Next], Coords[L + 1][K], Coords[L + 1][Next] });
				Triangles.Append({ N, N + 1, N + 2, N + 1, N + 3, N + 2 });
			}
		}
	};
	// 날. 높이, 반 너비, 반 두께. 가운데에 홈이 파이고 양쪽이 비스듬히 깎인다.
	constexpr float Hilt = 240.f;
	const FVector3f Outline[] = { {0.f, .1f, .1f}, {20.f, 8.f, 2.4f}, {44.f, 13.f, 3.8f}, {72.f, 15.f, 4.4f}, {150.f, 16.f, 4.8f}, {214.f, 19.f, 5.4f}, {232.f, 20.f, 5.4f}, {Hilt, 11.f, 5.f} };
	const FVector2f Section[] = { {1.f, 0.f}, {.52f, 1.f}, {.15f, .5f}, {-.15f, .5f}, {-.52f, 1.f}, {-1.f, 0.f}, {-.52f, -1.f}, {-.15f, -.5f}, {.15f, -.5f}, {.52f, -1.f} };
	TArray<TArray<FVector3f>> Rings;
	TArray<TArray<FVector2f>> Coords;
	for (int32 I = 0; I + 1 < UE_ARRAY_COUNT(Outline); ++I)
	{
		const int32 Steps = FMath::Max(1, FMath::RoundToInt((Outline[I + 1].X - Outline[I].X) / 14.f)) + (I + 2 == UE_ARRAY_COUNT(Outline));
		for (int32 Step = 0; Step < Steps; ++Step)
		{
			const FVector3f At = FMath::Lerp(Outline[I], Outline[I + 1], Step / float(FMath::Max(1, I + 2 == UE_ARRAY_COUNT(Outline) ? Steps - 1 : Steps)));
			TArray<FVector3f>& Ring = Rings.AddDefaulted_GetRef();
			TArray<FVector2f>& Coord = Coords.AddDefaulted_GetRef();
			for (const FVector2f& Corner : Section)
			{
				Ring.Emplace(Corner.X * At.Y, Corner.Y * At.Z, At.X);
				Coord.Emplace(FMath::Abs(Corner.X), At.X / Hilt);
			}
		}
	}
	Loft(Rings, Coords);
	// 모난 대. 축을 따라 자리와 굵기(가로, 두께)를 준다.
	const auto Rod = [&](TConstArrayView<FVector3f> Spine, TConstArrayView<FVector2f> Girth, bool bAcross, float V)
	{
		TArray<TArray<FVector3f>> Bars;
		TArray<TArray<FVector2f>> Marks;
		for (int32 I = 0; I < Spine.Num(); ++I)
		{
			TArray<FVector3f>& Ring = Bars.AddDefaulted_GetRef();
			TArray<FVector2f>& Mark = Marks.AddDefaulted_GetRef();
			for (int32 K = 0; K < 6; ++K)
			{
				const float Turn = TWO_PI * K / 6.f, Wide = FMath::Cos(Turn) * Girth[I].X, Deep = FMath::Sin(Turn) * Girth[I].Y;
				Ring.Add(Spine[I] + (bAcross ? FVector3f(0.f, Deep, Wide) : FVector3f(Wide, Deep, 0.f)));
				Mark.Emplace(FMath::Abs(FMath::Cos(Turn)), V);
			}
		}
		Loft(Bars, Marks);
	};
	// 날 쪽으로 휜 날밑, 손잡이, 자루 끝.
	Rod({ {-60.f, 0.f, 228.f}, {-50.f, 0.f, 241.f}, {-22.f, 0.f, 246.f}, {0.f, 0.f, 244.f}, {22.f, 0.f, 246.f}, {50.f, 0.f, 241.f}, {60.f, 0.f, 228.f} },
		{ {.1f, .1f}, {4.f, 4.f}, {3.6f, 4.5f}, {8.f, 8.f}, {3.6f, 4.5f}, {4.f, 4.f}, {.1f, .1f} }, true, 1.2f);
	Rod({ {0.f, 0.f, 250.f}, {0.f, 0.f, 276.f}, {0.f, 0.f, 302.f} }, { {4.2f, 4.2f}, {4.8f, 4.8f}, {3.6f, 3.6f} }, false, 1.4f);
	Rod({ {0.f, 0.f, 300.f}, {0.f, 0.f, 309.f}, {0.f, 0.f, 320.f} }, { {3.f, 3.f}, {8.f, 7.f}, {.1f, .1f} }, false, 1.2f);
	return MmoMeshBuilder::Create(TEXT("/Game/Effects/SM_VfxGreatsword"), Points, UVs, Triangles, &Material, false);
}

/** 겹 하나를 이어 적는다. */
struct FVfx
{
	FMmoFxLayer Layer;

	FVfx& At(const FVector& From, const FVector& To) { Layer.From = From; Layer.To = To; return *this; }
	FVfx& At(const FVector& Place) { return At(Place, Place); }
	FVfx& Turn(double Pitch, double Yaw, double Roll) { Layer.Rotation = FRotator(Pitch, Yaw, Roll); return *this; }
	/** 폭(Y)을 길이의 Ratio배로 줄인다. */
	FVfx& Stretch(double Ratio) { Layer.StartScale.Y *= Ratio; Layer.EndScale.Y *= Ratio; return *this; }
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
	/** 휘두르는 칼을 따른다. +X가 칼이 지나가는 쪽, +Y가 날 끝이다(FMmoFxLayer::bSwing). */
	FVfx& Swing() { Layer.bSwing = true; return *this; }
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
	/** 스킬의 빛이 땅과 풀을 물들인다. 순간 번쩍이고 천천히 식는다. */
	FVfx Flood(const FLinearColor& Color, double Size, float Duration) const { return Ground(TEXT("Flood"), Color, Size * .86, Size, Duration).Fade(0.f, Duration * .3f); }
	/** 스킬의 이름이 되는 형체(art/effects/shapes.png). */
	FVfx Form(const TCHAR* Name, const FLinearColor& Color, double Size, float Duration) const
	{
		return Layer(TEXT("Cards"), Name, Color, Duration, FVector(Size), FVector(Size)).Fade(0.f, Duration * .15f);
	}
	/** 원점에서 터지는 점과 가닥. 나머지는 셰이더가 땅(원점에서 94 cm 아래)을 기준으로 놓는다. */
	static bool Bursts(const FString& Surface)
	{
		return Surface == TEXT("Burst") || Surface == TEXT("Spray") || Surface == TEXT("Gore") || Surface == TEXT("Lightning") || Surface == TEXT("Gather");
	}
	/** 땅에서 이는 것은 키워도 땅에서 시작하게 올린다. 크기는 높이에도 곱해지므로 그대로 두면 큰 스킬의 먼지와 돌이 땅속에 묻힌다. */
	static FVector Floor(const FString& Surface, double Size)
	{
		static const TSet<FString> Grounded = { TEXT("Dust"), TEXT("Billow"), TEXT("Shard"), TEXT("Ember"), TEXT("Leaf"), TEXT("Vortex"), TEXT("Gyre"), TEXT("Fountain"), TEXT("Willow"), TEXT("Pyre"), TEXT("Wisp") };
		return FVector(0., 0., Grounded.Contains(Surface) ? 94. * FMath::Max(Size - 1., 0.) : 0.);
	}
	/** 작은 점들. Size 1이면 셰이더에 적은 cm 그대로다. */
	FVfx Dots(const TCHAR* Surface, const FLinearColor& Color, double Size, float Duration) const
	{
		static const TSet<FString> Clouds = { TEXT("Dust"), TEXT("Rime"), TEXT("Miasma"), TEXT("Billow") };
		return Layer(Clouds.Contains(Surface) ? TEXT("Smoke") : TEXT("Dots"), Surface, Color, Duration, FVector(Size), FVector(Size)).Impact(Bursts(Surface)).At(Floor(Surface, Size));
	}
	/** 길게 휘는 가닥들. */
	FVfx Strands(const TCHAR* Surface, const FLinearColor& Color, double Size, float Duration) const
	{
		return Layer(TEXT("Strands"), Surface, Color, Duration, FVector(Size), FVector(Size)).Impact(Bursts(Surface)).At(Floor(Surface, Size));
	}
	/** 번쩍이는 별빛. */
	FVfx Flare(const FLinearColor& Color, double Size, float Duration) const
	{
		return Layer(TEXT("Flares"), TEXT("Flare"), Color, Duration, FVector(Size * .55), FVector(Size)).Fade(.02f, Duration * .7f).Impact(true);
	}
	/** 평타와 치명타가 맞는 순간의 섬광. 첫 프레임부터 가장 밝다. 칼은 Flash, 둔기는 Smash, 화살은 Flare, 마법은 Swirl이다. */
	FVfx Flash(const FLinearColor& Color, double Size, float Duration, const TCHAR* Surface = TEXT("Flash")) const
	{
		return Layer(TEXT("Flares"), Surface, Color, Duration, FVector(Size * .85), FVector(Size)).Fade(0.f, Duration * .5f);
	}
	/** 번쩍이는 심. 둘레의 빛은 블룸이 만든다. 심은 Size(m)의 10~35%다. */
	FVfx Glow(const FLinearColor& Color, double Size, float Duration) const
	{
		return Backdrop(Layer(TEXT("Flares"), TEXT("Glow"), Color, Duration, FVector(Size * .36), FVector(Size * .5))).Fade(0.f, Duration * .5f).Impact(true);
	}
	static FVfx Backdrop(FVfx Item) { Item.Layer.bBehind = true; return Item; }
	/** 화살이 나는 쪽으로 길게 눕는 빛. */
	FVfx Lance(const FLinearColor& Color, double Length, double Ratio, float Duration) const
	{
		return Glow(Color, Length * Ratio, Duration).Stretch(1. / Ratio).Turn(0., 90., 0.).Impact(false);
	}
	/** 칼이 지나간 길을 따라 길게 눕는 빛. */
	FVfx Streak(const FLinearColor& Color, double Length, double Ratio, float Duration) const
	{
		return Glow(Color, Length * Ratio, Duration).Stretch(1. / Ratio).Turn(0., 90., 0.).Swing();
	}
	/** 시전하는 동안 떨리는 심. */
	FVfx Swell(const FLinearColor& Color, double Size) const
	{
		return Backdrop(Layer(TEXT("Flares"), TEXT("Swell"), Color, .05f, FVector(Size * .3), FVector(Size * .5))).Fade(.08f, .12f).Hold();
	}
	/** 시전자의 몸에서 터지는 섬광. 캐릭터가 앞에 보인다. */
	FVfx Halo(const FLinearColor& Color, double Size, float Duration) const
	{
		return Layer(TEXT("Flares"), TEXT("Halo"), Color, Duration, FVector(Size * .55), FVector(Size)).Fade(.02f, Duration * .7f);
	}
	/** 칼이 벤 가는 흰 선. Roll은 화면에서의 기울기다. */
	FVfx Cut(const FLinearColor& Color, double Size, double Roll, float Duration) const
	{
		FVfx Out = Gash(Color, Size, Roll, Duration);
		Out.Layer.Material = Surfaces.FindChecked(TEXT("Cut"));
		return Out;
	}
	/** 화살과 창이 꿰뚫고 지나간 가는 흰 선. 길이는 Size × 2 m다. */
	FVfx Gash(const FLinearColor& Color, double Size, double Roll, float Duration) const
	{
		return Layer(TEXT("Dots"), TEXT("Gash"), Color, Duration, FVector(Size), FVector(Size)).Turn(0., 0., Roll).Fade(0.f, Duration * .4f).Impact(true);
	}
	/** 칼이 지나간 길 그대로 그어지는 선. 길이는 Size × 2 m다. */
	FVfx Stroke(const FLinearColor& Color, double Size, float Duration) const { return Gash(Color, Size, 0., Duration).Turn(0., 90., 0.).Swing(); }
	/** 맞은 자리에서 몸만 하게 터졌다가 곧 걷히는 더운 연기. */
	FVfx Puff(const FLinearColor& Color, double Size, float Duration) const { return Blast(Color, Size * .5, Size, Duration).At(FVector(0., 0., -14. * Size), FVector(0., 0., -40. * Size)).Fade(0.f, Duration * 1.4f); }
	/** 칼이 돈 면에 눕는 초승달. 가운데가 맞은 자리를 지나고 Radius(m)만큼 뒤가 중심이다. */
	FVfx Arc(const FLinearColor& Color, double Radius, float Duration) const { return Slash(Color, Radius * 2., 0., Duration).Turn(0., 90., 0.).At(FVector(0., -100. * Radius, 0.)).Swing().Impact(true); }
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
	// 땅에 남는 자국은 스킬마다 다른 그림이다(art/effects/source/ground_marks.py).
	UTexture2D* Rupture = ImportParticle(TEXT("rupture"));
	UTexture2D* Crater = ImportParticle(TEXT("crater"));
	UTexture2D* Roots = ImportParticle(TEXT("roots"));
	UTexture2D* Streaks = ImportParticle(TEXT("streaks"));
	UTexture2D* FluidBlast = ImportParticle(TEXT("fluid_blast"));
	UTexture2D* FluidSmoke = ImportParticle(TEXT("fluid_smoke"));
	UTexture2D* FluidInk = ImportParticle(TEXT("fluid_ink"));
	UTexture2D* Forms = ImportParticle(TEXT("shapes"));
	UTexture2D* Splash = ImportParticle(TEXT("splatter"));
	if (!Noise || !Rupture || !Crater || !Roots || !Streaks || !FluidBlast || !FluidSmoke || !FluidInk || !Forms || !Splash)
	{
		return false;
	}
	bool bGood = true;
	const auto Keep = [&](const TCHAR* Key, UMaterial* Material)
	{
		checkf(!Surfaces.Contains(Key), TEXT("Effect surface %s is defined twice"), Key);
		Surfaces.Add(Key, Material);
		bGood &= Material != nullptr;
	};

	// 땅 ----------------------------------------------------------------------------------------------------------------------------------
	// 풀잎(24~45 cm)이 땅에 누운 판을 덮는다. 화면의 자리는 그대로 두고 카메라 쪽으로 당겨 풀 위에 그린다.
	constexpr float OverGrass = 46.f;
	// 빛이 땅과 풀을 물들인다. 가운데에서 바깥으로 고르게 옅어지는 빛 위에, 땅을 기는 자락(fluid_ink의 두 칸)이 겹친다. 덮는 비율이 낮아 풀의 결이 비친다.
	Keep(TEXT("Flood"), MakeStreakMaterial(TEXT("M_VfxFlood"), *Tone(TEXT(
		"float2 p = UV*2.-1.; float r = length(p), grow = .82+.18*(1.-exp2(-9.*Phase)); p /= grow;\n"
		"float2 a = p*.5+.5, b = float2(-p.x*.61-p.y*.79,p.x*.79-p.y*.61)*.47+.5;\n"
		"float3 A = tex((clamp(a,.01,.99)+float2(6.,3.))*.125), B = tex((clamp(b,.01,.99)+float2(4.,5.))*.125);\n"
		"float rough = saturate(max(A.b*A.g,B.b*B.g)*1.1), thread = max(A.r,B.r)*.18, fall = pow(saturate(1.-r),1.25), rim = 1.-smoothstep(.72,1.,r);\n"
		"float flash = exp2(-11.*Phase), glow = pow(1.-Phase,1.7);\n"
		"return Power*float2(fall*(.05*flash+.03*glow)+rim*(rough*(.07*flash+.08*glow)+thread*(.16*flash+.07*glow)),fall*.10*glow+rim*rough*.20*glow);")), OverGrass, BLEND_AlphaComposite, FluidInk));
	// 시전하는 동안 둘레의 빛이 발밑으로 끌려 든다. 결이 안쪽으로 흐르고 가운데가 차츰 밝아진다. 그어 놓은 도형이 없다.
	Keep(TEXT("Draw"), MakeStreakMaterial(TEXT("M_VfxDraw"), *Tone(TEXT(
		"float2 p = UV*2.-1.; float r = length(p), a = atan2(p.y,p.x)*.159155+.5;\n"
		"float hair = texl(float2(r*.45+Phase*1.7,a*3.+r*.35),1.).r, rod = texl(float2(r*.26+Phase*.9+.3,a*2.+r*.25),1.).g, wisp = texl(float2(a,r*.6+Phase*.7),1.).b;\n"
		"float ring = smoothstep(.04,.30,r)*pow(saturate(1.-r),1.3);\n"
		"float heat = ring*(hair*1.0+rod*rod*.45)*(.45+.55*Phase)+exp2(-34.*r*r)*(.10+.35*Phase);\n"
		"return Power*float2(heat,ring*(.18+.45*wisp));")), OverGrass, BLEND_AlphaComposite, Streaks));
	// 휘어진 빛 가닥이 땅을 타고 발밑으로 모여든다. 가닥마다 밝기와 때가 다르고, 가닥 사이의 땅은 어두워져 빛이 도드라진다.
	Keep(TEXT("Vein"), MakeStreakMaterial(TEXT("M_VfxVein"), *Tone(TEXT(
		"float2 p = UV*2.-1.; float r = length(p); float3 A = tex(p*.31+Salt*.137), B = tex(p*.62+.4-Phase*.05);\n"
		// 가닥의 간격과 길이를 흩뜨리고 셋 중 하나는 비운다. 고르게 뻗으면 발밑의 마법진으로 보인다.
		"float a = atan2(p.y,p.x)*.159155+.5; a += .034*sin(a*18.85+Salt*2.1)+.021*sin(a*43.98+Salt*5.3)+(A.b-.5)*.34*r+(B.b-.5)*.12+r*.16; float k = a*22., line_ = floor(k), d = abs(frac(k)-.5)*r*.2417;\n"
		"float2 z = frac(sin(float2(line_,line_+7.)-22.*floor(line_/22.))*float2(437.58,291.31));\n"
		"float run = tex(float2(z.x*7.,r*.42+Phase*(1.1+.9*z.y))).g, pulse = run*run*(.35+1.1*z.x);\n"
		"float rim = smoothstep(1.,.62,r+(A.b-.5)*.5)*step(.34,z.x)*(1.-smoothstep(.38+.6*z.y,.52+.6*z.y,r)), show = rim*smoothstep(1.-Phase*7.,1.25-Phase*7.,r);\n"
		"float thread = exp2(-pow(d/(.0045+.006*pulse),2.)), glow = exp2(-pow(d/.034,2.));\n"
		"return Power*show*float2((thread*(.25+1.7*pulse)+glow*pulse*.55)*smoothstep(.02,.16,r)*(1.4-.7*r)+exp2(-60.*r*r)*.5*Phase,.20+.34*A.b);")), OverGrass, BLEND_AlphaComposite, Streaks));
	// 자국의 겉면. 그림의 기울기(GB)를 세상의 빛으로 비춘다. k는 그림, r은 가운데에서의 거리, lit은 밝기, soil은 흙의 색이다. 눈밭에서는 눈이 섞인 옅은 흙이 드러난다.
	const FString Relief = FString(TEXT("float2 p = UV*2.-1.; float r = length(p); float4 k = tex(UV); float2 g = (pow(max(k.gb,1e-4),.4545)-.496)*4.;\n"
		"float3 N = normalize(Parameters.TangentToWorld[0]*g.x+Parameters.TangentToWorld[1]*g.y+float3(0.,0.,1.)); float lit = .16+1.05*saturate(dot(N,float3(-.45,-.42,.79)));\n"
		"float snow = saturate((")) + ExposureRegain + TEXT("-1.)*.9); float3 soil = lerp(float3(.125,.083,.050),float3(.34,.35,.38),snow*.7), hue = Tint/max(max(Tint.r,max(Tint.g,Tint.b)),.001);\n"
		// 틈은 고르게 달지 않는다. 군데군데만 환해야 그물처럼 보이지 않는다.
		"float patchy = saturate(.45+.55*sin(p.x*5.3+Salt*2.3+1.9*sin(p.y*4.1+Salt)))*saturate(.6+.6*sin(p.y*6.7-p.x*2.9+Salt*4.1)), seam = k.r*k.r;\n");
	const FString Bare = FString(TEXT("half dim_ = ")) + ExposureRegain + TEXT(";\nreturn half4(lit_.rgb*sqrt(dim_),lit_.a);");
	// 102 칼을 따라 갈라져 들린 흙의 판. 틈 속만 달았다가 식는다. 판의 윗면에는 풀이 남고 갈라진 언저리만 흙이 드러난다. 온통 흙으로 덮으면 갈색 깔개로 보인다.
	Keep(TEXT("Rupture"), MakeStreakMaterial(TEXT("M_VfxRupture"), *Finish(*(Relief + TEXT(
		"float open = 1.-smoothstep(Phase*12.-.12,Phase*12.,r), cool = exp2(-(6.+4.*r)*Phase), h = seam*open*cool*(.15+.85*patchy);\n"
		"float near_ = texl(UV,3.4).r, bevel = texl(UV+float2(.013,.011),2.6).r-texl(UV-float2(.013,.011),2.6).r, cover = k.a*open*saturate(.16+2.1*near_+.55*exp2(-9.*r*r));\n"
		"return Power*half4(soil*max(.05,lit+2.2*bevel)*(1.-k.r)*cover+hue*h*.9+float3(1.,.82,.55)*h*h*h*1.6,cover*.96);")), TEXT("half4"), Bare), OverGrass, BLEND_AlphaComposite, Rupture));
	// 206 물이 발밑으로 감겨 든다. 세 갈래 물살이 나선으로 말려들어 고리로 닫히지 않는다.
	Keep(TEXT("Eddy"), MakeStreakMaterial(TEXT("M_VfxEddy"), *Tone(TEXT(
		"float2 p = UV*2.-1.; float r = length(p), a = atan2(p.y,p.x)*.159155+.5; a += r*.42+Phase*.16; float3 A = texl(float2(a*3.,r*.40+Phase*.55),1.), B = texl(float2(a*2.+.4,r*.7+Phase*.9),1.);\n"
		"float wave = sin(5.5*log(r+.12)+.9*(A.b-.4)*6.+18.85*(a-r*.42)+Phase*22.), crest = pow(saturate(wave),6.)*smoothstep(.20,.52,B.g), rim = smoothstep(1.,.55,r+.3*(B.b-.4))*smoothstep(0.,.10,Phase);\n"
		"return Power*rim*float2(crest*(.34+.9*A.g)+A.r*A.r*.34+exp2(-30.*r*r)*.35*Phase,.30+.34*A.b);")), OverGrass, BLEND_AlphaComposite, Streaks));
	// 땅을 쓸고 나가는 결. 방향마다 길이가 달라 고리로 닫히지 않고, 터지는 순간 가운데 땅이 어두워져 흰 심이 선다.
	Keep(TEXT("Shock"), MakeStreakMaterial(TEXT("M_VfxShock"), *Tone(TEXT(
		"float2 p = UV*2.-1.; float r = length(p), a = atan2(p.y,p.x)*.159155+.5, go = 1.-pow(1.-saturate(Phase*1.15),3.);\n"
		"float hair = texl(float2(r*.34-go*.30,a*3.),1.).r, rod = texl(float2(r*.20-go*.22+.3,a*2.),1.).g, gap = texl(float2(.31,a),2.).g;\n"
		"float edge = go*(.60+.38*gap), in_ = 1.-smoothstep(edge-.07,edge,r), trail = smoothstep(edge-.60,edge,r);\n"
		"float heat = in_*trail*(hair*.85+rod*rod*.55)*(.30+.95*gap)+in_*exp2(-700.*pow(r-edge+.04,2.))*gap*gap*.45;\n"
		"float die = pow(1.-Phase,1.5), dark = .46*(1.-smoothstep(.05,.95,r))*exp2(-5.*Phase);\n"
		"return Power*(1.-smoothstep(.92,1.,r))*float2(heat*die,max(dark,.40*rod*in_*trail*die));")), OverGrass, BLEND_AlphaComposite, Streaks));
	// 남아서 이글거리다가 노이즈로 갉아먹히는 땅.
	Keep(TEXT("Scorch"), MakeStreakMaterial(TEXT("M_VfxScorch"), *Sooty(Hot(TEXT(
		"float2 p = UV*2.-1.; float r = length(p);\n"
		"float2 flow = Texture2DSample(Noise,NoiseSampler,UV*1.1+Phase*.12).rg-.5;\n"
		"float n = Texture2DSample(Noise,NoiseSampler,UV*2.3+flow*.22-Phase*float2(.05,.16)).b;\n"
		"float m = Texture2DSample(Noise,NoiseSampler,UV*4.7-flow*.3).r;\n"
		// 터진 자리에서 사방으로 튄 검댕의 살. 빛이 꺼진 뒤에도 땅에 남는다.
		"float turn = atan2(p.y,p.x)*.15915; float ray = .6*Texture2DSampleLevel(Noise,NoiseSampler,float2(turn*4.,r*.10+.3),1.).r+.6*Texture2DSampleLevel(Noise,NoiseSampler,float2(turn*9.,r*.16+.7),1.).b;\n"
		"float soot = 1.-smoothstep(.24+.72*ray,.40+.80*ray,r); soot *= saturate(1.25-r)*(1.-smoothstep(.72,1.,Phase));\n"
		"float body = saturate(1.12-r-.35*Phase)*(1.-smoothstep(.8,1.,r+.16*(n-.5)))*soot;\n"
		"float eat = smoothstep(Phase*.95-.28,Phase*.95+.10,n*.62+m*.5);\n"
		"float vein = exp2(-1500.*pow(n-.5,2.))+.5*exp2(-1900.*pow(m-.52,2.));\n"
		"float cool = 1.-Phase*.72;\n"
		"float3 light = Tint*(vein*(1.05+1.7*exp2(-2.6*Phase))+.02)*cool+float3(1.,.85,.6)*vein*vein*cool*cool*.8;\n"
		"return Power*float4(light*body*eat,soot*.78);"), true)), OverGrass, BLEND_AlphaComposite, Noise));

	// 스킬 하나만 쓰는 땅 -----------------------------------------------------------------------------------------------------------------------
	// 101 칼이 땅까지 긋고 간 홈. 길이 방향이 U다. 어두운 틈의 양 입술이 달아올랐다가 식는다.
	Keep(TEXT("Rift"), MakeStreakMaterial(TEXT("M_VfxRift"), *Tone(TEXT(
		"float x = UV.x*2.-1., y = UV.y*2.-1.; y += (texl(float2(UV.x*.5+.2,.37),2.).b-.4)*.5+(tex(float2(UV.x*2.1,.71)).g-.35)*.22;\n"
		"float3 k = tex(float2(UV.x*1.3,UV.y*.30+.2)); float body = 1.-x*x, drawn = 1.-smoothstep(Phase*11.-.12,Phase*11.,UV.x), w = .17*body*(.55+.9*k.g);\n"
		"float gap = 1.-smoothstep(w*.5,w+.02,abs(y)), lip = exp2(-190.*pow(abs(y)-w,2.)), spill = pow(saturate(1.-abs(y)),3.)*body, cool = exp2(-2.3*Phase)*(.75+.25*exp2(-14.*Phase));\n"
		"return Power*drawn*float2(lip*body*(.09+1.25*cool)*(.10+1.3*k.r)+gap*(.95*exp2(-16.*Phase)+.42*exp2(-3.4*Phase)*k.g)+spill*k.r*.5*cool,gap*.94+spill*(.34+.35*k.b));")), OverGrass, BLEND_AlphaComposite, Streaks));
	// 105 벤 쪽(+X)으로 흩뿌려진 피. 방울이 길게 튀고, 젖은 자리만 번들거린다.
	Keep(TEXT("Splatter"), MakeStreakMaterial(TEXT("M_VfxSplatter"), *Finish(TEXT(
		"float3 k = tex(UV), n = tex(UV+float2(.006,.004)); float there = smoothstep(0.,.10,1.05*(1.-exp2(-20.*Phase))-k.g), cover = k.b*there;\n"
		// 광택은 빛을 받는 쪽의 두께 한 줄에만 선다. 비탈을 다 덮으면 피가 분홍 페인트로 보인다.
		"float gloss = smoothstep(.50,.60,k.r)*(1.-smoothstep(.64,.78,k.r))*saturate((n.r-k.r)*9.)*exp2(-2.*Phase);\n"
		"return Power*cover*half4(lerp(float3(.105,.0050,.0036),float3(.030,.0014,.0012),k.r)+gloss*float3(.34,.13,.11),.90);"), TEXT("half4"),
		FString(TEXT("half dim_ = ")) + ExposureRegain + TEXT(";\nreturn half4(lit_.rgb*sqrt(dim_),lit_.a);")), OverGrass, BLEND_AlphaComposite, Splash));
	// 쓰러진 몸에서 배어 나오는 웅덩이. 가장자리가 고르지 않게 번지고, 얇은 가장자리부터 마른다. 색은 층의 색이다(피, 점액).
	Keep(TEXT("Pool"), MakeStreakMaterial(TEXT("M_VfxPool"), *Finish(TEXT(
		// 둘레의 길이를 각도마다 정한다. 방울을 이어 붙이면 뭉친 자리가 네모난 판이 되고, 결 그림으로 윤곽을 만들면 쐐기로 잘린다.
		"float2 p = UV*2.-1.; float r = length(p), a = atan2(p.y,p.x), grow = 1.-exp2(-14.*Phase), drop = 0.; float2 lean = p/max(r,.001);\n"
		"float edge = .42+.095*sin(2.*a+Salt*5.)+.070*sin(3.*a+Salt*11.)+.040*sin(5.*a-Salt*7.)+.018*sin(8.*a+Salt*3.)+.07*(texl(p*.33+Salt*.13,2.).g-.4);\n"
		// 한두 갈래만 둥글게 더 흘러 나간다. 가늘고 고르게 뽑으면 별이나 단풍잎 모양이 된다.
		"edge += .15*pow(saturate(.5+.5*sin(3.*a+Salt*9.+1.4*sin(a*2.+Salt))),3.); edge *= .30+.70*grow;\n"
		"for (int j = 0; j < 9; j++) { float q = frac(sin(j*7.3+Salt*5.1)*217.31), b = j*.7+Salt*4.3; float2 o = p-float2(cos(b),sin(b))*(.58+.32*q)*grow; float R = .018+.038*frac(q*7.); drop = max(drop,smoothstep(R,R*.6,length(o))); }\n"
		// 가장자리에서 0이고 안쪽일수록 1에 가깝다. 얇은 가장자리부터 마른다.
		"float deep = 1.-r/edge-.30*smoothstep(.45,1.,Phase), thick = smoothstep(0.,.45,deep), wet = exp2(-2.4*Phase);\n"
		// 풀을 종이처럼 덮지 않고 적신다. 풀잎이 고르지 않게 비쳐 나와야 땅에 스민 것으로 읽힌다.
		"float3 blade_ = tex(UV*2.6+Salt*.17); float cover = max(smoothstep(0.,.12,deep)*lerp(.66,.95,thick),.7*drop)*(.74+.40*saturate(blade_.b*1.5));\n"
		// 고인 물은 볼록하다. 빛을 받는 쪽 가장자리에만 실 같은 테가 서고, 안쪽에는 하늘이 잘게 부서져 비친다. 크게 한 번 비추면 유리구슬로 보인다.
		"float lit = saturate(dot(normalize(lean+1e-5),float2(-.6,-.8))), lip = exp2(-pow((deep-.17)*22.,2.))*lit*lit*lit*wet;\n"
		"float sky = pow(saturate(blade_.r*1.7-.62),2.)*smoothstep(.12,.45,deep)*wet;\n"
		"return Power*cover*half4(Tint*lerp(.62,.24,thick)+(.45*lip+.60*sky)*(Tint*1.1+.10),.96);"), TEXT("half4"),
		FString(TEXT("half dim_ = ")) + ExposureRegain + TEXT(";\nreturn half4(lit_.rgb*sqrt(dim_),lit_.a);")), OverGrass, BLEND_AlphaComposite, Streaks));
	// 202 움푹 파인 자리. 녹은 속이 까만 껍질 사이로만 비치고 가운데가 늦게 식는다. 둘레로 흙이 튄다.
	Keep(TEXT("Crater"), MakeStreakMaterial(TEXT("M_VfxCrater"), *Finish(*(Relief + TEXT(
		"float open = 1.-smoothstep(Phase*11.-.12,Phase*11.,r), cover = k.a*open, cool = exp2(-(2.4+3.2*r)*Phase), beat = .85+.15*sin(Phase*17.-r*7.), h = pow(seam,lerp(3.,7.,smoothstep(.15,.70,r)))*cool*beat*(.02+1.9*patchy*patchy*patchy)*smoothstep(.86,.12,r);\n" // 금의 굵기가 고르면 기린 무늬로 보인다. 밖으로 갈수록 가늘고 군데군데 꺼진다.
		// 녹은 속은 결 없이 번진 열이다. 이 그림을 한 번 더 확대해 읽으면 금 위에 큰 그물이 겹쳐 기린 무늬가 된다.
		// 떨어진 한가운데만 결이 흐르는 쇳물이고, 그 둘레의 틈은 군데군데만 희게 탄다. 틈마다 고르게 켜면 빛나는 그물로 보인다.
		"float pool_ = smoothstep(.34,.05,r+.30*(texl(UV*2.3+float2(Phase*.05,0.),2.).r-.3));\n"
		"float melt = exp2(-5.*Phase)*(exp2(-8.*r*r)*(.13+1.5*k.r*k.r*patchy*patchy)+pool_*(.03+1.5*pow(texl(UV*2.1-float2(0.,Phase*.09),1.).r,2.)));\n"
		// 줄기가 납작한 주황이면 물감이다. 갓 갈라졌을 때는 희게 달아 있고, 그 열이 둘레의 껍질까지 붉게 물들인다.
		"float warm = (texl(UV,3.).r*1.6+texl(UV,5.).r*1.4)*cool*cool*beat*smoothstep(.95,.10,r)*.6;\n"
		"float3 crust = lerp(float3(.040,.035,.034),soil*.62,smoothstep(.60,.80,r));\n"
		"return Power*half4(crust*lit*(1.-k.r)*cover+cover*(hue*(h*(2.2+12.*cool*cool)+warm*(.35+.65*patchy))+float3(1.,.72,.34)*h*h*h*(1.8+60.*cool*cool)+hue*melt*3.4+float3(1.,.72,.34)*melt*melt*melt*90.*cool),cover*.97);")), TEXT("half4"), Bare), OverGrass, BLEND_AlphaComposite, Crater));
	// 302 땅을 뚫고 퍼지는 뿌리. 굵은 것부터 자라고 수액이 바깥으로 흐른다.
	Keep(TEXT("Root"), MakeStreakMaterial(TEXT("M_VfxRoot"), *Finish(*(Relief + TEXT(
		"float grow = 1.05*(1.-pow(1.-saturate(Phase*3.6),2.2)), tip = 1.-smoothstep(grow-.07,grow,r), body = smoothstep(.30,.75,k.a)*tip*(1.-smoothstep(.70,1.,Phase)), under = saturate(k.a*1.4)*tip;\n"
		"float flow = exp2(-46.*pow(frac(r*1.3-Phase*2.6)-.5,2.))*body;\n"
		"return Power*half4(float3(.150,.118,.062)*lit*body+hue*flow*lit*.15,max(body,under*.7*(1.-smoothstep(.7,1.,Phase)))*.97);")), TEXT("half4"), Bare), OverGrass, BLEND_AlphaComposite, Roots));
	// 304 화살이 떨어질 자리에 먼저 드리우는 그늘. 첫 줄이 박히면 걷힌다.
	Keep(TEXT("Shade"), MakeStreakMaterial(TEXT("M_VfxShade"), *Tone(TEXT(
		"float2 p = UV*2.-1.; float r = length(p), a = atan2(p.y,p.x)*.159155+.5, n = tex(UV*.8).b, hair = texl(float2(r*.3+Phase*.7,a*3.),1.).r;\n"
		"float rim = 1.-smoothstep(.50,1.,r+.35*(n-.4)), come = smoothstep(0.,.30,Phase)*(1.-smoothstep(.42,1.,Phase));\n"
		"return Power*rim*come*float2(hair*.13*smoothstep(.1,.6,r),.50+.35*n);")), OverGrass, BLEND_AlphaComposite, Streaks));
	// 305 고요. 빛이 가운데로 물러나며 어두워지고, 0.4초쯤 멎었다가 가는 결 하나가 밀려나며 되돌아온다.
	Keep(TEXT("Hush"), MakeStreakMaterial(TEXT("M_VfxHush"), *Tone(TEXT(
		"float2 p = UV*2.-1.; float r = length(p), a = atan2(p.y,p.x)*.159155+.5, n = tex(UV*1.1).b, gap = texl(float2(.31,a),2.).g, q = r+.20*(n-.4);\n"
		"float R = lerp(.98,.50,smoothstep(0.,.26,Phase))+.46*smoothstep(.36,.64,Phase), disc = 1.-smoothstep(R-.34,R,q), open = smoothstep(.34,.40,Phase)*(1.-smoothstep(.40,.66,Phase));\n"
		"float lip = exp2(-420.*pow(q-R+.08,2.))*smoothstep(.40,.72,gap)*1.7, mote = pow(tex(UV*3.1).g,5.)*disc;\n"
		"return Power*(1.-smoothstep(.60,1.,Phase))*(1.-smoothstep(.92,1.,r))*float2(lip*(.06+.26*open)+mote*.35,disc*(.46+.34*n));")), OverGrass, BLEND_AlphaComposite, Streaks));

	// 도형 --------------------------------------------------------------------------------------------------------------------------------
	// 던지는 참격. 머리가 먼저 지나가고 뒤는 올올이 풀리며 갉아먹힌다.
	Keep(TEXT("Slash"), MakeStreakMaterial(TEXT("M_VfxSlash"), *Blade(TEXT(
		"float u = UV.x, v = UV.y, head = 1.12*(1.-pow(1.-saturate(Phase*3.4),2.2)), age = saturate(head-u), late = saturate((Phase-.22)/.78), fresh = u, flow = Phase;\n"
		"float show = (1.-smoothstep(head-.05,head,u))*smoothstep(0.,.32,u)*(1.-smoothstep(.95,1.,u));\n")), 0.f, BLEND_AlphaComposite, Streaks));
	// 땅에서 솟구치는 빛 올. 통의 벽이 보이지 않게 가는 결만 남기고 옆으로 돌아서는 자리는 지운다.
	Keep(TEXT("Pillar"), MakeStreakMaterial(TEXT("M_VfxPillar"), *Tone(TEXT(
		"float u = UV.x, v = UV.y;\n"
		"float hair = tex(float2(v*.30-Phase*1.3,u*3.)).r, rod = tex(float2(v*.17-Phase*.8+.5,u*2.)).g, wisp = tex(float2(u*2.,v*.6-Phase*.7)).b;\n"
		"float rise = 1.-smoothstep(Phase*5.-.35,Phase*5.,v), late = saturate((Phase-.35)/.65);\n"
		"float face = pow(abs(dot(normalize(Parameters.TangentToWorld[2].xy),normalize(Parameters.CameraVector.xy))),2.6), tip = .25+1.1*texl(float2(.4,u*2.),1.).g;\n"
		"float tall = pow(1.-v,1.6)*smoothstep(0.,.05+.30*wisp,v)*(1.-smoothstep(tip*.45,tip,v))*rise*face*smoothstep(late*1.3-.3,late*1.3,rod*.6+wisp*.5+.25*(1.-v));\n"
		"return Power*float2(tall*(hair*1.0+rod*rod*.35+exp2(-14.*v)*.18),tall*.25*wisp);")), 0.f, BLEND_AlphaComposite, Streaks));
	// 103 몸을 두른 푸른 막. 옆으로 도는 가장자리가 하얗게 타고, 결이 아래에서 위로 흐르다가 달군 금을 남기며 벗겨진다.
	Keep(TEXT("Aegis"), MakeStreakMaterial(TEXT("M_VfxAegis"), *Tone(TEXT(
		"float3 N = normalize(Parameters.TangentToWorld[2]); float f = 1.-abs(dot(N,Parameters.CameraVector)), up = 1.-2.*UV.y;\n"
		"float hair = tex(float2(up*.45-Phase*.9,UV.x*4.)).r, rod = tex(float2(up*.25-Phase*.5,UV.x*2.+.3)).g, wisp = tex(float2(UV.x*3.,up*1.2-Phase*.4)).b, n = .60*rod+.60*wisp;\n"
		"float lit = 1.-smoothstep(Phase*8.-.2,Phase*8.,up), late = saturate((Phase-.45)/.55), eat = smoothstep(late*1.25-.10,late*1.25,n+.18*up), burn = exp2(-420.*pow(n+.18*up-late*1.25-.05,2.))*step(.01,late)*eat;\n"
		"float rim = pow(f,3.4), wave = exp2(-46.*pow(up-Phase*3.+.05,2.));\n"
		"return Power*lit*eat*float2(rim*smoothstep(.24,.60,n)*(1.05+.8*exp2(-7.*Phase))+hair*hair*(.10+.75*f+.80*wave)+rod*rod*f*.35+burn*(.25+.8*f),.08+.34*f*wisp);")), 0.f, BLEND_AlphaComposite, Streaks));
	// 치명타의 순간 몸을 감싸며 터지는 얇은 막. 옆으로 도는 가장자리만 보이고 비눗방울처럼 결을 따라 찢어진다.
	Keep(TEXT("Film"), MakeStreakMaterial(TEXT("M_VfxFilm"), *Tone(TEXT(
		"float3 N = normalize(Parameters.TangentToWorld[2]); float f = 1.-abs(dot(N,Parameters.CameraVector));\n"
		"float3 A = tex(float2(UV.x*2.,UV.y*.9)+Salt*.137+Phase*.12), B = tex(float2(UV.x*5.,UV.y*2.)-Phase*.2); float n = .60*A.g+.55*B.b, eat = smoothstep(Phase*1.25-.30,Phase*1.25+.02,n);\n"
		"return Power*eat*(1.-.6*Phase)*float2(pow(f,3.4)*(.95+1.5*A.r)+f*f*B.r*B.r*.60,.05+.20*f*A.b);")), 0.f, BLEND_AlphaComposite, Streaks));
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
		"q *= .46*(1.-smoothstep(.02+.12*r.x,.14+.20*r.x,b));\n"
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
		"body = lerp(body,float3(.42,.66,.78)*(.22+.80*lit*lit),.48*milk)+flaw*float3(.26,.34,.38);\n"
		"body = lerp(body,float3(.56,.84,1.06)*(.08+1.06*lit*lit*lit),frost*.80);\n"
		// 깨져 도는 조각의 면은 메시의 법선으로 알 수 없어 화면에서 구한다. 면마다 어두운 유리와 하얀 반사로 갈린다.
		"float3 P = Parameters.WorldPosition_CamRelative, F = normalize(cross(ddx(P),ddy(P))+1e-5); F *= dot(F,V) < 0. ? -1. : 1.;\n"
		"float facet = saturate(dot(F,L)), glint = pow(saturate(dot(reflect(-V,F),L)),12.);\n"
		"float3 glass = lerp(float3(.03,.12,.18),float3(.42,.70,.86),facet*facet)*(.55+.8*n)+glint*float3(3.4,3.8,4.);\n"
		"return lerp(body+rim*float3(.20,.36,.44)+shine*(.4+.6*grain)*float3(2.6,2.8,2.9),glass,T > .75 ? .9 : 0.)+burst*(T > .75 ? 0. : 1.)*float3(.12,.16,.18)\n"
		// 멎어 있는 동안 모서리와 서리의 알갱이로만 빛이 밑동에서 끝까지 한 번 훑는다. 얼음은 끝까지 불투명하다.
		"+(T < .75 ? exp2(-90.*pow(UV.y-(T-.12)*2.1+tone*.25,2.))*(exp2(-260.*side*side)*20.+grain*grain*1.1+rim*3.) : 0.)*float3(.55,1.5,3.4)*clamp(1./max(ResolvedView.PreExposure,.05),1.,10.)\n"
		// 솟는 순간과 깨지는 순간에만 모서리가 하얗게 타며 푸르게 번지고, 곧 서리 낀 불투명한 얼음으로 식는다. 계속 빛나면 유리 등으로 보인다.
		"+(exp2(-16.*T)*exp2(-300.*side*side)+(T > .75 ? exp2(-13.*(T-.75))*glint*2.5 : 0.))*float3(2.,12.,32.)*clamp(1./max(ResolvedView.PreExposure,.05),1.,10.);"),
		0.f, BLEND_Opaque, Noise, IceMotion));
	// 102 땅에 꽂히는 대검. 0.05초에 떨어져 박힌 채 떨고, 0.32초부터 손잡이 쪽에서 날 끝으로 타들어 간다(0.7초가 층의 길이).
	// 칼에 겹쳐 함께 내려찍힌 뒤(AMmoFxActor의 bSwing) 손잡이부터 타서 사라진다.
	const TCHAR* Burn = TEXT("float T = Phase*.52, burn = lerp(345.,-30.,pow(smoothstep(.24,.50,T),.8));\n");
	const FString Plunge = FString(Burn) + TEXT(
		"float3 home = Parameters.PreSkinnedPosition; return float3(home.xy*(smoothstep(burn+2.,burn-26.,home.z)-1.),0.);");
	Keep(TEXT("Greatsword"), MakeStreakMaterial(TEXT("M_VfxGreatsword"), *(FString(Burn) + TEXT(
		"float3 P = Parameters.WorldPosition_CamRelative, V = Parameters.CameraVector, L = float3(-.45,-.42,.79), F = normalize(cross(ddx(P),ddy(P))+1e-5); F *= dot(F,V) < 0. ? -1. : 1.;\n"
		"float3 hue = Tint/max(max(Tint.r,Tint.g),max(Tint.b,.01)); float z = UV.y*240., blade = step(UV.y,1.05), side = UV.x;\n"
		"float3 n = Texture2DSampleLevel(Noise,NoiseSampler,float2(UV.y*1.3,side*.22),1.).rgb;\n"
		"float lit = saturate(dot(F,L)*.62+.38), shine = pow(saturate(dot(reflect(-V,F),L)),26.), hot = exp2(-15.*T);\n"
		// 식은 강철은 어둡고 면마다 갈린다. 날의 가장자리와 홈만 달군 빛을 품는다. 다른 이펙트처럼 심은 희게 넘치고 둘레로는 진한 제 색이 번진다.
		"float3 steel = lerp(float3(.008,.009,.012),float3(.135,.130,.128),lit*lit*(.35+1.3*n.r))+shine*float3(.9,.85,.78)*(.3+n.r);\n"
		"float3 brass = (UV.y > 1.3 ? float3(.010,.006,.005) : lerp(float3(.008,.005,.002),float3(.105,.055,.014),lit*lit))+shine*float3(.8,.48,.16)*step(UV.y,1.3);\n"
		"float3 body = lerp(brass,steel,blade);\n"
		"float edge = blade*pow(side,14.), groove = blade*step(side,.16)*smoothstep(.02,.14,UV.y)*(.35+1.3*n.g);\n"
		"float ember = exp2(-pow((z-burn+14.)/20.,2.));\n"
		"float3 pure = max(hue*hue,.012);\n"
		"return body*.35*(1.-.6*hot)+hue*(edge*2.2+groove*1.2+hot*(.25+1.6*blade))+pure*(edge*(9.+130.*hot)+groove*(3.+40.*hot)+ember*90.);")),
		0.f, BLEND_Opaque, Streaks, *Plunge));
	// 땅에 번지는 흰 서리. 바깥으로 뻗은 결을 따라 순식간에 퍼지고 천천히 녹는다.
	Keep(TEXT("Frost"), MakeStreakMaterial(TEXT("M_VfxFrost"), *Finish(TEXT(
		"float2 p = UV*2.-1.; float r = length(p), a = atan2(p.y,p.x)*.159155+.5;\n"
		"float3 wide = tex(UV*1.6), fine_ = tex(UV*4.1+.37); float hair = texl(float2(r*.42,a*4.),1.).r, rod = texl(float2(r*.25+.4,a*3.),1.).g;\n"
		"float front = 1.05*(1.-exp(-34.*Phase)), edge = 1.-smoothstep(front-.45,front,r+.30*(1.-rod)+.10*wide.b);\n"
		"float rime = edge*saturate(.16+.75*wide.b*(.5+fine_.b)+.55*hair*smoothstep(.12,.6,r)*exp2(-3.*Phase)+.35*rod*rod*exp2(-2.*Phase))*smoothstep(Phase*1.25-.40,Phase*1.25-.05,.75*wide.b+.45*fine_.b)*smoothstep(.05,.24,r+.10*wide.b)*(1.-smoothstep(.55,.95,Phase));\n"
		"return Power*float4(float3(.42,.63,.80)*(.35+.9*rime+.6*hair*exp2(-3.*Phase))*rime,.72*rime);"), TEXT("half4"), TEXT("return lit_;")), OverGrass, BLEND_AlphaComposite, Streaks));

	// 띠 묶음 -----------------------------------------------------------------------------------------------------------------------------
	// 앞머리가 희고 뾰족하며 뒤로 갈수록 가늘게 식는다. 양 끝이 같은 굵기면 알약이나 쌀알로 보인다.
	const TCHAR* Spark = TEXT("half lens = min(smoothstep(0.,.38,s)*pow(saturate(1.-s),1.1)*1.75,1.), d = saturate(1.-v*v/max(lens*lens,.0015)), ahead = saturate(1.15-s);\n"
		"return Power*Tint*(d*(.25+.65*ahead)+pow(d,3.)*ahead*2.6);");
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
	// 연기 판도 그림에 맞춰 줄여서 기체가 모서리에서 잘린다. 모서리로 갈수록 지운다(Frame은 정점과 같은 칸 번호).
	const auto Softly = [&](const TCHAR* Frame)
	{
		return FString(TEXT("float f = ")) + Frame + TEXT(";\n") + SmokeCell + TEXT("half2 e_ = abs((Cell.xy-lo_)/(hi_-lo_)*2.-1.); half cut_ = (1.-smoothstep(.55,.97,e_.x))*(1.-smoothstep(.55,.97,e_.y));\n");
	};
	// 불덩이 몇 개가 겹쳐 부풀고, 하얗게 달았다가 색을 거쳐 그을린 연기로 식는다. 처음 0.1초는 가장 뜨거운 속만 화면이 그릴 수 있는 밝기를 훨씬 넘겨 번쩍인다. 불 전체를 넘기면 결이 사라진 흰 덩어리가 된다.
	Keep(TEXT("Blast"), MakeSwarm(TEXT("M_VfxBlast"), false, TEXT(
		"float a = r.x*6.2832, y = 1.-pow(1.-t,2.5);\n"
		"p = float3(cos(a)*(.4+r.y),sin(a)*(.4+r.y),(r.z-.4)*1.2)*(id < 1. ? 0. : 66.)*(.4+.6*y); p.z += 34.+70.*t;"),
		*(TEXT("w = (id < 6. ? 1. : 0.)*(id < 1. ? 185. : 92.+70.*r.w)*(.78+.34*t); h = w; float f = 1.+50.*saturate(t*1.12-r.z*.12);\n") + BlastCell + Tight), *(Cells + TEXT("half y = Cell.w; float f = 1.+y*50.;\n") + BlastCell + TEXT(
		// 판을 그림에 맞춰 줄여서 기체가 모서리에서 잘린다. 모서리로 갈수록 지워 네모난 판이 보이지 않게 한다.
		"half2 e_ = abs((Cell.xy-lo_)/(hi_-lo_)*2.-1.);\n"
		"half fire = saturate(S.r*(1.45-y*2.3))*(.16+1.18*S.g), core = smoothstep(.58,1.06,fire);\n"
		"half die = (1.-smoothstep(.55,1.,y))*(1.-smoothstep(.66,.98,e_.x))*(1.-smoothstep(.66,.98,e_.y));\n"
		"half peak = max(Tint.r,max(Tint.g,Tint.b)); half3 hue = Tint/max(peak,.001);\n"
		"half3 light = peak*.1667*(hue*hue*fire*1.3+hue*fire*smoothstep(.25,.85,fire)*2.6+half3(pow(hue.r,2.1),pow(hue.g,2.1),max(pow(hue.b,2.1),.6*pow(hue.g,2.1)))*(core*core*34.+(1.8*smoothstep(.30,.70,fire)+600.*pow(saturate((fire-.45)*1.1),3.))*exp2(-30.*y)))+half3(.060,.052,.051)*S.g*S.g*S.b;\n"
		"return Power*die*half4(light,saturate(S.b*.92));")), BLEND_AlphaComposite, FluidBlast, 60.f,
		*(TEXT("float y = saturate(t*1.12-r.z*.12), f = 1.+y*50.;\n") + BlastCell + Snug + TEXT("cell = float4(q,frac(f),y);"))));
	// 스킬의 형체(art/effects/source/shapes.py가 묶은 한 장. R이 형체 여덟 칸, G와 B는 그림 전체에 이어진 붓 결과 자락). 처음에 희게 타고, 결을 따라 뜯기며 사라진다.
	const TCHAR* Axes = TEXT("float3 X = TransformLocalVectorToWorld(Parameters,float3(1.,0.,0.)), Y = TransformLocalVectorToWorld(Parameters,float3(0.,1.,0.)), Z = TransformLocalVectorToWorld(Parameters,float3(0.,0.,1.));\n"
		"p += float3(dot(o,X)/dot(X,X),dot(o,Y)/dot(Y,Y),dot(o,Z)/dot(Z,Z))*length(X);");
	const auto Form = [&](const TCHAR* Key, int32 Cell, bool bAlong, float Gain, float Holds, const FString& Path, const TCHAR* Size, const TCHAR* Inside = TEXT(""))
	{
		const FString Shade = FString::Printf(TEXT("float2 c = %s; float late = saturate((t-%.3f)/%.3f);\n"), bAlong ? TEXT("float2(s,v*.5+.5)") : TEXT("float2(v*.5+.5,1.-s)"), Holds, 1.f - Holds) + TEXT(
			"float3 n = tex(c*float2(.30,.60)+float2(r.x,t*.55+r.y)); float2 d = (n.gb-.32)*(.012+.10*late*late);\n") + (bAlong ? TEXT("d.x += .10*late*late;") : TEXT("d.y += .12*late*late;")) + FString::Printf(TEXT(
			"float2 k = (clamp(c+d,.004,.996)+float2(%d.,%d.))*float2(.25,.5); float m = tex(k).r, soft = texl(k,4.).r, gain = %.3f;\n"), Cell % 4, Cell / 4, Gain) + Inside + TEXT(
			"float eat = smoothstep(late*1.32-.34,late*1.32,n.g*.55+n.b*.40+.35*m), flash = exp2(-9.*t);\n"
			"return Power*eat*float2(gain*m*(.40+.60*m)*(1.+.6*flash)*(1.-.4*late),saturate(soft*2.4)*.72);");
		Keep(Key, MakeSwarm(*FString::Printf(TEXT("M_VfxForm%s"), Key), false, *Path, Size, *Tone(*Shade), BLEND_AlphaComposite, Forms));
	};
	// 몸 뒤에 서서 카메라를 보는 형체. 아래가 땅에 잘리지 않게 크기만큼 올린다.
	const auto Behind = [&](const TCHAR* Up) { return FString::Printf(TEXT("p = 0.; float3 o = ResolvedView.ViewUp*(%s)+ResolvedView.ViewForward*55.;\n"), Up) + Axes; };
	// 101 칼이 지나간 길(+X)에 박히는 칼날 조각 여섯. 굵은 배에서 바늘 끝으로 빠지고, 식으면서 가늘어지다 결을 따라 부서진다.
	// 가운데 가는 심만 희게 타고 옆면은 금빛이다. 조각을 통째로 태우면 하얀 띠 하나로 뭉쳐 칼의 윤곽과 색이 사라진다.
	Keep(TEXT("Slab"), MakeSwarm(TEXT("M_VfxSlab"), true, *(FString(TEXT(
		"float side = (id < 1. ? 0. : id < 2. ? 47. : id < 3. ? -40. : id < 4. ? 84. : id < 5. ? -72. : 25.), len = (id < 1. ? 1. : id < 2. ? .66 : id < 3. ? .50 : id < 4. ? .40 : id < 5. ? .30 : .78), y = 1.-pow(1.-saturate(t*7.-id*.12),3.);\n"
		"p = float3((e-.42)*len*430.*(.45+.55*y)+(id < 1. ? 0. : id < 2. ? -46. : id < 3. ? 58. : id < 4. ? 84. : id < 5. ? -70. : 36.)+34.*t,0.,0.);\n"
		"float3 o = normalize(cross(ResolvedView.ViewForward,TransformLocalVectorToWorld(Parameters,float3(1.,0.,0.))))*side*(1.+.5*t)-60.*ResolvedView.ViewForward;\n")) + Axes),
		TEXT("w = (id < 1. ? 17. : id < 2. ? 8.5 : id < 3. ? 7. : id < 4. ? 4. : id < 5. ? 3.6 : id < 6. ? 2.6 : 0.)*pow(saturate(s*3.2),.8)*pow(saturate(1.-s),1.15)*1.45*step(id*.03,t)*(1.-.72*smoothstep(.12,.85,t));"), *Tone(TEXT(
		"float3 k_ = tex(float2(s*.9+r.x-t*.5,v*.22+r.y)); float body = 1.-smoothstep(.80,.97,abs(v));\n"
		"float left = smoothstep(t*1.5-.62,t*1.5-.38,.6*k_.g+.4*k_.b+.2*(1.-s));\n"
		"return Power*body*left*float2((.26+.26*k_.r)*sqrt(saturate(1.-v*v))*(.55+.45*exp2(-3.*t))+exp2(-15.*v*v)*(.32+1.5*exp2(-7.*t))*(.75+.5*k_.g),.66*(1.-t));")), BLEND_AlphaComposite, Streaks));
	// 물린 자리. 위턱 넷과 아래턱 넷이 벌어졌다가 맞물린다. 송곳니는 길고 앞니는 짧으며, 뿌리는 굵고 끝은 뾰족하다.
	Keep(TEXT("Fangs"), MakeSwarm(TEXT("M_VfxFangs"), true, *(FString(TEXT(
		"float jaw = (id < 4. ? 1. : -1.), k = fmod(id,4.)-1.5, long_ = (abs(k) > 1. ? 1. : .55), shut = 1.-pow(1.-saturate(t*6.5),3.), x = k*25.+jaw*5.;\n"
		"p = 0.; float3 o = ResolvedView.ViewRight*(x*(1.10-.22*e*e))+ResolvedView.ViewUp*(jaw*(66.-56.*shut+52.*long_*(1.-e)-.010*x*x))-ResolvedView.ViewForward*50.;\n")) + Axes),
		TEXT("w = (id < 8. ? 1. : 0.)*(fmod(id,4.) > .5 && fmod(id,4.) < 2.5 ? 6.5 : 9.5)*smoothstep(0.,.10,s)*pow(saturate(1.-s),.75)*(1.-.8*smoothstep(.45,1.,t));"), *Tone(TEXT(
		"float3 k_ = tex(float2(s*.6+r.x,v*.3+r.y)); float snap_ = exp2(-7.*max(t-.14,0.)), left = smoothstep(t*1.5-.62,t*1.5-.40,.55*k_.g+.45*k_.b+.3*s);\n"
		"return Power*left*float2((.20+.22*k_.r)*sqrt(saturate(1.-v*v))+exp2(-9.*v*v)*(.25+1.15*snap_)*(.7+.5*k_.g),.62*(1.-t));")), BLEND_AlphaComposite, Streaks));
	// 106 포효하는 순간 사자의 뒤에서 사방으로 뻗는 불꽃 갈기. 화면을 향해 퍼지고, 뿌리는 굵고 끝은 혀처럼 흔들리며 가늘어진다. 얼굴을 가리지 않게 안쪽을 비워 둔다.
	Keep(TEXT("Roar"), MakeSwarm(TEXT("M_VfxRoar"), true, *(FString(TEXT(
		"float a = (id+.7*r.x)*.2618+.16*sin(e*6.+r.x*9.-t*9.)*(1.-e), y = 1.-pow(1.-saturate(t*1.3-r.z*.10),4.), d = 64.+(60.+90.*r.y)*y+(1.-e)*(70.+190.*r.w*r.w+50.*r.y)*y;\n"
		"p = 0.; float3 o = ResolvedView.ViewRight*cos(a)*d+ResolvedView.ViewUp*(150.+sin(a)*d)+ResolvedView.ViewForward*70.;\n")) + Axes),
		TEXT("w = (9.+17.*r.w)*smoothstep(-.02,.70,s)*(1.-.55*smoothstep(.75,1.,s))*smoothstep(0.,.05,t);"), *Tone(TEXT(
		"float3 k_ = tex(float2(s*.55+t*1.1+r.x,v*.16+r.y)); float body = pow(saturate(1.-v*v),1.2)*smoothstep(0.,.14,s)*(1.-smoothstep(.72,1.,s));\n"
		"float left = smoothstep(t*1.35-.35,t*1.35,.55*k_.g+.45*k_.b+.25*s);\n"
		"return Power*left*float2(body*(.16+.8*k_.g)*(.8+2.3*exp2(-9.*t))*(.35+.85*s),body*.35*k_.b);")), BLEND_AlphaComposite, Streaks));
	// 부활: 어깨 뒤에서 접혀 있던 날개가 펼쳐지고 한 번 친다.
	Form(TEXT("Wings"), 0, false, 1.15f, .50f, Behind(TEXT("70.+26.*t")), TEXT("w = (id < 1. ? 1. : 0.)*235.*(1.-.62*exp2(-11.*t))*(1.+.05*sin(t*13.)*exp2(-2.*t)); h = 235.*(1.-.30*exp2(-14.*t));"),
		// 깃의 가장자리만 태우고 속은 비친다. 결을 따라 빛이 아래에서 위로 한 번 훑는다.
		// 펼쳐지는 순간에도 깃의 줄기만 희게 넘친다. 면까지 켜면 두 덩이의 흰 공이 된다.
		TEXT("float vane_ = saturate((m-soft*.80)*3.); vane_ *= vane_; gain *= lerp(.10+1.15*vane_*vane_,.52*(.16+1.5*saturate(m-soft*.80)+.30*n.r+.55*exp2(-26.*pow(1.-c.y-t*2.4+.35,2.))),smoothstep(.05,.18,t));\n"));
	Form(TEXT("Shield"), 1, false, .85f, .40f, Behind(TEXT("52.+26.*t")), TEXT("w = (id < 1. ? 1. : 0.)*150.*(1.-.35*exp2(-26.*t)); h = w;"),
		// 선만 고르게 밝으면 네온 간판이다. 한순간 넘친 뒤 테두리는 가라앉고, 판의 속을 비스듬한 광택이 훑고 지나간다.
		// 광택이 넓으면 한쪽 귀퉁이가 흰 솜뭉치로 뭉개진다. 가는 빛줄기가 테두리를 따라 달린다.
		TEXT("float band_ = exp2(-260.*pow(c.y+.30*c.x-2.3*t+.15,2.)), open_ = smoothstep(.04,.13,t), line_ = saturate((m-soft*.9)*4.); line_ *= line_;\n"
			"m = saturate(m+saturate(soft*2.)*(.22*n.g+.20*band_)); gain *= lerp(.34+2.2*line_,.30+.20*band_+(.95+3.2*band_)*line_,open_);\n"));
	Form(TEXT("Lion"), 2, false, .72f, .45f, Behind(TEXT("150.+46.*t")), TEXT("w = (id < 1. ? 1. : 0.)*205.*(1.05-.45*exp2(-20.*t)+.10*t); h = w;"),
		// 속이 불길로 흐른다. 고르게 칠하면 붙여 놓은 그림으로 보인다.
		// 불길이 지나가도, 터지는 순간에도 가는 획만 넘친다(번진 그림의 값으로 굵기를 잰다). 갈기의 넓은 면까지 켜면 얼굴이 둥근 흰 얼룩에 묻힌다.
		TEXT("float3 f_ = tex(c*float2(1.9,.80)+float2(0.,t*1.5)); float thin_ = saturate(1.25-1.35*soft); thin_ *= thin_; gain *= (.44+.42*f_.g+(5.*f_.g*f_.g+1.7*f_.r)*thin_)*lerp(.30+3.2*thin_,1.,smoothstep(.03,.13,t));\n"));
	Form(TEXT("Hawk"), 3, false, 1.2f, .42f, Behind(TEXT("104.+70.*t*t")), TEXT("w = (id < 1. ? 1. : 0.)*230.*(1.-.5*exp2(-18.*t)); h = w*(.86+.14*cos(t*9.));"),
		// 넓은 깃까지 희게 넘치면 번짐이 획을 덮어 솜뭉치가 된다. 면은 제 색으로 두고 획만 태운다. 내내 같은 밝기면 간판이다. 한순간 넘친 뒤 깃의 결로 가라앉고, 날개를 칠 때마다 빛이 어깨에서 깃 끝으로 훑고 나간다.
		TEXT("float reach_ = length((c-float2(.5,.42))*float2(1.,.8)), run_ = exp2(-900.*pow(reach_-frac(t*1.43+.75)*.75,2.));\n"
			"float line_ = saturate((m-soft*.9)*4.); line_ *= line_*line_; gain *= lerp(.13+1.55*line_*line_,.12+.15*n.g+(.40+1.15*run_*line_)*line_,smoothstep(.04,.15,t));\n"));
	Form(TEXT("Lance"), 4, true, 1.35f, .35f, TEXT("p = float3(-150.+(e-.5)*380.+560.*(1.-pow(1.-t,3.)),0.,0.);"), TEXT("w = (id < 1. ? 1. : 0.)*120.; h = 0.;"));
	Form(TEXT("Arrow"), 5, true, 1.35f, .35f, TEXT(
		"float fly = max(t-id*.17,0.)*1.5; p = float3(-120.+(e-.5)*330.+620.*(1.-pow(1.-saturate(fly),3.)),(id-1.)*26.,(id-1.)*14.);"), TEXT("w = (id < 3. ? 1. : 0.)*(92.-14.*id)*step(id*.17,t)*step(t,id*.17+.62); h = 0.;"), TEXT(
		// 갈라진 깃의 능선만 희게 타고 면은 제 색으로 둔다. 면까지 태우면 화살이 아니라 크림색 덩어리가 날아간다.
		"float ridge = pow(saturate(m*(1.-texl(k,2.2).r)*2.4),1.5), since = t-id*.17; gain *= .10+1.25*ridge+.55*m*exp2(-26.*max(since,0.));\n"));
	Form(TEXT("Moon"), 6, false, 1.2f, .42f, Behind(TEXT("46.")), TEXT("w = (id < 1. ? 1. : 0.)*165.*(1.12-.3*exp2(-22.*t)-.16*t); h = w;"), TEXT(
		// 흰 초승달이 그대로 서 있으면 오려 붙인 그림으로 보인다. 한순간만 넘치고, 곧 가는 테두리와 안에서 말리는 결만 남아 멎는다(뱀피르의 낫 궤적).
		"float3 u_ = tex(c*float2(1.05,.85)+(n.gb-.5)*.42+float2(r.z,-t*.20)); float open = smoothstep(.03,.13,t), edge = saturate(m*(1.-texl(k,2.2).r)*2.4);\n"
		"float curl = exp2(-900.*(u_.g-.5)*(u_.g-.5))+.6*exp2(-1100.*(u_.b-.46)*(u_.b-.46)); gain *= lerp(1.7,.13+.62*edge+.62*curl,open);\n"));
	Form(TEXT("Lily"), 7, false, .95f, .48f, Behind(TEXT("88.+20.*t")), TEXT("w = (id < 1. ? 1. : 0.)*165.*(1.05-.55*exp2(-9.*t)); h = w;"),
		// 아래에서 밝기를 제곱에 가깝게 누르므로 여기서 펴 준다. 펴지 않으면 꽃잎 속이 꺼지고 테두리만 남아 철사로 보인다.
		// 한순간 하얗게 피고, 곧 꽃잎의 명암과 결이 보이는 밝기로 가라앉는다.
		// 넓은 꽃잎까지 희게 넘치면 가운데가 솜뭉치로 뭉친다. 면은 옥빛으로 두고 꽃잎의 테두리와 맥만 태운다.
		TEXT("float edge_ = saturate((m-soft*.92)*3.6); edge_ *= edge_; gain *= 1.25/(.13+.95*m)*(.72+.45*n.r)*(lerp(.95,.34+.45*n.g*n.g,smoothstep(.05,.18,t))+edge_*lerp(2.2,1.15,smoothstep(.05,.30,t)));\n"));
	// 떠오르며 흔들리고 깜박이는 불씨. 큰 기술이 지나간 자리에 남는다.
	Keep(TEXT("Ember"), MakeSwarm(TEXT("M_VfxEmber"), false, TEXT(
		"float y = saturate((t-r.z*.35)*1.55)-e*.012, a = r.x*6.2832, d = (30.+150.*r.y)*(.6+.5*y);\n"
		"p = float3(cos(a)*d+16.*sin(y*7.+r.w*20.),sin(a)*d+16.*cos(y*6.+r.z*20.),-90.+(70.+260.*r.w)*pow(max(y,0.),.8));"),
		TEXT("float y = saturate((t-r.z*.35)*1.55); w = (.9+2.2*r.y*r.y*r.y)*smoothstep(0.,.08,y)*(1.-y)*(.55+.45*sin(t*60.+r.x*40.)); h = w*1.6;"), Spark));
	// 빛 알갱이. 십자 반짝임을 그리지 않는다.
	const TCHAR* Glint = TEXT("half x = s*2.-1., d = saturate(1.-length(half2(x,v)));\n"
		"return Power*Tint*(d*d*1.3+pow(d,6.)*1.6);");
	// 사방으로 튀는 불티. 저항으로 느려지고 떨어진다. 셋 중 둘은 짧은 부스러기로 흩어져 가시처럼 고르게 뻗지 않는다.
	Keep(TEXT("Burst"), MakeSwarm(TEXT("M_VfxBurst"), false, TEXT(
		"float chip = step(.34,frac(r.w*7.3)), a = r.x*6.2832, z = r.y*.95-.12, c = sqrt(1.-z*z), y = max(t-e*lerp(.05+.17*r.z*r.z,.022+.03*r.z,chip),0.);\n"
		"float g = (1.-exp2(-lerp(6.5,3.4,chip)*y))*(60.+lerp(340.*r.z*r.z,210.*r.z,chip));\n"
		"a += chip*(r.w-.5)*1.6*y; p = float3(cos(a)*c,sin(a)*c,z)*g; p.z -= lerp(170.,330.,chip)*y*y;"),
		TEXT("float chip = step(.34,frac(r.w*7.3)); w = lerp(.8+1.3*r.w*r.w,.6+.8*r.y*r.y,chip)*pow(1.-t,.7)*(chip > 0. ? .6+.5*sin(t*40.+r.x*30.) : 1.); h = w*lerp(6.,2.5,chip);"), Spark));
	// 앞(+X)으로 좁게 뿜는 불티.
	Keep(TEXT("Spray"), MakeSwarm(TEXT("M_VfxSpray"), false, TEXT(
		"float a = r.x*6.2832, c = .10+.42*r.y, y = max(t-e*(.08+.12*r.w),0.);\n"
		"float g = (1.-exp2(-4.5*y))*(120.+420.*r.z);\n"
		"p = normalize(float3(1.,cos(a)*c,sin(a)*c))*g; p.z -= 90.*y*y;"),
		TEXT("w = (.8+1.6*r.w*r.w)*pow(1.-t,.7); h = w*(3.+6.*r.z);"), Spark));
	const FString Splinter = Tone(TEXT(
		"float body = 1.-smoothstep(.70,1.,abs(v)/max(.04,1.-pow(abs(s*2.-1.),1.6)));\n"
		"return Power*body*float2(.75+2.*exp2(-7.*t),.5*(1.-t));"));
	// 104 도는 날(Reap)의 바깥에서 접선으로 튀는 흰 불꽃. 날과 같은 회전식을 써서 날이 지나간 자리에서만 나온다(나이트 크로우의 양손검 회전 베기).
	// Reap은 0.62초, 이 불꽃은 0.9초라 시각에 1.45를 곱해 맞춘다. 시각은 스킬이 아니라 재질이 정하므로 두 길이를 바꾸면 함께 고친다.
	const TCHAR* Shed = TEXT("float u = r.x*.48, y = t-u;\n");
	Keep(TEXT("Shear"), MakeSwarm(TEXT("M_VfxShear"), false, *(FString(Shed) + TEXT(
		"float n = floor(r.y*2.99), g = 1.-pow(1.-saturate(u*1.815),1.8), a = n*2.35-g*(7.4-.5*n)+.10*r.z, d = (n < 1. ? 246. : n < 2. ? 200. : 280.)*(.92+.14*g);\n"
		"y = max(y-e*(.034+.06*r.w),0.); float far = (1.-exp2(-6.*y))*(70.+210.*r.z);\n"
		"p = float3(cos(a)*d+(sin(a)+cos(a)*.38)*far,sin(a)*d+(sin(a)*.38-cos(a))*far,-14.+22.*n+20.*sin(a+n*1.7)+far*.30*r.w-190.*y*y);")),
		*(FString(Shed) + TEXT("w = (.8+1.5*pow(r.w,3.))*step(.001,y)*(1.-smoothstep(.14,.42,y))*(.72+.28*sin(t*70.+r.x*40.)); h = w*2.4;")), *Splinter, BLEND_AlphaComposite, Streaks));
	// 치명타에 맞은 몸에서 위로 솟는 속이 찬 흰 조각들. 크기가 고르지 않고 깜박이며, 솟던 힘을 잃으면 떨어진다(나이트 크로우의 치명타).
	Keep(TEXT("Fount"), MakeSwarm(TEXT("M_VfxFount"), false, TEXT(
		"float a = r.x*6.2832, c = .05+.36*r.y*r.y, y = max(t*1.2-e*(.028+.045*r.w)-.05*r.y,0.);\n"
		"p = normalize(float3(cos(a)*c+.18,sin(a)*c,1.))*(1.-exp2(-5.*y))*(130.+330.*r.z); p.z -= 240.*y*y;"),
		TEXT("w = (id < 46. ? 1.+4.6*pow(r.w,3.) : 0.)*(1.-.85*t)*(.72+.28*sin(t*70.+r.x*40.)); h = w*2.4;"), *Splinter, BLEND_AlphaComposite, Streaks));
	// 벤 자리에서 튀는 피. 어둡고 젖은 방울이 길게 늘어졌다가 떨어진다. 빛나는 불티와 섞이지 않게 스스로 빛나지 않는다.
	Keep(TEXT("Gore"), MakeSwarm(TEXT("M_VfxGore"), false, TEXT(
		"float a = r.x*6.2832, c = .08+.62*r.y*r.y, y = max(t*1.2-e*(.030+.055*r.w)-.10*r.w*r.y,0.);\n"
		"float g = (1.-exp2(-3.4*y))*(60.+330.*r.z);\n"
		"p = normalize(float3(1.,cos(a)*c,sin(a)*c+.22))*g; p.z = max(p.z-330.*y*y*(.6+r.w),-70.);"),
		TEXT("w = (1.5+6.*pow(r.w,4.))*(1.-t*t*t); h = w*.6;"), *Finish(TEXT(
		"float x = s*2.-1., lens = sqrt(saturate(1.-x*x))*(.35+.65*s), y = abs(v)/max(lens,.04), body = 1.-smoothstep(.72,1.,y);\n"
		"float gloss = exp2(-9.*(pow(v/max(lens,.04)+.30,2.)+pow((x-.35)*.8,2.)));\n"
		"return Power*body*half4(float3(.150,.0075,.0052)*(.45+.75*y)+gloss*float3(.26,.15,.13),.94);"), TEXT("half4"),
		FString(TEXT("half dim_ = ")) + ExposureRegain + TEXT(";\nreturn half4(lit_.rgb*sqrt(dim_),lit_.a);")), BLEND_AlphaComposite, Streaks));
	// 칼이 지나간 쪽으로 왕관처럼 솟았다 떨어지는 핏줄기. 굵기가 제각각이고 휘며, 벤 자리만 달아 있고 줄기는 검붉은 속에 젖은 빛 한 줄이 흐른다.
	// 옆으로 눕힌 칼을 따르면 층의 Z가 아래를 볼 수 있어 솟는 쪽은 세계의 위로 잡는다.
	Keep(TEXT("Crown"), MakeSwarm(TEXT("M_VfxCrown"), true, *(FString(TEXT(
		"p = 0.; float a = (r.x-.5)*3.2, c = .5+.9*r.y, y = max(t*1.3-e*(.17+.19*r.w)-r.z*.04,0.), g = 1.-exp2(-4.8*y);\n"
		"float3 F = TransformLocalVectorToWorld(Parameters,float3(1.,0.,0.)); F = normalize(float3(F.xy+.0001,0.)); float3 L = float3(-F.y,F.x,0.);\n"
		"float3 o = (F*cos(a)*c+L*sin(a)*c+float3(0.,0.,.55+1.25*r.z*r.z))*g*(150.+220.*r.w*r.w);\n"
		"o += (L*sin(e*5.+r.x*40.)+F*cos(e*4.+r.y*40.))*16.*g*e; o.z = max(o.z-380.*y*y,-88.);\n")) + Axes),
		TEXT("w = (1.7+11.*pow(1.-r.w,3.))*(.35+.65*abs(sin(s*(5.+7.*r.y)+r.x*20.)))*pow(saturate(1.-s),.5)*smoothstep(0.,.10,s)*smoothstep(0.,.04,t)*(1.-smoothstep(.70,1.,t));"), *Tone(TEXT(
		"float3 k_ = tex(float2(s*.55-t*.8+r.x,v*.08+r.y)); float body = smoothstep(0.,.30,1.-v*v)*smoothstep(t*1.1-.35,t*1.1-.15,k_.g*.6+k_.b*.5);\n"
		"return Power*body*float2(exp2(-26.*(v-.25)*(v-.25))*(.30+.9*k_.g)*(.20+1.1*exp2(-5.*s-5.*t))+.05,.94);")), BLEND_AlphaComposite, Streaks));
	// 몸 둘레에서 감겨 올라가는 빛 알갱이.
	Keep(TEXT("Rise"), MakeSwarm(TEXT("M_VfxRise"), false, TEXT(
		"float y = saturate((t-r.z*.5)*2.)-e*.03, a = r.x*6.2832+y*(1.2+2.4*r.y), d = (30.+120.*r.w)*(1.-.4*y);\n"
		"p = float3(cos(a)*d,sin(a)*d,-94.+(110.+230.*r.y)*y);"),
		TEXT("float y = saturate((t-r.z*.5)*2.); w = (3.+8.*r.w*r.w)*sin(3.1416*y); h = w*1.5;"), Glint));
	// 둘레에서 가운데로 빨려 드는 빛.
	Keep(TEXT("Gather"), MakeSwarm(TEXT("M_VfxGather"), false, TEXT(
		"float y = saturate(frac(t*1.9+r.z)-e*.10), left = pow(1.-y,1.5), a = r.x*6.2832+y*3., z = r.y*2.-1., c = sqrt(1.-z*z);\n"
		"p = float3(cos(a)*c,sin(a)*c,z*.8)*(90.+150.*r.w)*left;"),
		TEXT("float y = frac(t*1.9+r.z); w = (.7+.9*r.y*r.y)*smoothstep(0.,.25,y)*(1.-smoothstep(.93,1.,y)); h = w*(5.+9.*y);"), Spark));
	// 흔들리며 솟는 불꽃 덩이.
	// 시전하는 동안 두르는 불(Kindle)은 같은 불꽃을 몸 뒤로 물린다. 앞에 두면 1초 가까이 시전자가 불빛에 묻힌다.
	for (const bool bHeld : { false, true })
	{
		Keep(bHeld ? TEXT("Kindle") : TEXT("Flame"), MakeSwarm(bHeld ? TEXT("M_VfxKindle") : TEXT("M_VfxFlame"), false, *(FString(TEXT(
			"float y = saturate((t-r.z*.55)*2.2), a = r.x*6.2832+.7*sin(y*4.+r.w*6.), d = (24.+92.*r.y)*(1.-.45*y);\n"
			"p = float3(cos(a)*d,sin(a)*d,-92.+(110.+190.*r.w)*pow(y,1.3)-e*14.);")) + (bHeld ? FString(TEXT("float3 o = ResolvedView.ViewForward*105.;\n")) + Axes : FString())),
			TEXT("float y = saturate((t-r.z*.55)*2.2); w = (id < 44. ? 1. : 0.)*(26.+30.*r.w)*smoothstep(0.,.12,y)*(1.-y*.45)*step(y,.999); h = w*1.25;"), *(TEXT(
			"float y = saturate((t-r.z*.55)*2.2), f = 1.+y*22.;\n") + Frame + TEXT(
			"float fire = saturate(S.r*1.3*(1.15-y)), core = smoothstep(.5,1.,fire);\n"
			"half peak = max(Tint.r,max(Tint.g,Tint.b)); half3 hue = Tint/max(peak,.001);\n"
			"return Power*float4(peak*.1667*(hue*hue*fire*1.4+hue*fire*smoothstep(.3,.9,fire)*2.6+max(pow(hue,1.3),.12)*core*core*26.),S.b*(1.-y)*.55);")), BLEND_AlphaComposite, FluidBlast, 30.f));
	}
	// 땅에 뿌리를 두고 솟는 불길. 갈래 사이로 몸이 보이고, 밑동만 하얗게 달았다가 끝에서부터 뜯기며 꺼진다. 둥근 섬광으로는 불이 타오르는 모양이 나오지 않는다.
	Keep(TEXT("Pyre"), MakeSwarm(TEXT("M_VfxPyre"), true, TEXT(
		"float a = r.x*6.2832, d = 20.+112.*sqrt(r.y), up = 1.-pow(1.-saturate(t*7.),2.), tall = (230.+250.*r.z)*(1.-.5*r.y)*up*(1.-.45*t);\n"
		"p = float3(cos(a)*d*(1.-.32*e)+20.*e*sin(e*5.-t*24.+r.w*20.),sin(a)*d*(1.-.32*e)+20.*e*cos(e*4.3-t*21.+r.x*20.),-98.+tall*e);"),
		TEXT("w = (id < 20. ? 1. : 0.)*(34.+38.*r.w)*smoothstep(0.,.03,t);"), *Tone(TEXT(
		"float3 k_ = tex(float2(s*.40-t*2.3+r.x,v*.15+r.y)), n_ = tex(float2(s*.75-t*3.6+r.z,v*.30+r.w));\n"
		// 밑동도 오므린다. 땅에서 최대 폭으로 시작하면 아래가 자로 자른 듯 네모나다.
		"float side = v+.55*s*sin(s*8.-t*24.+r.x*20.)+(n_.r-.3)*.5*s, wide = pow(max(1.-s,.01),1.2)*(.18+.82*smoothstep(0.,.20,s));\n"
		"float body = saturate(1.-side*side/max(wide*wide,.0004)), lick = k_.b*.6+n_.g*.6-.5;\n"
		"float burn = body*(1.05-.55*s)+lick*1.25-.9*smoothstep(.30,1.,t);\n"
		"float root = (1.-s)*(1.-s)*(.55+.45*smoothstep(0.,.12,s)), heat = smoothstep(.28,.80,burn)*(.22+.55*root)+smoothstep(.62,1.05,burn)*root*(.25+1.5*exp2(-9.*t));\n"
		"return Power*float2(heat,smoothstep(.10,.55,burn)*.55*(1.-.6*s));")), BLEND_AlphaComposite, Streaks));
	// 비단이 접히듯 너울거리며 오르는 빛. 접힌 자리의 한쪽만 날카롭게 밝고 나머지는 옅어 뒤가 비친다.
	Keep(TEXT("Wisp"), MakeSwarm(TEXT("M_VfxWisp"), true, TEXT(
		"float a = r.x*6.2832+.7*sin(e*2.6+t*3.+r.w*9.), d = (16.+52.*r.y)*(1.+.6*e*e);\n"
		"p = float3(cos(a)*d+18.*e*sin(e*5.-t*7.+r.w*20.),sin(a)*d+18.*e*cos(e*4.6-t*6.+r.z*20.),-98.+(190.+130.*r.z)*e*(1.-pow(1.-saturate(t*4.),2.))+46.*t);"),
		TEXT("w = (id < 11. ? 1. : 0.)*(22.+30.*r.w)*smoothstep(0.,.05,t)*(1.-smoothstep(.72,1.,t+.2*r.y-.1));"), *Tone(TEXT(
		"float3 k_ = tex(float2(s*.22-t*.42+r.x,v*.09+r.y)), n_ = tex(float2(s*.38-t*.70+r.z,v*.17+r.w));\n"
		"float n = (k_.b*.6+n_.b*.4)*3.4+v*.35, fold = frac(n), ridge = smoothstep(0.,.05,fold)*exp2(-6.5*fold);\n"
		"float soft = pow(saturate(1.-v*v),1.3)*smoothstep(0.,.10,s)*pow(saturate(1.-s),.7);\n"
		"return Power*soft*float2((ridge*.95+.06+ridge*ridge*exp2(-9.*t)*1.2)*(1.-.5*t),.10+.18*k_.b);")), BLEND_AlphaComposite, Streaks));
	// 땅을 따라 밀려나는 먼지와 연기.
	Keep(TEXT("Dust"), MakeSwarm(TEXT("M_VfxDust"), false, TEXT(
		"float y = 1.-pow(1.-t,2.8), a = (id+r.x*2.2)*.3491, d = (24.+128.*y)*(.06+1.02*sqrt(r.y));\n"
		"p = float3(cos(a)*d,sin(a)*d,-84.+(16.+50.*r.z)*y);"),
		*(TEXT("w = (id < 18. ? 1. : 0.)*(40.+40.*r.w)*(.55+.90*t); h = w*.76; float f = 15.+t*46.;\n") + SmokeCell + Tight), *(Cells + Softly(TEXT("15.+Phase*46.")) + TEXT("half regain = ") + ExposureRegain + TEXT(";\n"
		"half a = cut_*S.b*S.b*Cell.w;\n"
		"return Power*half4(Tint*a*(.10+1.05*S.g)*sqrt(regain),a);")), BLEND_AlphaComposite, FluidSmoke, 60.f,
		*(TEXT("float f = 15.+t*46.;\n") + SmokeCell + Snug + TEXT("cell = float4(q,frac(f),pow(1.-t,1.3)*(.44+.32*r.w)*smoothstep(0.,.05,t));"))));
	// 큰 것이 땅을 내려찍은 자리에서 사방으로 밀려나는 흙먼지 담. 낮게 깔려 구르다가 가라앉는다.
	Keep(TEXT("Billow"), MakeSwarm(TEXT("M_VfxBillow"), false, TEXT(
		"float y = 1.-pow(1.-t,3.4), a = (id+r.x*2.2)*.3491, d = (26.+118.*y)*(.36+.80*sqrt(r.y));\n"
		"p = float3(cos(a)*d,sin(a)*d,-80.+(8.+52.*r.z)*y-10.*t*t);"),
		*(TEXT("w = (id < 18. ? 1. : 0.)*(40.+38.*r.w)*(.50+.95*(1.-pow(1.-t,2.4))); h = w*.72; float f = 16.+t*44.;\n") + SmokeCell + Tight), *(Cells + Softly(TEXT("16.+Phase*44.")) + TEXT("half regain = ") + ExposureRegain + TEXT(";\n"
		"half a = cut_*S.b*S.b*Cell.w, lit = smoothstep(.08,.80,S.g);\n"
		"return Power*half4(Tint*a*(.10+.86*lit+.9*lit*exp2(-12.*Phase))*sqrt(regain),a);")), BLEND_AlphaComposite, FluidSmoke, 60.f,
		*(TEXT("float f = 16.+t*44.;\n") + SmokeCell + Snug + TEXT("cell = float4(q,frac(f),pow(1.-t,1.3)*(.46+.34*r.w)*smoothstep(0.,.03,t));"))));
	// 맞은 몸 둘레에 배어 남는 색 안개. 맞은 순간만 속이 달고, 어두운 덩이로 1초쯤 떠돌다 풀린다.
	Keep(TEXT("Miasma"), MakeSwarm(TEXT("M_VfxMiasma"), false, TEXT(
		"float y = 1.-pow(1.-t,3.), a = r.x*6.2832+t*(r.y-.5)*1.8, d = (24.+78.*r.y)*(.35+.65*y);\n"
		"p = float3(cos(a)*d,sin(a)*d,-62.+120.*r.z+44.*t);"),
		*(TEXT("w = (id < 11. ? 1. : 0.)*(56.+48.*r.w)*(.50+.62*(1.-pow(1.-t,3.))); h = w; float f = 18.+t*42.;\n") + SmokeCell + Tight), *(Cells + Softly(TEXT("18.+Phase*42.")) + TEXT(
		// 부드러운 덩이를 그대로 겹치면 풀밭에 물감을 칠한 얼룩이 된다. 옅은 곳부터 갈라지며 풀리고, 속은 어둡고 마루만 밝다.
		"half a = cut_*smoothstep(.10+.55*Phase,.58+.40*Phase,S.b)*Cell.w, lit = smoothstep(.10,.80,S.g);\n"
		"half3 hue = Tint/max(max(Tint.r,Tint.g),Tint.b);\n"
		"return Power*half4(Tint*a*(hue*hue*(.003+.060*lit*lit)+hue*.42*lit*exp2(-9.*Phase)),a*.46);")), BLEND_AlphaComposite, FluidSmoke, 60.f,
		*(TEXT("float f = 18.+t*42.;\n") + SmokeCell + Snug + TEXT("cell = float4(q,frac(f),(1.-smoothstep(.22,1.,t))*(.40+.30*r.w)*smoothstep(0.,.05,t));"))));
	// 204 얼음이 깨지며 터지는 서리 가루. 흰 덩이가 한 번에 부풀어 땅으로 흘러내리고, 속으로 곧은 빛살이 비친다.
	Keep(TEXT("Rime"), MakeSwarm(TEXT("M_VfxRime"), false, TEXT(
		"float y = 1.-pow(1.-t,5.), a = r.x*6.2832, d = sqrt((id+.5)/20.)*(40.+210.*y)*(.8+.3*r.y);\n"
		"p = float3(cos(a)*d,sin(a)*d,-60.+(20.+120.*r.z*(1.-(id+.5)/26.))*y-50.*t*t);"),
		*(TEXT("w = (id < 20. ? 1. : 0.)*(105.+75.*r.w)*(.42+.80*(1.-pow(1.-t,3.))); h = w*.86; float f = 26.+t*34.;\n") + SmokeCell + Tight), *(Cells + Softly(TEXT("26.+Phase*34.")) + TEXT(
		"half a = cut_*S.b*S.b*(1.25-.25*S.b)*Cell.w, lit = smoothstep(.10,.80,S.g);\n"
		"return Power*half4(lerp(half3(.05,.11,.20),Tint*half3(.62,.86,1.05),lit)*a*.72*(1.+2.2*exp2(-9.*Phase)*lit),a*.62);")), BLEND_AlphaComposite, FluidSmoke, 90.f,
		*(TEXT("float f = 26.+t*34.;\n") + SmokeCell + Snug + TEXT("cell = float4(q,frac(f),pow(saturate(1.-t*1.04),1.5)*(.34+.30*r.w)*smoothstep(0.,.03,t));"))));
	// 깨진 얼음의 가루. 둘레에 흩뿌려져 천천히 가라앉으며 저마다 다른 때에 번쩍인다. 연기 대신 이 반짝임이 끝까지 남는다.
	Keep(TEXT("Glitter"), MakeSwarm(TEXT("M_VfxGlitter"), false, TEXT(
		"float a = r.x*6.2832+t*.35, d = 420.*sqrt(r.y)*(1.-.72*exp2(-9.*t));\n"
		"p = float3(cos(a)*d,sin(a)*d,-80.+(40.+190.*r.z)*(1.-exp2(-10.*t))-95.*t*t);"),
		TEXT("float wink = pow(saturate(.5+.5*sin(t*(24.+26.*r.w)+r.x*40.)),5.); w = (2.+5.*r.w*r.w)*(.25+1.1*wink)*smoothstep(0.,.02,t)*(1.-smoothstep(.72,1.,t+.2*r.z-.1)); h = w*(1.+.8*r.y);"), Glint));
	// 휘돌며 날리는 잎과 깃털.
	Keep(TEXT("Leaf"), MakeSwarm(TEXT("M_VfxLeaf"), false, TEXT(
		"float y = 1.-pow(1.-t,2.), a = r.x*6.2832+(1.6+1.8*r.w)*y-e*.10, d = 25.+(70.+180.*r.y)*y;\n"
		"p = float3(cos(a)*d,sin(a)*d,-60.+(40.+190.*r.z)*y-70.*t*t+12.*sin(t*9.+r.w*20.)-e*7.*(r.y-.5));"),
		TEXT("float turn = .25+.75*abs(cos(t*8.+r.z*20.)); w = (id < 90. ? 1. : 0.)*(2.2+3.*r.w)*turn*(1.-t*t*t); h = (4.6+6.*r.w);"), TEXT(
		"float x = s*2.-1., half_ = (1.-x*x)*(1.-.35*x);\n"
		"float in_ = smoothstep(0.,.18,half_-abs(v)), rib = exp2(-60.*v*v)*in_;\n"
		// 한쪽 날은 그늘지고, 잎맥과 가장자리만 빛난다. 다섯에 하나는 빛을 받아 반짝인다.
		"float side = v > 0. ? 1. : .30, rim = in_*(1.-smoothstep(.10,.42,half_-abs(v)));\n"
		"float barb = .72+.28*sin(x*34.-abs(v)*16.), wink = step(.8,r.z)*pow(abs(cos(t*8.+r.z*20.)),6.);\n"
		"return Power*float4(Tint*in_*(side*barb*(.13+.16*r.x)+rim*.22+.9*wink)+rib*(Tint*.30+.12),in_*.9);"), BLEND_AlphaComposite));
	// 줄기를 꺾거나 나무를 친 자리에서 흩어지는 잎 몇 장. 빛나지 않는 풀빛이고, 솟았다가 좌우로 흔들리며 떨어진다. 스킬의 Leaf는 빛을 내며 고리로 돌므로 손놀림에는 쓰지 않는다.
	Keep(TEXT("Sprig"), MakeSwarm(TEXT("M_VfxSprig"), false, TEXT(
		"float a = r.x*6.2832, y = 1.-exp2(-6.*t), d = 5.+(16.+62.*r.y)*y, sway = 11.*t;\n"
		"p = float3(cos(a)*d+sway*sin(t*8.+r.w*20.),sin(a)*d+sway*cos(t*7.+r.z*20.),(18.+74.*r.z)*y-(105.+70.*r.w)*t*t);"),
		TEXT("w = (id < 34. ? 1. : 0.)*(7.+7.5*r.w)*(1.-smoothstep(.82,1.,t)); h = w;"), *(FString(TEXT("float regain = ")) + ExposureRegain + TEXT(";\n"
		// 잎마다 제 방향으로 돌며 뒤집힌다. 모두 곧추서 있으면 쌀알이 떨어지는 것으로 보인다.
		"float o = r.x*6.2832+(r.z-.5)*13.*t, turn = .26+.74*abs(cos(t*9.+r.z*20.)); float2 q = float2((s*2.-1.)*cos(o)-v*sin(o),(s*2.-1.)*sin(o)+v*cos(o)); float x = q.x; v = q.y*2.3/turn;\n"
		"float half_ = saturate(1.-x*x)*(1.-.35*x), in_ = smoothstep(0.,.18,half_-abs(v)), rib = exp2(-60.*v*v)*in_;\n"
		"float side = v > 0. ? 1. : .45, rim = in_*(1.-smoothstep(.10,.42,half_-abs(v)));\n"
		"return Power*float4(Tint*sqrt(regain)*(in_*side*(.42+.75*r.x)+rim*.35+rib*.4),in_*.96);")), BLEND_AlphaComposite));
	// 도끼가 문 자리에서 치는 사람 쪽으로 튀는 가는 나뭇조각.
	Keep(TEXT("Chip"), MakeSwarm(TEXT("M_VfxChip"), false, TEXT(
		"float a = 3.1416+(r.x-.5)*3.4, d = (22.+150.*r.y)*t; p = float3(cos(a)*d,sin(a)*d,max((50.+230.*r.z)*t-(330.+120.*r.w)*t*t,-70.));"),
		TEXT("w = (id < 34. ? 1. : 0.)*(3.+7.*r.w*r.w)*(1.-smoothstep(.78,1.,t)); h = w;"), *(FString(TEXT("float regain = ")) + ExposureRegain + TEXT(";\n"
		"float x = s*2.-1., turn = t*(9.+14.*r.y)+r.x*6.; float2 q = float2(x*cos(turn)-v*sin(turn),x*sin(turn)+v*cos(turn)); q.y *= 3.4+2.6*r.z;\n"
		"float in_ = 1.-smoothstep(.80,.96,max(abs(q.x)+.18*abs(q.y),abs(q.y)));\n"
		"return Power*float4(Tint*sqrt(regain)*in_*((q.y > 0. ? 1. : .5)*(.75+.5*r.x)+.25*sin(q.y*9.)*.4),in_*.96);")), BLEND_AlphaComposite));
	// 포물선으로 튀는 돌과 얼음 조각.
	// 204 가시가 깨지고 땅에 흩어진 얼음 부스러기. 제자리에 누워 푸르게 빛나다가 하나씩 녹는다.
	Keep(TEXT("Crumb"), MakeSwarm(TEXT("M_VfxCrumb"), false, TEXT(
		"float a = r.x*6.2832, y = 1.-exp2(-12.*t), d = 30.+470.*sqrt(r.y)*y, b = r.z*6.2832, l = 4.+11.*r.w*r.w;\n"
		"p = float3(cos(a)*d+cos(b)*l*(e-.5),sin(a)*d+sin(b)*l*(e-.5),-86.+(60.+90.*r.z)*(1.-y)*y*4.*r.w);"),
		TEXT("float gone = .35+.55*frac(r.w*7.7); w = (id < 90. ? 1. : 0.)*(1.6+3.6*r.w*r.w)*(1.-smoothstep(gone,gone+.10,t)); h = w*.4;"), TEXT(
		"float x = s*2.-1., k = max(abs(v)*(1.+.6*x*sign(r.z-.5)),abs(x)*1.02+.35*abs(v)), in_ = 1.-smoothstep(.72,.96,k);\n"
		"float beat = .6+.4*sin(t*23.+r.x*40.), core = exp2(-5.*k*k);\n"
		"return Power*float4(Tint*(in_*(.12+.20*beat)+core*.30*beat)+core*core*beat*.35,in_*.55);"), BLEND_AlphaComposite));
	Keep(TEXT("Shard"), MakeSwarm(TEXT("M_VfxShard"), false, TEXT(
		"float a = r.x*6.2832, y = max(t-e*.012,0.), d = 20.+(60.+190.*r.y)*y;\n"
		"p = float3(cos(a)*d,sin(a)*d,-94.+(260.+420.*r.z)*y-(420.+300.*r.z)*y*y);"),
		TEXT("w = (id < 72. ? 1. : 0.)*(1.8+4.8*r.w*r.w)*(1.-smoothstep(.8,1.,t)); h = w*(.9+.5*r.x);"), *(FString(TEXT("float regain = ")) + ExposureRegain + TEXT(";\n"
		"float x = s*2.-1., turn = t*(6.+10.*r.y)+r.x*6.; float2 q = float2(x*cos(turn)-v*sin(turn),x*sin(turn)+v*cos(turn));\n"
		"float k = max(abs(q.x)*(1.15+.5*r.x),max(abs(q.y+.35*q.x)*1.2,abs(q.y-.55*q.x)*(1.1+.4*r.z)));\n"
		"float in_ = 1.-smoothstep(.86,.98,k);\n"
		"float face = q.y+q.x*.6 > 0. ? 1. : .38;\n"
		"float rim = smoothstep(.55,.9,k)*in_;\n"
		// 노출이 내려간 눈밭과 사막에서 숯덩이로 보이지 않게 그만큼 밝힌다.
		"return Power*in_*float4(Tint*regain*(.22*face+(.24*face+.4*rim)*exp2(-7.*t)),.95);")), BLEND_AlphaComposite));
	// 가운데에서 사방으로 갈라지는 번개.
	const TCHAR* Bolt = TEXT("float beat = floor(t*13.), on = step(.42,frac(sin((id < 7. ? id : fmod(id,7.))*7.13+beat*3.71)*413.7));\n"
		"float thread = exp2(-90.*v*v), glow = exp2(-5.*v*v)*(1.-v*v), ends_ = smoothstep(0.,.06,s)*(1.-smoothstep(.75,1.,s));\n"
		"return Power*on*ends_*(Tint*(glow*glow*.34+thread*1.5)+thread*2.8);");
	// 가운데에서 뻗는 굵은 번개 일곱과 거기서 갈라지는 가지. 뿌리가 굵고 끝은 가늘며, 1초에 스무 번쯤 새 길로 바뀐다.
	Keep(TEXT("Lightning"), MakeSwarm(TEXT("M_VfxLightning"), true, TEXT(
		"float beat = floor(t*8.), stem = (id < 7. ? id : fmod(id,7.)), luck = frac(sin(stem*12.9898+beat*3.1+1.7)*43758.5), u = (id < 7. ? e : .20+.55*r.y), n1 = floor(u*14.+.5);\n"
		// 큰 굽이에 잔 꺾임을 얹는다. 고르게 꺾으면 톱니나 글자 W로 보인다.
		"float i_ = floor(u*4.); float2 k0 = frac(sin(float2(i_*17.3+stem*3.1+beat*5.7,i_*29.1+stem*7.7+beat*11.3))*417.31)-.5, k1 = frac(sin(float2((i_+1.)*17.3+stem*3.1+beat*5.7,(i_+1.)*29.1+stem*7.7+beat*11.3))*417.31)-.5;\n"
		"float2 j1 = lerp(k0,k1,u*4.-i_)*1.5+(frac(sin(float2(n1*41.3+stem*3.1+beat*5.7,n1*59.1+stem*7.7+beat*11.3))*417.31)-.5)*.5;\n"
		"float a = stem*.8976+luck*.7+beat*.5; float3 d = normalize(float3(cos(a),sin(a),luck*.8-.15)), c = float3(-d.y,d.x,0.), up = float3(0.,0.,1.);\n"
		"p = d*u*(130.+90.*frac(luck*7.3))+(c*j1.x+up*j1.y)*44.*smoothstep(0.,.3,u);\n"
		"if (id >= 7.) { float n2 = floor(e*8.+.5), b = a+(r.x < .5 ? -1. : 1.)*(.45+.6*r.w); float2 j2 = frac(sin(float2(n2*13.7+id*5.3+beat*7.1,n2*23.9+id*2.9+beat*3.7))*417.31)-.5;\n"
		"p += float3(cos(b),sin(b),d.z+.5*(r.z-.4))*e*(38.+52.*r.w)+(c*j2.x+up*j2.y)*20.*smoothstep(0.,.2,e); }"),
		TEXT("w = (id < 7. ? 13.*pow(1.-s*.86,1.4) : 5.5*(1.-s*.8));"), Bolt));
	// 띠 하나가 여러 올로 갈라져 흐른다. 가운데만 희고 양 끝은 풀린다.
	const FString Silk = Tone(TEXT("float3 k_ = tex(float2(s*.50-t*1.2+r.x,v*.055+r.y));\n"
		"float taper = sin(3.1416*s), soft = saturate(1.-v*v);\n"
		"return Power*taper*soft*float2(k_.r*1.05+k_.g*k_.g*.45+exp2(-90.*v*v)*taper*.28,.35*k_.g);"));
	// 땅에서 일어난 물살이 반 바퀴 감기며 지팡이로 빨려 오른다. 제자리에서 길게 돌면 몸을 두른 고리로 보인다.
	Keep(TEXT("Vortex"), MakeSwarm(TEXT("M_VfxVortex"), true, TEXT(
		"float y = saturate(frac(ResolvedView.GameTime*(.75+.45*r.w)+r.z)*1.2-e*.2), go = y*y, a = r.x*6.2832-go*(2.6+1.2*r.w), d = (70.+165.*r.y)*(1.-go)+6.;\n"
		"p = float3(cos(a)*d+48.*go,sin(a)*d,-86.+(118.+26.*r.y)*pow(y,2.6)+10.*sin(a*3.+r.w*6.)*(1.-y));"),
		TEXT("float y = frac(ResolvedView.GameTime*(.75+.45*r.w)+r.z); w = (3.5+9.*r.w*r.w)*smoothstep(0.,.12,y)*(1.-smoothstep(.80,.98,y));"), *Silk, BLEND_AlphaComposite, Streaks));
	// 104 칼바람 올이 저마다 다른 높이와 반지름을 돌며 위로 벌어진다. 앞날만 희고 몸통은 짙은 흙바람이라 닫힌 고리나 벽으로 보이지 않는다.
	Keep(TEXT("Gyre"), MakeSwarm(TEXT("M_VfxGyre"), true, TEXT(
		"float g = 1.-pow(1.-t,1.7), a = r.x*6.2832-g*(9.+5.*(1.-r.z))+e*(.9+1.5*r.y), d = (54.+250.*pow(r.z,.8)*(.55+.45*g)+40.*(r.w-.5))*(1.+.10*e);\n"
		"p = float3(cos(a)*d,sin(a)*d,-84.+(90.+380.*g)*pow(r.z,1.15)+22.*sin(a*2.+r.w*6.));"),
		TEXT("w = (12.+58.*r.w*r.w)*(.6+.8*r.z)*smoothstep(0.,.06,t)*(1.-smoothstep(.62,1.,t))*(1.-.5*s);"), *Tone(TEXT(
		"float3 k_ = tex(float2(s*.42+t*.9+r.x,v*.10+r.y)), b_ = tex(float2(s*.22+t*.5+r.y,v*.22+r.x)); float soft = saturate(1.-v*v), tip = smoothstep(0.,.05,s)*pow(1.-s,1.2), eat = smoothstep(t*1.2-.5,t*1.2-.1,k_.g*.6+b_.b*.6);\n"
		"return Power*soft*tip*eat*float2(exp2(-60.*pow(v-.45,2.))*(.35+1.2*k_.r)*(1.-.5*s)+k_.g*k_.g*.42+k_.r*k_.r*.25,(.20+.80*b_.b*b_.b+.35*k_.g)*.80);")), BLEND_AlphaComposite, Streaks));
	// 104 휘두른 날이 남기는 넓은 칼바람. 바깥 날은 희게 타고 안쪽은 결을 따라 뜯긴 채 검붉게 비친다. 머리와 꼬리가 있는 초승달이라 닫힌 고리가 되지 않는다.
	// Mirror를 붙여 오른쪽으로 돌리므로 V의 +쪽이 바깥이다.
	Keep(TEXT("Reap"), MakeSwarm(TEXT("M_VfxReap"), true, TEXT(
		"float g = 1.-pow(1.-saturate(t*1.25),1.8), a = id*2.35-g*(7.4-.5*id)+e*2.5, d = (id < 1. ? 168. : id < 2. ? 142. : 236.)*(.92+.14*g);\n"
		"p = float3(cos(a)*d,sin(a)*d,-14.+22.*id+20.*sin(a+id*1.7));"),
		TEXT("w = (id < 1. ? 88. : id < 2. ? 66. : id < 3. ? 50. : 0.)*smoothstep(0.,.05,t);"), *Tone(TEXT(
		"float o = v*.5+.5; float3 k_ = tex(float2(s*.45-t*.7+r.x,o*.30+r.y)), n_ = tex(float2(s*.6-t*.4+r.z,o*.55+r.w));\n"
		"float lead = saturate(1.-s/.30), tail = saturate((s-.30)/.70), torn = .02+.90*lead*lead+.80*tail*sqrt(tail)*(.35+1.5*k_.g)+.9*smoothstep(.55,1.,s)+.12*k_.r+.55*saturate(t*1.6-.55), tip = smoothstep(0.,.16,s), sheet = smoothstep(torn,torn+.12,o)*smoothstep(1.,.95,o)*smoothstep(tip*.60,tip*.60-.06,abs(o-.90)-.012);\n"
		"float eat = smoothstep(t*1.5-.62,t*1.5-.35,n_.b*.30+.42*(1.-s)+.28*o), glow = .07+.62*exp2(-4.2*t)+1.5*exp2(-22.*(s-.26)*(s-.26)-4.6*t);\n"
		"float edge = exp2(-pow((o-.94+.05*(1.-tip))*34.,2.))*pow(1.-s,2.)*smoothstep(0.,.05,s);\n"
		"return Power*eat*float2(sheet*((.25+.75*o)*(.30+.80*k_.g)*glow+edge*(.34+.90*exp2(-4.*t))),sheet*(.42+.55*k_.g));")), BLEND_AlphaComposite, Streaks));
	// 땅을 뚫고 나와 가운데로 말리는 덩굴. 굵은 줄기 아홉과 가는 덩굴손이 땅속에서 시작해 끝으로 갈수록 가늘어지고 가시가 돋는다.
	// 껍질은 어둡고, 갈라진 틈에서만 수액이 밑동에서 끝으로 맥박처럼 흐른다. 가운데에 선을 켜 두면 네온관이나 국수로 보인다.
	Keep(TEXT("Vine"), MakeSwarm(TEXT("M_VfxVine"), true, TEXT(
		"float y = saturate(e)*(1.-pow(1.-saturate(t*3.2-r.z*.35),3.)), a = (id < 9. ? id*.698+r.x*.6 : r.x*6.2832)+y*(1.9+2.*r.w), d = 84.*pow(1.-y,1.5)+30.+(id < 9. ? 9. : 20.)*sin(y*(8.+5.*r.z)+r.y*6.);\n"
		"p = float3(cos(a)*d,sin(a)*d,-112.+(150.+100.*r.y)*y);"),
		TEXT("float slim = pow(saturate(1.-s),.8); w = ((id < 9. ? 15.*slim : id < 19. ? 4.6*slim : 0.)+(id < 19. ? 1.2 : 0.)+(id < 9. ? 8.*slim*pow(abs(sin(s*17.+r.x*9.)),18.) : 0.))*smoothstep(0.,.08,t);"), *(FString(TEXT(
		"float3 k_ = Texture2DSample(Noise,NoiseSampler,float2(s*1.5+r.x,v*.20+r.y)).rgb, n_ = Texture2DSample(Noise,NoiseSampler,float2(s*3.1+r.z,v*.34+r.w)).rgb;\n"
		"float edge = 1.-smoothstep(.70,.96,abs(v)), round_ = sqrt(saturate(1.-v*v)), top = saturate(.42-.80*v)*round_;\n"
		"float beat = exp2(-190.*pow(frac(s*.8-t*2.3+r.y*.25)-.5,2.))*(1.-.5*t)*(1.-smoothstep(.70,.95,s)), gap = pow(saturate(k_.r*1.4+n_.r*.8-.22),1.4)*smoothstep(.92,.20,abs(v));\n"
		"float live_ = lerp(.18,1.45,smoothstep(.30,.72,frac(r.x*7.31+r.z*3.17)));\n"
		"float3 bark = lerp(float3(.010,.013,.007),float3(.36,.35,.15),top)*(.45+1.1*k_.g)*(.70+.30*sin(s*46.+v*2.5+r.x*20.));\n"
		"float glow = gap*(.22+3.2*exp2(-6.*t)+9.*beat)*live_+9.*smoothstep(.80,1.,s)*exp2(-7.*t);\n"
		// 빛을 받는 쪽 가장자리로 숲의 빛이 흐른다. 풀과 같은 빛깔의 껍질만으로는 풀밭에 묻힌다.
		"glow += live_*smoothstep(.52,.86,-v)*(.08+2.2*exp2(-6.*t)+1.7*beat)*smoothstep(.22,.62,n_.g+.25*beat)*(.35+.65*s);\n"
		"float3 pure = pow(Tint/max(Tint.r,max(Tint.g,Tint.b)),1.7);\n"
		"return Power*edge*float4(bark+(Tint*glow+pure*min(glow*glow*8.,160.))*")) + LightRegain + TEXT(",.97);")), BLEND_AlphaComposite, Streaks));
	// 306 살이 뚫고 간 자리에 남는 연기 굴. 넓어지며 풀린다.
	Keep(TEXT("Tunnel"), MakeSwarm(TEXT("M_VfxTunnel"), true, TEXT(
		"float a = r.x*6.2832+e*1.6+t*.8, d = (10.+34.*r.y)*(.6+1.5*t)*(.55+.6*e);\n"
		"p = float3(lerp(-20.,860.,e),cos(a)*d,sin(a)*d+14.*t);"),
		TEXT("w = (id < 9. ? 1. : 0.)*(20.+26.*r.w)*(.55+.9*t)*(.6+.5*s);"), *Tone(TEXT(
		"float3 k_ = tex(float2(s*1.1-t*.35+r.x,v*.24+r.y)), n_ = tex(float2(s*.42+r.z,v*.13-t*.2+r.w));\n"
		"float body = pow(saturate(1.-v*v),1.6)*smoothstep(0.,.10,s)*(1.-smoothstep(.62,1.,s))*smoothstep(0.,.05,t);\n"
		"float left = smoothstep(t*1.15-.30,t*1.15+.12,.60*n_.b+.40*k_.b)*(1.-t*t);\n"
		"return Power*body*left*float2(.07+.34*k_.b*k_.b+.42*k_.g*k_.g*(1.-t)+.25*exp2(-14.*t),.42*n_.b);")), BLEND_AlphaComposite, Streaks));
	// 앞(+X)으로 뻗는 광선 다발.
	Keep(TEXT("Beam"), MakeSwarm(TEXT("M_VfxBeam"), true, TEXT(
		"float y = t*1.5-r.z*.3-e*.42, a = r.x*6.2832+y*5., d = (id < 3. ? 0. : 8.+36.*r.y);\n"
		"p = float3(820.*y,cos(a)*d,sin(a)*d);"),
		TEXT("float y = t*1.5-r.z*.3-s*.42; w = (id < 3. ? 24. : 4.+7.*r.w)*smoothstep(0.,.04,y)*(1.-smoothstep(.8,1.,y));"), *Silk, BLEND_AlphaComposite, Streaks));
	// 날아가는 것의 머리와 뒤로 꼬이는 꼬리. 진행도는 날아온 거리(m)다.
	Keep(TEXT("Comet"), MakeSwarm(TEXT("M_VfxComet"), true, TEXT(
		"float cool = t < 0. ? frac(-t) : 0., go = t < 0. ? floor(-t) : t, reach = min(go*95.,430.), a = r.x*6.2832-go*2.6+e*7., d = (id < 2. ? 0. : (4.+20.*r.y)*sin(3.1416*min(e*.75+.12,1.))+(8.+44.*r.z)*cool*(1.2-cool));\n"
		"p = id == 2. ? float3(105.-e*190.,0.,0.) : float3(20.-e*reach*(id < 2. ? .72 : .5+.5*r.z),cos(a)*d,sin(a)*d);"),
		TEXT("float cool = t < 0. ? frac(-t) : 0.; w = id == 2. ? (cool > 0. ? 0. : 95.) : id < 2. ? (id < 1. ? 25.*pow(1.-s,1.6)+1. : 11.*(1.-s))*(cool > 0. ? 0. : 1.) : (id < 15. ? 1. : 0.)*((2.+3.5*r.w)*(1.-s*.8)+(15.+20.*r.w)*sqrt(cool));"), *Tone(TEXT(
		// 닿은 뒤(t < 0)에는 가닥이 벌어지며 색 연기로 식는다(AMmoFxActor::Land).
		"bool wake = t < 0.; float cool = wake ? frac(-t) : 0.;\n"
		"float3 k_ = tex(float2(s*1.1+(wake ? -cool*.35 : t*.4)+r.x,v*(wake ? .22 : .06)+r.y)), n_ = tex(float2(s*.42+r.z,v*.13-cool*.2+r.w));\n"
		"float soft = saturate(1.-v*v), tip = smoothstep(0.,.05,s), fade = pow(1.-s,1.5), thread = exp2(-(id < 2. ? 10.+50.*s : 26.)*v*v);\n"
		"float body = pow(soft,1.6)*smoothstep(0.,.10,s)*(1.-smoothstep(.55,1.,s))*smoothstep(cool*1.15-.30,cool*1.15+.12,.60*n_.b+.40*k_.b)*(1.-cool*cool);\n"
		"float2 fly = tip*fade*soft*float2(id < 2. ? thread*(1.5-.6*s)+k_.r*.8+k_.g*.15 : thread*.55*(.4+k_.g),.25*k_.g);\n"
		"float2 smoke = body*float2(.06+.30*k_.b*k_.b+.40*k_.g*k_.g*(1.-cool)+.22*exp2(-16.*cool),.40*n_.b);\n"
		// 셋째 가닥은 머리의 번쩍이는 심이다. 둘레의 빛은 블룸이 만든다.
		"float g = saturate(1.-length(float2(s*2.-1.,v)));\n"
		"return Power*(id == 2. ? float2(smoothstep(.74,.82,g)*1.5+g*g*.12,smoothstep(.74,.82,g)) : wake ? smoke : fly);")), BLEND_AlphaComposite, Streaks));
	// 운석을 뒤따르는 불의 꼬리. 떨어져 온 쪽(−X, +Z)으로 늘어난다.
	Keep(TEXT("Tail"), MakeSwarm(TEXT("M_VfxTail"), false, TEXT(
		"float y = frac(r.z+t*2.4), a = r.x*6.2832+y*2.5, d = (14.+40.*r.y)*(1.-.35*y);\n"
		"p = normalize(float3(-.36,0.,1.))*(y*(190.+230.*r.w)-22.)+float3(cos(a)*d,sin(a)*d,0.);"),
		TEXT("float y = frac(r.z+t*2.4); w = (id < 56. ? 1. : 0.)*(30.+30.*r.w)*smoothstep(0.,.10,y)*(1.-.55*y); h = w*1.35;"), *(TEXT(
		"float y = frac(r.z+t*2.4), f = 2.+y*34.;\n") + Frame + TEXT(
		"float fire = saturate(S.r*(1.35-y*1.1)), core = smoothstep(.55,1.05,fire), die = 1.-smoothstep(.6,1.,y);\n"
		"return Power*die*float4(Tint/max(Tint.r,max(Tint.g,Tint.b))*(Tint*fire*.30+fire*smoothstep(.25,.85,fire)*(2.8+26.*exp2(-7.*y)))+float3(1.,.66,.30)*core*core*5.+float3(.05,.04,.038)*S.g*S.b,S.b*.62);")), BLEND_AlphaComposite, FluidBlast));
	// 맞는 순간의 섬광. 하얗게 탄 가운데에서 길이가 제각각인 가는 올이 뻗고 안쪽부터 비워진다. 십자와 별은 쓰지 않는다.
	// 가운데도 둥글면 블룸이 번져 하얀 공으로 보이므로 찢긴 모양으로 두고, 색마다 다른 곳을 읽어 스킬마다 모양이 다르다.
	const FString Needles = Tone(TEXT(
		"float2 q = float2(s*2.-1.,v); float d = length(q), a = atan2(q.y,q.x)*.159155+.5, go = 1.-pow(1.-t,3.);\n"
		"float own = frac(dot(Tint,float3(.37,.71,.13))+Salt*.137), wide = texl(float2(.17+own,a),1.).g, reach = (.26+.60*wide)*(.50+.50*go);\n"
		"float hair = texl(float2(d*.30-t*.10+own,a*2.),1.).r, rod = texl(float2(d*.20-t*.16+.4+own,a),1.).g;\n"
		"float ray = (hair*1.15+rod*rod*.75)*smoothstep(reach,reach*.2,d)*smoothstep(go*.42-.14,go*.42+.10,d)*(1.-t);\n"
		"float core = exp2(-d*d*lerp(120.,300.,go)/(.22+3.4*wide*wide+1.2*hair*hair))*pow(1.-t,2.), glow = pow(saturate(1.-d/.85),3.)*(1.-t);\n"
		"return Power*(1.-smoothstep(.70,.86,d))*float2(ray+core*1.55+glow*.15,.30*glow);"));
	// 크기에 비례해 카메라 쪽으로 당긴다. 제자리에 두면 아래쪽이 땅에 수평으로 잘린다.
	const TCHAR* Near = TEXT(
		"float3 f = ResolvedView.ViewForward;\n"
		"p = -55.*float3(dot(f,normalize(TransformLocalVectorToWorld(Parameters,float3(1.,0.,0.)))),"
		"dot(f,normalize(TransformLocalVectorToWorld(Parameters,float3(0.,1.,0.)))),dot(f,normalize(TransformLocalVectorToWorld(Parameters,float3(0.,0.,1.)))));");
	for (const TCHAR* Name : { TEXT("Flare"), TEXT("Flash") })
	{
		Keep(Name, MakeSwarm(*FString::Printf(TEXT("M_Vfx%s"), Name), false, Near, TEXT("w = id < .5 ? 100. : 0.; h = w;"), *Needles, BLEND_AlphaComposite, Streaks));
	}
	// 번쩍이는 심. 작고 윤곽이 또렷하며 아주 밝다. 둘레의 빛은 그리지 않고 화면의 블룸에 맡긴다. 부드러운 빛을 그려 넣으면 분무기로 뿌린 얼룩처럼 흐리다.
	// 엔진은 블룸을 만들기 전에 한두 픽셀짜리 밝은 점을 깜빡임으로 보고 누르므로, 심은 몇 픽셀 굵기를 지킨다.
	// 터질 때 가장 크고 밝으며, 흐려지지 않고 오그라들어 꺼진다. 층의 Y를 늘리면(Stretch) 그쪽으로 길어진다(칼이 지나간 길, 화살이 나는 길).
	for (const bool bHeld : { false, true })
	{
		Keep(bHeld ? TEXT("Swell") : TEXT("Glow"), MakeSwarm(bHeld ? TEXT("M_VfxSwell") : TEXT("M_VfxGlow"), false, TEXT("p = float3(0.,(e-.5)*2.,0.);"),
			TEXT("w = id < .5 ? 100. : 0.; h = w*length(TransformLocalVectorToWorld(Parameters,float3(0.,1.,0.)))/max(length(TransformLocalVectorToWorld(Parameters,float3(1.,0.,0.))),.0001);"),
			*Finish(*(FString(TEXT(
				"float along_ = length(TransformLocalVectorToWorld(Parameters,float3(0.,1.,0.)))/max(length(TransformLocalVectorToWorld(Parameters,float3(1.,0.,0.))),.0001);\n"
				// 길게 늘인 섬광(Lance)도 빛살은 실제 각도로 뻗는다. 늘린 판에서 각도를 재면 양 끝이 벌어져 나비넥타이가 된다.
				"float2 q = float2(s*2.-1.,v); float d = length(q), a = atan2(q.y,q.x*along_)*.159155+.5;\n"
				// 뻗는 길이가 고르지 않은 불꽃 모양. 같은 간격의 별은 렌즈 플레어로 보인다.
				"float n = saturate(texl(float2(.23+Salt*.137,a),1.).r*1.7-.45), k = saturate(texl(float2(.61+Salt*.211,a*2.),1.).b*1.5-.3);\n")) + (bHeld
				? TEXT("float T = ResolvedView.GameTime, live = .78+.22*sin(T*31.)*sin(T*12.3), blaze = 58.*live;\n")
				: TEXT("float live = pow(1.-t*t,1.5), blaze = 26.+170.*exp2(-12.*t*t);\n")) + TEXT(
				// 번지는 양은 밝기와 넓이의 곱이다. 큰 섬광은 넓이만큼 밝기를 낮추고 둥근 속을 줄여, 빛 덩어리가 아니라 뻗는 빛살로 보이게 한다.
				"float wide = max(sqrt(length(TransformLocalVectorToWorld(Parameters,float3(1.,0.,0.)))*length(TransformLocalVectorToWorld(Parameters,float3(0.,1.,0.))))/2.6,1.);\n"
				"blaze /= wide*wide;\n") + (bHeld
				// 빛을 심 하나에 몰면 블룸이 어느 주문이든 똑같은 솜뭉치로 뭉갠다. 심은 작게 두고, 안으로 감겨 드는 가는 획에 빛을 나눠 결이 읽히게 한다.
				? TEXT("float coil_ = texl(float2(d*.24+T*.85+Salt*.13,a+d*.38+T*.10),1.).g, thin_ = texl(float2(d*.30+T*1.1+.37,a+d*.55-T*.13+.5),0.).r;\n"
					"float core_a = 1.-smoothstep(.050,.080,d+.05*(n-.4)), arms_ = (pow(saturate(coil_*2.7-1.12),1.5)+pow(saturate(thin_*2.5-1.05),1.5))*smoothstep(1.,.40,d/(.42+.55*n+.12*k))*smoothstep(.05,.13,d);\n"
					"float body = saturate(core_a+arms_), rim = 0., veil = 0.; blaze *= lerp(.62*exp2(-2.2*d),.50,core_a);\n")
				// 가운데에서 끊기지 않고 뻗는, 길이가 제각각인 가는 빛살. 작고 센 심은 블룸이 어느 스킬이든 똑같은 둥근 공으로 뭉개므로, 같은 빛의 양을 빛살에 나눠 윤곽을 남긴다.
				// 결을 휘거나 넓게 읽으면 조각이 떨어져 나가 물감 얼룩이 된다. 꺼질 때는 안으로 거둬진다.
				: TEXT("float big = 1.-1./wide, side = texl(float2(.31+Salt*.17,a),2.).g;\n"
					"float ray_ = texl(float2(d*.09-t*.05+Salt*.13,a*2.),1.).g, wisp = texl(float2(d*.26-t*.22+Salt*.19,a*3.),0.).r;\n"
					"float f_ = .13/sqrt(wide)+(ray_-.13)*(.30+1.5*side)*(.92-.25*big)+(wisp-.11)*.40*(.3+d)-d/(.30+.70*live)*(.95+.35*big)-.25*t*t-.6*smoothstep(.55,1.,d);\n"
					"float deep = saturate((f_-.03)/.30), vein = texl(float2(d*.55-t*.35+Salt*.41,a*2.),0.).r, fine = texl(float2(d*.40-t*.3+Salt*.17,a*3.),0.).r;\n"
					// 면 전체를 한 밝기로 채우면 톤 커브가 통째로 희게 자르고 블룸이 속의 결까지 덮는다. 대부분은 제 색이 보이는 밝기로 두고, 깊은 곳의 가는 줄기만 수백까지 올린다.
					// 큰 섬광일수록 면을 비우고 줄기를 세게 한다. 같은 빛을 면에 고르게 나누면 주황색 물감으로 보인다.
					"float level = (.035*(1.-.8*big)+deep*deep*(.30*(1.-.8*big)+10.*(1.-big)*pow(vein,1.5)+big*pow(wide,1.6)*(18.*pow(vein,2.2)+15.*pow(fine,2.2))))*(1.7+.6*big);\n"
					"float body = pow(saturate(f_/.16),1.6)*lerp(1.,saturate(.10+2.2*vein+2.2*fine),big), rim = smoothstep(0.,.035,f_)*(1.-body*.8)*lerp(1.,.05+1.6*fine*fine+1.2*vein*vein,big);\n"
					"blaze *= level*(.40+2.2*pow(texl(float2(d*.45-t*.5+Salt*.41,a),0.).r,1.5)+1.1*exp2(-14.*t))*(1.-.8*smoothstep(.25,.75,t));\n"
					// 둘레를 스킬의 색이 밴 어둠으로 잠깐 덮는다. 밝은 풀밭과 눈밭에서는 심만 키워도 배경에 묻히고, 둘레가 어두워야 쨍하다(나이트 크로우의 붉은 베기).
					"float veil = smoothstep(.95,.30,d)*saturate(.35+1.4*side)*smoothstep(0.,.04,t)*(1.-smoothstep(.40,1.,t))*(1.-body)*.62;\n")) + TEXT(
				"float3 hue = max(pow(max(Tint,0.)/max(max(Tint.r,max(Tint.g,Tint.b)),.0001),2.6),.012); float force = max(Tint.r,max(Tint.g,Tint.b))*.1667;\n"
				// 식을수록 짙은 제 색으로 가라앉는다. 밝은 채로 두면 금빛이 샛노란 물감으로 멈춘다.
				"hue.b = max(hue.b,hue.g*.90*saturate((hue.r-hue.g)*4.));\n"
				// 두 채널이 0이 되면 형광 물감이 되므로 조금 받쳐 둔다.
				"hue = lerp(hue,max(hue*hue,.09+.24*saturate(hue.g-max(hue.r,hue.b))),.85*smoothstep(.12,.55,t));\n"
				"blaze *= clamp(.5/dot(hue,float3(.21,.72,.07)),.6,1.5);\n"
				"return Power*float4((hue*blaze*body+pow(hue,1.5)*rim*14.+hue*hue*veil*.12)*force,saturate((body+rim+veil)*force));")), TEXT("half4"),
				FString(TEXT("return half4(lit_.rgb*")) + LightRegain + TEXT(",saturate(lit_.a));")), BLEND_AlphaComposite, Streaks, 60.f));
	}
	// 시전하는 동안 지팡이 끝에 머무는 빛. 진행도와 무관하게 결이 천천히 돈다.
	Keep(TEXT("Orb"), MakeSwarm(TEXT("M_VfxOrb"), false, Near,
		TEXT("w = id < .5 ? 100. : 0.; h = w;"), *Tone(TEXT(
		"float2 q = float2(s*2.-1.,v); float d = length(q), a = atan2(q.y,q.x)*.159155+.5, T = ResolvedView.GameTime;\n"
		// 심만 희고, 둘레로 감겨 드는 결은 색으로 보일 만큼만 밝다. 결까지 세게 밝히면 번짐이 메워져 뭉갠 공이 된다. 고르게 번진 빛은 어느 주문이든 같은 공으로 보인다.
		"float spin = a+d*.55, hair = texl(float2(d*.42+T*.55,spin*2.-T*.13),0.).r, coil = texl(float2(d*.26+T*.38,spin+T*.21),1.).g, wide = texl(float2(.17+T*.13,a),1.).g;\n"
		"float arm = pow(saturate(coil*1.5-.10),2.)*smoothstep(.42+.40*wide,.12,d)*smoothstep(.07,.17,d);\n"
		"return Power*(1.-smoothstep(.7,.86,d))*float2(smoothstep(.115,.070,d+.12*(wide-.4))*.45+arm*.95+hair*hair*smoothstep(.34+.55*wide,.08,d)*.7,.45*arm);")), BLEND_AlphaComposite, Streaks));
	// 칼이나 화살이 지나간 자리에 남는 가는 흰 선. 한쪽 끝에서 다른 끝으로 그어졌다가 가늘어지며 사라진다. Gash는 층의 Y축으로 뻗는다.
	// Cut은 층의 기울기(Roll)를 화면에서 지킨다. 옆에서 벤 칼의 면은 카메라에 모로 서서, 그대로 두면 어떤 기울기든 세로 기둥으로 보인다.
	for (const bool bScreen : { false, true })
	{
		const FString Path = FString(TEXT(
			"float L = id < 1. ? 1. : .30+.55*r.y; float3 X = normalize(TransformLocalVectorToWorld(Parameters,float3(1.,0.,0.))), Y = normalize(TransformLocalVectorToWorld(Parameters,float3(0.,1.,0.))), Z = normalize(TransformLocalVectorToWorld(Parameters,float3(0.,0.,1.)));\n"
			"p = float3((r.z-.5)*22.*step(1.,id),((e-.5)*L+(id < 1. ? 0. : (r.x-.5)*.55))*200.,(e-.5)*(r.w-.5)*26.*step(1.,id)+(r.z-.5)*30.*step(1.,id));\n")) + (bScreen ? TEXT(
			"float up = clamp(Y.z,-1.,1.); float3 d = ResolvedView.ViewRight*sqrt(1.-up*up)*(dot(Y,ResolvedView.ViewRight) < -.25 ? -1. : 1.)+ResolvedView.ViewUp*up;\n"
			"float3 o = d*p.y+cross(ResolvedView.ViewForward,d)*p.x-60.*ResolvedView.ViewForward; p = float3(dot(o,X),dot(o,Y),dot(o,Z));\n") : TEXT(
			"p -= 60.*float3(dot(ResolvedView.ViewForward,X),dot(ResolvedView.ViewForward,Y),dot(ResolvedView.ViewForward,Z));\n"));
		Keep(bScreen ? TEXT("Cut") : TEXT("Gash"), MakeSwarm(bScreen ? TEXT("M_VfxCut") : TEXT("M_VfxGash"), false, *Path,
			TEXT("w = (id < 1. ? 8.5 : id < 7. ? 1.6+2.2*r.w : 0.)*(1.-.75*t); h = 0.;"), *Tone(TEXT(
			"float x = s*2.-1., lens = 1.-x*x, y = abs(v)/max(lens*lens,.03), drawn = 1.-smoothstep(t*7.-.25,t*7.,s);\n"
			"float hair = tex(float2(s*.6-t*.4+r.x,v*.05+r.y)).r;\n"
			"float heat = pow(saturate(1.-y),2.2)*(id < 1. ? 1.7 : 1.05)+(id < 1. ? exp2(-3.*abs(v))*lens*hair*.55*saturate(1.-abs(v)) : 0.);\n"
			"return Power*drawn*float2(heat*(1.-t*t),0.);")), BLEND_AlphaComposite, Streaks));
	}
	// 둔기에 맞는 순간. 짧은 결이 눌린 자리에서 튀고 가운데는 곧 비워 맞는 캐릭터를 가리지 않는다.
	Keep(TEXT("Smash"), MakeSwarm(TEXT("M_VfxSmash"), false, Near,
		TEXT("w = id < .5 ? 100. : 0.; h = w;"), *Tone(TEXT(
		"float2 q = float2(s*2.-1.,v); float d = length(q), a = atan2(q.y,q.x)*.159155+.5, go = 1.-pow(1.-t,3.);\n"
		"float wide = texl(float2(.63,a),1.).g, fan = texl(float2(.21,a*3.),1.).r, reach = (.20+.46*wide+.55*fan)*(.35+.65*go), along = saturate(1.-d/reach);\n"
		"float hair = texl(float2(d*.30-t*.12+.2,a*3.),0.).r, rod = texl(float2(d*.16-t*.10+.7,a*2.),1.).g;\n"
		"float hole = smoothstep(go*.44-.14,go*.44+.10,d), ray = (hair*1.5+rod*rod*.9)*pow(along,.7)*hole*pow(1.-t,1.2);\n"
		"float core = exp2(-d*d*lerp(110.,340.,go)/(.16+2.2*wide*wide+2.4*fan*fan))*pow(1.-t,2.2);\n"
		"return Power*(1.-smoothstep(.72,.86,d))*float2(ray+core*1.7,.45*rod*hole*along*(1.-t));")), BLEND_AlphaComposite, Streaks));
	// 마법에 맞는 순간. 작은 흰 심이 풀리며 결과 안개가 휘감겨 나간다. 고리와 글자를 그리지 않는다.
	Keep(TEXT("Swirl"), MakeSwarm(TEXT("M_VfxSwirl"), false, Near,
		TEXT("w = id < .5 ? 100. : 0.; h = w;"), *Tone(TEXT(
		"float2 q = float2(s*2.-1.,v); float d = length(q), a = atan2(q.y,q.x)*.159155+.5, go = 1.-pow(1.-t,2.6);\n"
		"float spin = a+.42*d-t*.35, hair = texl(float2(d*.42-t*.25,spin*2.),1.).r, rod = texl(float2(d*.22-t*.2+.3,spin),1.).g, wisp = texl(float2(d*.7-t*.4,spin),1.).b;\n"
		"float R = .16+.52*go, band = exp2(-16.*pow(max(d-R,0.),2.)*4.)*smoothstep(R-.42*go-.12,R,d)*(1.-smoothstep(.55,.86,d));\n"
		"float core = exp2(-d*d*lerp(50.,190.,go))*pow(1.-t,2.2);\n"
		"return Power*float2(band*(hair*1.05+rod*rod*.5+wisp*wisp*.35)*pow(1.-t,1.2)+core*1.6,.45*wisp*band*(1.-t));")), BLEND_AlphaComposite, Streaks));
	// 맵에 늘 놓여 있는 불과 빛(MmoMapCommandlets의 AddAmbient). 진행도 대신 시계로 되풀이하고, 진행도 칸은 물체마다 어긋나는 시차로 쓴다.
	const auto Loop = [](const TCHAR* Rate) { return FString::Printf(TEXT("float y = frac(ResolvedView.GameTime*(%s)+r.z+t);\n"), Rate); };
	const FString Hearth = Loop(TEXT(".55+.35*r.w")), Cinder = Loop(TEXT(".16+.12*r.w")), Mist = Loop(TEXT(".035+.02*r.w")), Drift = Loop(TEXT(".26+.22*r.w")), Smoke = Loop(TEXT(".10+.03*r.w"));
	Keep(TEXT("Hearth"), MakeSwarm(TEXT("M_VfxHearth"), false, *(Hearth + TEXT(
		"float a = r.x*6.2832+.8*sin(y*4.+r.w*6.), d = (5.+26.*r.y)*(1.-.75*y);\n"
		"p = float3(cos(a)*d+7.*y*sin(ResolvedView.GameTime*2.1+t*9.),sin(a)*d,(95.+75.*r.w)*pow(y,1.15)-e*12.);")),
		*(Hearth + TEXT("w = (id < 24. ? 1. : 0.)*(50.+30.*r.w)*smoothstep(0.,.10,y)*(1.-.58*y); h = w*1.6;")), *(Hearth + TEXT("float f = 2.+y*21.;\n") + Frame + TEXT(
		"float fire = saturate(S.r*1.75*(1.12-y)), core = smoothstep(.45,1.,fire);\n"
		"return Power*float4(Tint*fire*2.1+float3(1.,.66,.26)*core*core*3.2,saturate(fire*1.3)*(1.-.8*y)*.82);")), BLEND_AlphaComposite, FluidBlast, 14.f));
	Keep(TEXT("Cinder"), MakeSwarm(TEXT("M_VfxCinder"), false, *(Cinder + TEXT(
		"y = max(y-e*.012,0.); float a = r.x*6.2832+y*1.3, d = (8.+66.*r.y)*(.35+y);\n"
		"p = float3(cos(a)*d+13.*sin(y*9.+r.w*20.),sin(a)*d+13.*cos(y*8.+r.z*20.),20.+(150.+260.*r.w)*pow(y,.85));")),
		*(Cinder + TEXT("w = (id < 46. ? 1. : 0.)*(2.6+3.6*r.y*r.y)*smoothstep(0.,.06,y)*(1.-y)*(.6+.4*sin(ResolvedView.GameTime*9.+r.x*40.)); h = w;")), Spark,
		BLEND_Additive, nullptr, 0.f, nullptr, ESwarmColor::Vivid));
	// 살아 있는 보스의 기운: 발치를 도는 불꽃 줄기 여섯과 거기서 솟는 불의 혀, 그 사이로 오르는 불티. 세기 칸은 전리품처럼 사라진 정도다.
	Keep(TEXT("Menace"), MakeSwarm(TEXT("M_VfxMenace"), true, TEXT(
		"float T = ResolvedView.GameTime;\n"
		"if (id < 6.) { float a = id*1.0472+T*(.55+.25*r.x)+e*(1.0+.5*r.y), d = 262.+34.*r.z+12.*sin(e*7.+T*3.+id); p = float3(cos(a)*d,sin(a)*d,7.+10.*e*sin(e*9.-T*4.+id)); }\n"
		"else { float y = frac(T*(.42+.25*r.w)+r.z), a = id*2.39996+T*.18, d = 250.+46.*r.x-34.*e, tall = (120.+130.*r.y)*sin(3.1416*y);\n"
		"    p = float3(cos(a)*d+16.*e*sin(e*5.-T*5.+id*2.),sin(a)*d+16.*e*cos(e*4.-T*4.+id*3.),4.+tall*e); }"),
		TEXT("w = id < 6. ? 15.*pow(sin(3.1416*min(s*.9+.05,1.)),.7) : (id < 26. ? 1. : 0.)*(62.+38.*r.w);"), *Tone(TEXT(
		// 매끈한 줄로 두면 주황 철사이고, 좁고 세게 밝히면 전구다. 결이 위로 흐르며 끝을 뜯는 넓은 불길로 만들고 밑동만 노랗게 단다.
		"float T = ResolvedView.GameTime; float3 k_ = tex(float2(s*.45-T*(id < 6. ? .5 : .9)+r.x,v*.16+r.y)), n_ = tex(float2(s*.9-T*1.5+r.z,v*.32+r.w));\n"
		"float wide = id < 6. ? .30+.6*n_.g : pow(max(1.-s,.01),1.1)*(.24+.76*smoothstep(0.,.22,s)), side = v+(id < 6. ? .35 : .55*s)*sin(s*8.-T*7.+r.x*20.);\n"
		"float body = saturate(1.-side*side/max(wide*wide,.0004)), burn = body*(1.08-.45*s)+(k_.b*.6+n_.g*.6-.5)*1.2;\n"
		"float on = id < 6. ? smoothstep(0.,.65,s)*(1.-smoothstep(.80,1.,s)) : 1., root = id < 6. ? .35 : (1.-s)*(1.-s);\n"
		"float heat = (smoothstep(.30,.80,burn)*(.20+.50*root)+smoothstep(.62,1.05,burn)*root*.75)*on;\n"
		"return (1.-Power)*float2(heat*2.5,smoothstep(.12,.55,burn)*.50*(1.-.6*s)*on);")), BLEND_AlphaComposite, Streaks));
	Keep(TEXT("MenaceEmber"), MakeSwarm(TEXT("M_VfxMenaceEmber"), false, *(Drift + TEXT(
		"float a = r.x*6.2832+y*1.8, d = 80.+230.*sqrt(r.y);\n"
		"p = float3(cos(a)*d+14.*sin(y*8.+r.w*20.),sin(a)*d+14.*cos(y*7.+r.z*20.),8.+(230.+240.*r.w)*pow(y,.9));")),
		*(Drift + TEXT("w = (id < 34. ? 1. : 0.)*(3.4+5.*r.y*r.y)*smoothstep(0.,.08,y)*(1.-y)*(.65+.35*sin(ResolvedView.GameTime*9.+r.x*40.)); h = w;")), TEXT(
		"float d = saturate(1.-length(float2(s*2.-1.,v)));\n"
		"return (1.-Power)*float4(Tint*d*2.6+float3(1.,.52,.20)*pow(d,3.)*6.,0.);"), BLEND_AlphaComposite));
	// 전리품에서 오르는 반짝임과 발치의 빛. 진행도 칸의 정수부는 등급이다(0은 일반). 고급부터 빛기둥이 서고 등급이 오를수록 높고 굵으며 반짝임이 는다.
	// 세기 칸에는 개체의 페이드(사라진 정도)가 들어온다. 기둥은 카메라를 보는 판이라, 밑동이 물건 아래로 처지지 않게 시선의 기울기만큼 올린다.
	const FString Grade = TEXT("float g = floor(t), tall = 62.+44.*g;\n");
	Keep(TEXT("Loot"), MakeSwarm(TEXT("M_VfxLoot"), false, *(Drift + Grade + TEXT(
		"float a = r.x*6.2832, d = (5.+24.*r.y)*(1.+.22*g);\n"
		"p = id < 1. ? float3(0.,0.,tall/max(.3,ResolvedView.ViewUp.z)) : id < 2. ? float3(0.,0.,(24.+6.*g)*ResolvedView.ViewUp.z+1.) : float3(cos(a)*d,sin(a)*d,4.+(34.+58.*r.w)*(1.+.62*max(0.,g-1.))*y);")),
		*(Drift + Grade + TEXT("w = id < 1. ? (11.+7.*g)*step(1.,g) : id < 2. ? 40.+10.*g : (id < 10.+5.*g ? 1. : 0.)*(3.2+3.*r.y)*(1.+.14*g)*sin(3.1416*y); h = id < 1. ? tall*step(1.,g) : id < 2. ? w*.6 : w;")), TEXT(
		"float x = s*2.-1., g = floor(t);\n"
		"if (id < 1.) {\n"
		// 밑동은 넓게 퍼지고 위로 갈수록 가늘게 풀린다. 결이 다른 빛 올이 천천히 오르며 속을 흔든다.
		"    float T = ResolvedView.GameTime, k = v/lerp(1.,.34,smoothstep(0.,.45,s)), fade = pow(1.-s,1.7)*smoothstep(0.,.05,s);\n"
		"    float weave = .62+.38*sin(v*9.+t*20.+T*.7)*sin(s*(7.+2.*g)-T*2.6+v*3.);\n"
		"    float veil = exp2(-7.*k*k)*saturate(1.-v*v)*weave, core = exp2(-90.*k*k);\n"
		// 가는 심만 화면이 그릴 수 있는 밝기를 넘겨 제 색으로 번지게 한다. 면까지 올리면 뿌연 막대가 된다. 빛 구슬이 심을 타고 오른다.
		"    float bead = exp2(-420.*pow(frac(T*(.30+.06*g)+t)*1.2-.1-s,2.));\n"
		"    return (1.-Power)*float4((Tint*(veil*(.34+.10*g)+core*(1.3+.9*g+2.6*bead))+pow(core,3.)*(1.4+1.5*g+4.*bead)*(1.-.55*s))*fade,0.);\n"
		"}\n"
		// 발치의 빛은 판의 아래쪽 끝에서 먼저 꺼진다. 가운데가 가장 밝은 채로 땅에 잘리면 밑변이 자로 그은 줄이 된다.
		"if (id < 2.) { float2 q = float2((x+.45)*(x < -.45 ? 1.8 : .69),v); float d = saturate(1.-length(q)); return (1.-Power)*float4(Tint*d*d*(.60+.18*g)+pow(d,7.)*1.6,0.); }\n"
		"float d = saturate(1.-length(float2(x,v)));\n"
		// 십자 반짝임은 다른 이펙트에서 쓰지 않는다. 둥근 알에 흰 심만 둔다.
		"return (1.-Power)*float4(Tint*(d*d*1.1+pow(d,5.)*2.6)+pow(d,10.)*5.,0.);"), BLEND_AlphaComposite));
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
	// 나뭇잎과 창 사이로 비껴드는 빛줄기. 해(create_content.py의 Sun: 피치 -35, 요 69) 쪽으로 기울이되 더 세운다. 해의 각도 그대로는 화면에 가로로 누워 긁힌 줄로 보인다.
	// 가는 가닥 열여덟과, 그 뒤에서 공기를 뿌옇게 하는 넓고 아주 옅은 막 셋(ROM의 성 안).
	Keep(TEXT("Shaft"), MakeSwarm(TEXT("M_VfxShaft"), false, TEXT(
		"p = float3((r.x-.5)*560.,(r.y-.5)*380.,0.)+float3(-.30,-.46,.835)*(e*(1100.+500.*r.w)-40.);"),
		TEXT("w = id < 18. ? 12.+38.*r.z*r.z : (id < 21. ? 120.+70.*r.z : 0.); h = 0.;"), TEXT(
		"float soft = pow(1.-abs(v),1.6)*(id < 18. ? 1. : .20), breath = .55+.45*sin(ResolvedView.GameTime*(.21+.17*r.w)+r.x*30.);\n"
				"return Power*float4(Tint*soft*breath*smoothstep(0.,.5,s)*(1.-smoothstep(.42,1.,s))*.8,0.);"), BLEND_AlphaComposite, nullptr, 90.f));
	// 스킬 하나만 쓰는 띠 묶음 ------------------------------------------------------------------------------------------------------------------
	// 201 검은 속이 둘레의 빛을 빨아들이다가(0~0.5) 한 번에 터진다. 빛은 한쪽으로 쏠려 돌아, 닫힌 고리로 보이지 않는다.
	Keep(TEXT("Void"), MakeSwarm(TEXT("M_VfxVoid"), false, Near,
		TEXT("w = id < .5 ? 100. : 0.; h = w;"), *Sooty(Tone(TEXT(
		"float2 q = float2(s*2.-1.,v); float d = length(q), a = atan2(q.y,q.x)*.159155+.5, n = texl(float2(.3+t*.5,a),4.).g, m = texl(float2(.7-t*.4,a),3.).b;\n" // 잔결로 둘레를 흔들면 구멍이 아니라 털 뭉치로 보인다.
		"float R = (.30+.07*(n-.4)+.05*(m-.4))*(1.-exp2(-14.*t))*(1.-smoothstep(.42,.55,t)), on = step(.03,R), disc = (1.-smoothstep(R-.02,R+.01,d))*on;\n"
		"float lip = exp2(-900.*pow(max(d-R-.01,(R+.01-d)*2.2),2.))*(.15+1.9*n*n+.5*m)*pow(.5+.5*cos((a-.20)*6.2832-t*9.),2.4)*1.7*on, hair = texl(float2(d*.5+t*1.5,a*2.+d*.7),1.).r, rod = texl(float2(d*.28+t*.9,a+d*.4),1.).g;\n"
		"float pull = (hair*.9+rod*rod*.6)*smoothstep(.86,.34,d)*smoothstep(R,R+.10,d)*(1.-smoothstep(.40,.52,t)), pop = smoothstep(.48,.54,t)*pow(saturate((1.-t)*2.),1.6);\n"
		"float ray = texl(float2(d*.28-t*.4,a*2.),1.).r*smoothstep(.10+.75*(t-.45),.80*n+.25,.86-d);\n"
		"return Power*(1.-smoothstep(.74,.86,d))*float2(lip*1.5+pull*.8+pop*(exp2(-70.*d*d)*1.5+ray*1.2),max(disc*.97,.30*rod*smoothstep(.8,.3,d)*(1.-t)));"))), BLEND_AlphaComposite, Streaks));
	// 203 하늘에서 내려와 몸을 감싸는 빛기둥. 넓은 막 넷이 겹치고 그 안에 가는 광선이 나란히 흐른다. 위에서부터 내려와 땅속까지 닿고, 광선마다 밝기와 스러지는 때가 다르다.
	// 막대 몇 개를 따로 세우면 형광등으로 보인다. 막은 세로결만 남기고 옅게 둔다.
	Keep(TEXT("Grace"), MakeSwarm(TEXT("M_VfxGrace"), true, TEXT(
		"float a = (id < 4. ? id*.785+.3 : r.x*6.2832), d = (id < 4. ? 14. : (26.+74.*sqrt(r.y))*(1.-.62*e)); p = float3(cos(a)*d,sin(a)*d,-118.+e*(560.+120.*r.z));"),
		TEXT("float on = (id < 4. ? 0. : .04+r.z*.22); w = (id < 4. ? 74.+22.*r.w : id < 13. ? 1.6+6.*r.w*r.w : 0.)*smoothstep(on,on+.05,t)*(id < 4. ? 1. : 1.-smoothstep(.40+.25*r.y,.66+.25*r.y,t));"), *Tone(TEXT(
		"float wide = (id < 4. ? 1. : 0.), fine = tex(float2(s*.06-t*.10+r.x,v*.42+r.y)).r, broad = tex(float2(s*.04+r.z,v*.21+r.w)).g;\n"
		"float fallen = smoothstep(0.,.10,s-1.+t*9.), side = pow(saturate(1.-v*v),1.4), ends = smoothstep(.02,.16,s)*(1.-smoothstep(.45,1.,s));\n"
		"float gone = 1.-smoothstep(.45,1.,t+.35*(fine*.6+broad*.4)-.18);\n"
		"float sheet = side*smoothstep(.12,.95,.07+.85*broad*broad+1.05*fine*fine)*(.75+1.2*exp2(-10.*t))*(1.+2.4*exp2(-9.*s)), ray = (exp2(-5.*v*v)*.34+exp2(-60.*v*v)*(.30+1.1*exp2(-6.*t)))*smoothstep(0.,.35,s)*(.30+1.5*fine);\n"
		"return Power*fallen*ends*gone*float2(lerp(ray,sheet,wide),0.);")), BLEND_AlphaComposite, Streaks));
	// 206 땅에서 솟아 머리 위에서 꺾여 떨어지는 물줄기.
	Keep(TEXT("Fountain"), MakeSwarm(TEXT("M_VfxFountain"), true, TEXT(
		"float y = max(t*1.75-r.z*.50-e*.26,0.), a = r.x*6.2832+.25*sin(y*5.+r.w*9.), o = 34.+150.*r.y;\n"
		"p = float3(cos(a)*(12.+o*y),sin(a)*(12.+o*y),-93.+(880.+260.*r.w)*y-900.*y*y);"),
		TEXT("float y = t*1.75-r.z*.50-s*.17; w = (id < 30. ? 1. : 0.)*(3.5+10.*r.w*r.w)*(1.-.6*s)*lerp(.16,1.,smoothstep(60.,520.,abs(880.+260.*r.w-1800.*y)))*smoothstep(0.,.04,y)*(1.-smoothstep(.90,1.15,y));"), *Silk, BLEND_AlphaComposite, Streaks));
	// 땅의 휘어진 길을 따라 흘러 나가는 가는 물살. 길마다 둘씩 나란히 흐르고 길이와 떠나는 때가 다르며, 닫히지 않아 마법진이 되지 않는다. 알갱이를 줄 세우면 구슬 목걸이나 올챙이로 보인다.
	Keep(TEXT("Runnel"), MakeSwarm(TEXT("M_VfxRunnel"), true, TEXT(
		"float lane = fmod(id,9.), luck = frac(sin(lane*12.9898+1.7)*43758.5), twin = id < 9. ? 0. : 1.;\n"
		"float y = max(t*1.55-e*(.34+.16*luck)-luck*.22-.05*twin,0.), d = 34.+(250.+210.*luck)*(1.-exp2(-2.6*y)), a = lane*.698+luck*.6+(.35+.5*luck)*sin(d*.011+luck*6.)*(luck > .5 ? 1. : -1.)+twin*(.05+.05*sin(d*.03));\n"
		"p = float3(cos(a)*d,sin(a)*d,-86.+4.*sin(d*.05+t*9.));"),
		TEXT("float luck = frac(sin(fmod(id,9.)*12.9898+1.7)*43758.5), y = t*1.55-s*(.34+.16*luck)-luck*.22; w = (id < 9. ? 8.+6.*luck : id < 18. ? 3.2 : 0.)*sin(3.1416*saturate(s*.94+.03))*smoothstep(0.,.05,y)*(1.-smoothstep(.70,1.05,y));"), *Silk, BLEND_AlphaComposite, Streaks));
	// 물약: 마신 약이 두 줄기 물결이 되어 몸을 감고 올라가 가슴께에서 스며든다.
	Keep(TEXT("Elixir"), MakeSwarm(TEXT("M_VfxElixir"), true, TEXT(
		"float y = saturate(t*1.45-e*.42-r.z*.10), a = id*3.1416+y*(8.2+1.6*r.w)+.6, d = (44.+10.*r.y)*(1.-.72*y*y*y)*smoothstep(0.,.12,y+.05);\n"
		"p = float3(cos(a)*d,sin(a)*d,-88.+(172.+24.*r.x)*y*(1.35-.35*y)+5.*sin(e*14.+id));"),
		TEXT("float y = saturate(t*1.45-s*.42-r.z*.10); w = (id < 2. ? 6.5 : id < 7. ? 1.5 : 0.)*sin(3.1416*saturate(s*.96+.02))*smoothstep(0.,.05,t-s*.29)*(1.-smoothstep(.86,1.,y));"), *Silk, BLEND_AlphaComposite, Streaks));
	// 공격력이 오른 동안: 몸 둘레에서 가는 불티가 띄엄띄엄 솟는다. 오래 켜져 있으므로 몸과 싸움을 가리지 않게 적고 가늘다.
	Keep(TEXT("Vigor"), MakeSwarm(TEXT("M_VfxVigor"), true, TEXT(
		"float y = frac(ResolvedView.GameTime*(.42+.22*r.w)+r.z), a = r.x*6.2832+y*(1.1+r.y), d = (30.+20.*r.y)*(1.-.35*y);\n"
		"p = float3(cos(a)*d,sin(a)*d,-86.+(120.+60.*r.w)*y*y+(16.+34.*y)*(e-.5));"),
		TEXT("float y = frac(ResolvedView.GameTime*(.42+.22*r.w)+r.z); w = (id < 11. ? 1. : 0.)*(1.2+1.3*r.y)*sin(3.1416*y);"), *Tone(TEXT(
		"float lens = sin(3.1416*s), soft = saturate(1.-v*v);\n"
		"return Power*lens*soft*float2(.30+1.1*pow(s,3.)*soft,.30);")), BLEND_AlphaComposite, Streaks));
	// 방어력이 오른 동안: 끊어진 가는 호 셋이 허리 둘레를 비스듬히 돈다. 이어지면 고리로 보이므로 짧게 끊는다.
	Keep(TEXT("Ward"), MakeSwarm(TEXT("M_VfxWard"), true, TEXT(
		"float a = id*2.0944-ResolvedView.GameTime*1.9-e*(.62+.25*r.x), d = 56.+5.*r.y;\n"
		"p = float3(cos(a)*d,sin(a)*d,-14.+22.*sin(a+id*1.7)+9.*(r.z-.5));"),
		TEXT("w = (id < 3. ? 3.4 : 0.)*sin(3.1416*saturate(s*.96+.02))*(1.-.55*s);"), *Tone(TEXT(
		"float3 k_ = tex(float2(s*.5-ResolvedView.GameTime*.9+r.x,v*.06+r.y)); float soft = saturate(1.-v*v), head = exp2(-7.*s);\n"
		"return Power*soft*float2(.16+k_.r*.7+exp2(-24.*v*v)*(1.1*head+.18),.34*(.3+k_.g));")), BLEND_AlphaComposite, Streaks));
	// 걸어갈 곳: 세 갈래의 가는 획이 땅을 훑으며 한 점으로 모여 꽂힌다. 대상 표시의 금빛과 같은 결이고 닫힌 고리는 없다.
	Keep(TEXT("Beacon"), MakeSwarm(TEXT("M_VfxBeacon"), true, TEXT(
		"float y = 1.-pow(1.-saturate(t*1.7),3.), a = id*2.0944+.55*(1.-y)+.30*e, d = lerp(96.,12.,y)+e*lerp(46.,20.,y);\n"
		"p = id < 3. ? float3(cos(a)*d,sin(a)*d,-94.) : float3(0.,0.,-94.+(6.+74.*(1.-y))*(1.-e)+4.*e);"),
		TEXT("w = (id < 3. ? 7.5 : id < 4. ? 3.2 : 0.)*sin(3.1416*saturate(s*.9+.08))*smoothstep(0.,.05,t)*(1.-smoothstep(.55,1.,t));"), *Tone(TEXT(
		"float soft = saturate(1.-v*v), tip = exp2(-5.*s);\n"
		"return Power*soft*float2(.22+exp2(-14.*v*v)*(.35+1.2*tip),.42);")), BLEND_AlphaComposite, Streaks));
	// 레벨 업: 발밑에서 치솟은 금빛 줄기가 머리 위에서 터지고 버들가지처럼 늘어져 떨어진다.
	Keep(TEXT("Willow"), MakeSwarm(TEXT("M_VfxWillow"), true, TEXT(
		"float y = max(t*1.5-e*(.14+.52*saturate(t*2.2-.3)),0.), up = saturate(y*5.), g = max(y-.2,0.), a = r.x*6.2832, o = (1.-exp2(-3.4*g))*(90.+150.*r.y);\n"
		"p = float3(cos(a)*(10.*(1.-up)+4.+o),sin(a)*(10.*(1.-up)+4.+o),-94.+(300.+40.*r.z)*(1.-(1.-up)*(1.-up))+(60.+150.*r.z)*(1.-exp2(-5.*g))-330.*g*g);"),
		TEXT("w = (id < 40. ? 1. : 0.)*(1.3+2.1*r.w*r.w)*(1.-.80*s)*smoothstep(0.,.03,t)*(1.-smoothstep(.62,1.,t+.22*r.y-.1));"), *Tone(TEXT(
		// 치솟는 동안은 마흔 가닥의 머리가 한 점에 겹쳐 흰 공이 된다. 갈라진 뒤에 켠다.
		"float3 k_ = tex(float2(s*.8-t*.9+r.x,v*.05+r.y)); float soft = saturate(1.-v*v), head = exp2(-16.*s)*lerp(.16,1.,smoothstep(.17,.34,t*1.5)), late = saturate(t*1.6-.5);\n"
		"float dust = smoothstep(late*.75,late*.75+.25,k_.r*.7+k_.g*.5);\n"
		"return Power*soft*float2(head*2.6*(1.-.65*saturate(late))+dust*pow(1.-s,1.2)*(1.05+.7*k_.r),.18*k_.g*(1.-s));")), BLEND_AlphaComposite, Streaks));
	// 몬스터의 등장: 땅에서 검은 연기가 휘감기며 솟아 위에서 흩어진다. 키가 고르고 곧으면 옆이 잘린 장막으로 보인다. 빛이 아니라 어둠이라 주변보다 어둡게 남는다.
	Keep(TEXT("Plume"), MakeSwarm(TEXT("M_VfxPlume"), true, TEXT(
		"float a = r.x*6.2832+e*(1.1+2.2*r.y)+t*1.3, d = (6.+30.*r.y)*(1.+.9*t)*(1.35-1.5*e+2.1*e*e), lift = 150.*t*t; p = float3(cos(a)*d,sin(a)*d,-98.+lift*(.4+e)+e*(110.+230.*r.z*r.z));"),
		TEXT("w = (id < 22. ? 1. : 0.)*(12.+26.*r.w)*(.35+1.25*sqrt(saturate(4.*s*(1.-s))))*smoothstep(0.,.06,t)*(1.-smoothstep(.55,1.,t));"), *Tone(TEXT(
		"float3 k_ = tex(float2(s*.45+t*.7+r.x,v*.16+r.y)); float soft = pow(saturate(1.-v*v),1.3), eat = smoothstep(t*1.1-.25,t*1.1+.15,k_.g*.6+k_.b*.5+.25*s);\n"
		// 연기만으로는 풀밭에 묻혀 보이지 않는다. 넷에 하나는 연기 속을 타고 오르는 가는 보랏빛 줄이 된다.
		"float seam = step(.74,r.z)*exp2(-34.*v*v)*pow(saturate(k_.r*1.5),2.)*exp2(-3.2*t);\n"
		"return Power*soft*eat*smoothstep(0.,.12,s)*(1.-smoothstep(.45,1.,s))*float2(.012+k_.r*k_.r*.07+3.4*seam,(.10+.75*k_.b*k_.b+.60*k_.g)*.80);")), BLEND_AlphaComposite, Streaks));
	// 순간이동의 틈. 화면에 세로로 선 틈이 벌어졌다가(Tear: 단숨에 열리고 닫힘, Portal: 귀환을 읽는 동안 천천히) 다문다. 속은 어둡고 가장자리만 탄다.
	for (const bool bSlow : { false, true })
	{
		Keep(bSlow ? TEXT("Portal") : TEXT("Tear"), MakeSwarm(bSlow ? TEXT("M_VfxPortal") : TEXT("M_VfxTear"), false, *Behind(TEXT("34.")),
			TEXT("w = (id < 1. ? 1. : 0.)*110.; h = 190.;"), *Tone(*(FString(bSlow
				? TEXT("float open = smoothstep(.05,.9,t)*(.9+.1*sin(t*60.)), fade = smoothstep(0.,.10,t), flow = t*4.;\n")
				: TEXT("float open = (1.-exp2(-26.*t))*pow(saturate((1.-t)*1.35),1.5), fade = 1.-smoothstep(.75,1.,t), flow = t*1.6;\n")) + TEXT(
			"float x = v, y = s*2.-1.; float n = texl(float2(y*.35+flow*.25,.31),1.).g-.4, m = texl(float2(y*.9-flow*.5,.67),1.).r-.3;\n"
			"float side = x-(.22*n+.05*sin(y*7.+flow))*(1.-y*y), lip = (side > 0. ? .37 : 0.), jag = texl(float2(y*1.7+lip-flow*.3,.13),0.).r-.35, nick = texl(float2(y*5.3+lip*2.,.47+flow*.05),0.).g-.4;\n"
			"float d = abs(side)-open*(.40*pow(saturate(1.-y*y),1.1)*(1.+.9*n)+(.20*jag+.12*nick)*(1.-y*y)), lens = saturate(1.-pow(abs(y),3.));\n"
			// 굵기가 고른 흰 테두리는 네온관으로 보인다. 테두리는 군데군데 끊기고, 길이가 제각각인 빛살이 틈에서 새어 나온다.
			"float lit = smoothstep(.015,.22,m+.3), fan = (y+.16*n*abs(side))/(1.+1.5*abs(side)), ray = smoothstep(.03,.40,texl(float2(.19+flow*.12,fan*2.6+lip),0.).r);\n"
			"float edge = exp2(-lerp(3000.,320.,lit*lit)*d*d)*(.05+lit)*2.1*(1.+3.2*exp2(-30.*t))+step(0.,d)*exp2(-max(d,0.)*lerp(70.,6.,ray))*(.12+2.*ray);\n"
			"float hair = texl(float2(abs(side)*.7-flow*.8,y*.8+.2*n),1.).r*smoothstep(.98,.30,abs(x))*step(0.,d), deep = tex(float2(side*.5+flow*.2,y*.35-flow*.15)).b;\n"
			"return Power*fade*lens*smoothstep(0.,.06,open)*float2(edge+hair*hair*1.1+step(d,0.)*(.05+deep*deep*1.7),step(d,0.)*.86+.25*exp2(-14.*max(d,0.))*(1.-step(d,0.)));"))), BLEND_AlphaComposite, Streaks));
	}
	// 301 화살을 따라 벌어지는 바람의 고깔. 끊긴 호가 앞(+X)으로 돌며 나아간다.
	Keep(TEXT("Gale"), MakeSwarm(TEXT("M_VfxGale"), true, TEXT(
		"float y = saturate(t*1.8-r.z*.75), a = r.x*6.2832+e*(2.2+2.4*r.w)-y*8., d = 11.+(50.+62.*r.y)*y*(1.-.45*e);\n"
		"p = float3(-120.+600.*y-(110.+150.*r.w)*e,cos(a)*d,sin(a)*d);"),
		TEXT("float y = saturate(t*1.8-r.z*.75); w = (4.+13.*r.w*r.w)*smoothstep(0.,.05,y)*(1.-smoothstep(.50,1.,y));"), *Tone(TEXT(
		"float3 k_ = tex(float2(s*.50-t*1.6+r.x,v*.055+r.y)); float taper = pow(saturate(1.-s),.7)*smoothstep(0.,.06,s), soft = saturate(1.-v*v);\n"
		"return Power*taper*float2(soft*(k_.r*.70+k_.g*k_.g*.35)+exp2(-34.*v*v)*(.55+.75*k_.r)*(1.-.5*s),.30*k_.g*soft);")), BLEND_AlphaComposite, Streaks));
	// 303 매가 날아오른 자리에 흔들리며 내려오는 깃털.
	Keep(TEXT("Feather"), MakeSwarm(TEXT("M_VfxFeather"), false, TEXT(
		"float y = saturate((t-r.z*.38)*1.6), a = r.x*6.2832, d = 34.+135.*r.y, sway = y*6.5+r.w*20.;\n"
		"p = float3(cos(a)*d+24.*sin(sway),sin(a)*d+14.*cos(sway*.8),215.-(230.+60.*r.w)*pow(y,.85))+(e-.5)*float3(20.*cos(sway),16.*sin(sway*.8+r.x*6.),15.*(r.y-.3));"),
		TEXT("float y = saturate((t-r.z*.38)*1.6); w = (id < 30. ? 1. : 0.)*(5.5+5.*r.w)*(.35+.65*abs(cos(y*5.+r.x*9.)))*smoothstep(0.,.08,y)*(1.-smoothstep(.86,1.,y)); h = 3.;"), TEXT(
		"float x = s*2.-1., half_ = .80*pow(saturate(1.-x*x),.6)*(1.-.30*x), in_ = smoothstep(0.,.10,half_-abs(v)), barb = .74+.26*sin(x*52.-abs(v)*22.), notch = smoothstep(.10,.16,abs(frac(x*2.3+r.x)-.5)+.3*(1.-abs(v)));\n"
		"float3 down = lerp(float3(1.,1.05,1.),Tint*.30,.45)*(v > 0. ? 1. : .55)*barb;\n"
		"return Power*in_*notch*float4(down+exp2(-120.*v*v)*1.6,.95);"), BLEND_AlphaComposite));
	// 306 화살이 지나간 길에 걸려 있다가 가라앉는 별가루.
	Keep(TEXT("Stardust"), MakeSwarm(TEXT("M_VfxStardust"), false, TEXT(
		"float y = saturate(t*1.35-r.x*.30), a = r.z*6.2832, d = (6.+58.*r.y*r.y)*(.5+.7*y);\n"
		"p = float3(-90.+560.*r.x+(26.+60.*r.w)*(e-.5)*exp2(-9.*y),cos(a)*d,sin(a)*d-64.*y*y*r.w);"),
		TEXT("float y = saturate(t*1.35-r.x*.30); w = (1.1+2.9*r.w*r.w)*smoothstep(0.,.03,y)*(1.-y)*(.6+.4*sin(t*46.+r.y*60.)); h = w;"), Spark));
	// 자기 몸에서 터지는 섬광은 캐릭터를 가리지 않게 제자리에 둔다.
	Keep(TEXT("Halo"), MakeSwarm(TEXT("M_VfxHalo"), false, TEXT("p = 0.;"), TEXT("w = id < .5 ? 100. : 0.; h = w;"), *Needles, BLEND_AlphaComposite, Streaks));
	if (!bGood)
	{
		return false;
	}
	UMaterialInterface& Base = *Surfaces[TEXT("Burst")];
	Shapes.Add(TEXT("Plane"), LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane")));
	Shapes.Add(TEXT("Sphere"), LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")));
	Shapes.Add(TEXT("Dots"), BuildSwarm(TEXT("/Game/Effects/SM_VfxDots"), 110, 1, Base));
	Shapes.Add(TEXT("Cards"), BuildSwarm(TEXT("/Game/Effects/SM_VfxCards"), 8, 1, Base));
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
	Shapes.Add(TEXT("Greatsword"), BuildGreatsword(*Surfaces[TEXT("Greatsword")]));
	for (const auto& Shape : Shapes)
	{
		bGood &= Shape.Value != nullptr;
	}
	return bGood;
}
