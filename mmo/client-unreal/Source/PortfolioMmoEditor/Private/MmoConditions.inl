// 서버에서 확인한 상태만 그린다. 같은 메시의 띠마다 UV.y의 정수부에 순번을 넣는다.

/** 공중의 띠 묶음. UV.y의 정수부로 순서, 소수부로 폭을 정한다. */
struct FSkillStrips
{
	TArray<FVector3f> Points;
	TArray<FVector2f> UVs;
	TArray<int32> Indices;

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
	if (!Stars)
	{
		return false;
	}
	UStaticMesh* Halo = BuildDaze(*Stars);
	if (!Halo)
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
	Cues.Rows.RemoveAll([](const FMmoCueRow& Row) { return Row.Cue == EMmoCue::Dazed; });
	FMmoCueRow& Row = Cues.Rows.AddDefaulted_GetRef();
	Row.Cue = EMmoCue::Dazed;
	FMmoFxLayer& Layer = Row.Layers.AddDefaulted_GetRef();
	Layer.bHold = true;
	Layer.Duration = .12f;
	Layer.Mesh = Halo;
	Layer.Material = Stars;
	Layer.Spin = 213.f;
	Layer.StartScale = FVector(.83);
	Layer.FadeIn = .064f;
	Layer.FadeOut = .19f;
	Layer.Color = FLinearColor(7.6f, 5.4f, 2.14f);
	return true;
}
