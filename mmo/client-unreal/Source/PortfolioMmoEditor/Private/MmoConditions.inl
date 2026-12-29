// 서버에서 확인한 상태만 그린다. 같은 메시의 띠마다 UV.y의 정수부에 순번을 넣는다.

/** 공중의 띠 묶음. UV.y의 정수부로 순서, 소수부로 폭을 정한다. */
struct FSkillStrips
{
	TArray<FVector3f> Points;
	TArray<FVector2f> UVs;
	TArray<int32> Indices;

	// 줄기 중간에 잎이나 불티가 추가돼도 직전 줄기의 두 점에만 이어 붙인다.
	int32 Pair(const FVector3f& Center, const FVector3f& HalfWidth, float U, int32 Slot, int32 Previous)
	{
		const int32 I = Points.Num();
		const float Y = 2.f * (Slot + 1);
		Points.Append({ Center - HalfWidth, Center + HalfWidth });
		UVs.Append({ {U, Y}, {U, Y + 1.f} });
		if (Previous != INDEX_NONE)
		{
			Indices.Append({ Previous, Previous + 1, I, I, Previous + 1, I + 1 });
		}
		return I;
	}

	void Strip(const FVector3f& Base, const FVector3f& End, const FVector3f& HalfWidth, int32 Slot)
	{
		const int32 I = Points.Num();
		const float Y = 2.f * (Slot + 1);
		Points.Append({ Base - HalfWidth, Base + HalfWidth, End - HalfWidth, End + HalfWidth });
		UVs.Append({ {0.f, Y}, {0.f, Y + 1.f}, {1.f, Y}, {1.f, Y + 1.f} });
		Indices.Append({ I, I+1, I+2, I+2, I+1, I+3 });
	}

	UStaticMesh* Finish(const TCHAR* Path, UMaterialInterface& Material) const
	{
		return MmoMeshBuilder::Create(Path, Points, UVs, Indices, &Material, false);
	}
};

/** 느려진 발을 감는 무거운 그림자. 어떤 스킬에도 어울리게 색을 띠지 않고, 어두운 자락 사이로 가는 찬 빛만 흐른다. */
UMaterial* BindingSurface(UTexture2D* Streaks)
{
	// 노이즈는 sRGB라 여기서 읽는 값은 선형이다(가운데 값 r .06, g .17, b .19). 그림 파일에서 잰 값으로 문턱을 정하면 거의 다 꺼진다.
	return MakeStreakMaterial(TEXT("M_Binding"), TEXT(
		"float id = floor(UV.y*.5)-1., v = (UV.y-2.*id-2.)*2.-1., u = UV.x, T = ResolvedView.GameTime;\n"
		"float3 k = Texture2DSample(Noise,NoiseSampler,float2(u*1.1-T*.42+id*.37,v*.09+id*.21)).rgb, b = Texture2DSample(Noise,NoiseSampler,float2(u*.45-T*.17+id*.61,.3+v*.06)).rgb;\n"
		"float ends = smoothstep(0.,.28,u)*(1.-smoothstep(.60,1.,u)), side = 1.-v*v;\n"
		"float veil = ends*side*saturate((k.g*.75+b.g*.85)*2.6-.15), thread = ends*(smoothstep(.01,.2,k.r)*exp2(-7.*v*v)*.45+smoothstep(.02,.12,k.r)*exp2(-70.*v*v)*3.2)*(.4+2.*b.b);\n" // 넓게 흐리면 흰 안개 고리로 보인다. 어두운 자락 가운데의 가는 심만 희게 탄다.
		"return Power*float4(Tint*thread*(.35+2.6*b.r),veil*.85);"), 0.f, BLEND_AlphaComposite, Streaks);
}

UStaticMesh* BuildBinding(UMaterialInterface& Material)
{
	FSkillStrips Batch;
	for (int32 I = 0; I < 4; ++I)
	{
		int32 Previous = INDEX_NONE;
		constexpr int32 Steps = 22;
		for (int32 K = 0; K <= Steps; ++K)
		{
			const float U = static_cast<float>(K) / Steps;
			// 짧게 감아야 넷이 이어져 닫힌 고리로 보이지 않는다.
			const float A = I * (UE_TWO_PI / 4.f) + 2.1f * U;
			const FVector3f Axis(FMath::Cos(A), FMath::Sin(A), 0.f);
			const float R = 78.f - (I % 2 ? 34.f : 20.f) * U;
			// 풀이 30 cm라 땅에 붙은 띠는 풀밭에서 가려진다. 무릎까지 올린다.
			const FVector3f Center = Axis * R + FVector3f(0.f, 0.f, 24.f + (I % 2 ? 46.f : 26.f) * U);
			Previous = Batch.Pair(Center, Axis * 8.f + FVector3f(0.f, 0.f, 17.f), U, I, Previous);
		}
	}
	return Batch.Finish(TEXT("/Game/Effects/SM_Binding"), Material);
}

UStaticMesh* BuildDaze(UMaterialInterface& Material)
{
	FSkillStrips Batch;
	for (int32 I = 0; I < 3; ++I)
	{
		const float A = I * (UE_TWO_PI / 3.f);
		const FVector3f Axis(FMath::Cos(A), FMath::Sin(A), 0.f);
		const FVector3f Around(-Axis.Y, Axis.X, 0.f);
		const FVector3f Center = Axis * 42.f + FVector3f(0.f, 0.f, 8.f * FMath::Sin(A));
		Batch.Strip(Center - Axis * 36.f, Center + Axis * 36.f, Around * 36.f, 2*I);
		Batch.Strip(Center - Around * 56.f - Axis * 17.f, Center, Axis * 12.f, 2*I+1);
	}
	return Batch.Finish(TEXT("/Game/Effects/SM_Daze"), Material);
}

bool RefineConditions(UMmoCues& Cues)
{
	UTexture2D* Streaks = ImportParticle(TEXT("streaks"));
	if (!Streaks)
	{
		return false;
	}
	UMaterial* Bonds = BindingSurface(Streaks);
	// 머리 위를 도는 네 갈래 반짝임 셋. 둥근 얼룩으로 두면 기절인지 읽히지 않는다. 뒤로는 가는 결만 짧게 끌린다.
	UMaterial* Stars = MakeStreakMaterial(TEXT("M_Daze"), TEXT(
		"float id=floor(.5*UV.y)-1.; float t=UV.x; float s=2.*(UV.y-2.*id-2.)-1.;\n"
		"float T=ResolvedView.GameTime;\n"
		"if(frac(.5*id)>.25){\n"
		" float v=abs(s-.76*sin(t*3.14159)); float tail=exp2(-150.*v*v)*t*t*t;\n"
		" float3 k=Texture2DSample(Noise,NoiseSampler,float2(t*.45+id*.31-T*.2,s*.09+id*.17)).rgb;\n"
		" return Power*tail*float4(Tint*(.25+2.2*k.r*t+.5*k.g),.40);\n"
		"}\n"
		"float2 p=float2(2.*t-1.,s);float r=length(p);float sway=.35*sin(T*3.+id*2.1);p=float2(p.x*cos(sway)-p.y*sin(sway),p.x*sin(sway)+p.y*cos(sway));\n"
		"float wink=.72+.28*sin(T*11.+id*2.7);float2 q=abs(p);\n"
		"float ray=exp2(-(420.*q.x*q.y+3.*r*r/wink)*1.2)*pow(saturate(1.-r),1.6);float core=exp2(-900.*r*r);\n"
		"return Power*(1.-smoothstep(.8,1.,r))*float4(Tint*ray*3.2+float3(9.,6.6,3.)*ray*ray*wink+float3(26.,21.,12.)*core,.7*ray);"),
		0.f, BLEND_AlphaComposite, Streaks);
	if (!Bonds || !Stars)
	{
		return false;
	}
	UStaticMesh* Feet = BuildBinding(*Bonds);
	UStaticMesh* Halo = BuildDaze(*Stars);
	if (!Feet || !Halo)
	{
		return false;
	}
	// 이전 표에 남아 있는 방패 치기의 고정된 별은 상태가 없을 때도 재생되므로 걷어 낸다.
	for (FMmoCueRow& Row : Cues.Rows)
	{
		if (Row.Cue == EMmoCue::SkillHit && Row.Key == 102)
		{
			Row.Layers.RemoveAll([](const FMmoFxLayer& Layer) { return Layer.From.Z == 95. && Layer.Spin == 240.f; });
		}
	}
	Cues.Rows.RemoveAll([](const FMmoCueRow& Row) { return Row.Cue == EMmoCue::Snared || Row.Cue == EMmoCue::Dazed; });
	for (const bool bHead : { false, true })
	{
		FMmoCueRow& Row = Cues.Rows.AddDefaulted_GetRef();
		Row.Cue = bHead ? EMmoCue::Dazed : EMmoCue::Snared;
		FMmoFxLayer& Layer = Row.Layers.AddDefaulted_GetRef();
		Layer.bHold = true;
		Layer.Duration = .12f;
		Layer.Mesh = bHead ? Halo : Feet;
		Layer.Material = bHead ? Stars : Bonds;
		Layer.Spin = bHead ? 213.f : 0.f;
		Layer.StartScale = bHead ? FVector(.83) : FVector(1.05, 1.05, 1.15);
		Layer.FadeIn = .064f;
		Layer.FadeOut = .19f;
		Layer.Color = bHead ? FLinearColor(7.6f, 5.4f, 2.14f) : FLinearColor(1.5f, 2.1f, 3.4f);
	}
	return true;
}
