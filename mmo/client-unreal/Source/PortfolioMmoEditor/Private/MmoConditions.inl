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

UMaterial* BindingSurface()
{
	return MakeStreakMaterial(TEXT("M_Binding"), TEXT(
		"float id=floor(UV.y*.5)-1.; float v=UV.y-2.*id-2.; float u=UV.x;\n"
		"float seed=frac(.37+id*.618034); float2 xy=float2(u,v)*2.-1.;\n"
		"float flash=exp2(-8.8*Phase); float3 hot=float3(1.5,4.6,.55); float3 sap=float3(.045,.62,.10);\n"
		"if(id<2.5){\n"
		" float d=xy.y-.24*sin(19.*u+id); float b=abs(d);\n"
		" float cord=exp2(-4.6*b*b); float rim=exp2(-29.*abs(b-.39));\n"
		" float slash=exp2(-8.*abs(frac(2.76*u-2.5*Phase+.42*id)-.5));\n"
		" float alive=Power*smoothstep(-.18,.0,Phase*6.-u)*smoothstep(.0,.16,u)*(1.-smoothstep(.83,1.,u));\n"
		" float bulge=saturate(1.-b*b*1.3); float twist=.5+.5*sin(46.*u+7.*d);\n"
		" float3 bark=float3(.030,.095,.022)*(.35+1.5*bulge*twist);\n"
		" float3 pulse=sap*(pow(slash,3.)*bulge+1.6*flash)+hot*rim*(.05+.5*pow(slash,3.));\n"
		" return alive*float4(bark+pulse,saturate(1.9*cord+.5*rim));\n"
		"}\n"
		"float offset=abs(xy.y+.18*sin(5.*u)); float center=exp2(-28.*offset);\n"
		"float mask=pow(saturate(sin(3.14159*u)),1.3);float blade=offset-.68*mask;\n"
		"float vein=frac(6.*u+.41*offset); float skin=1.-smoothstep(-.05,.07,blade);\n"
		"float bevel=exp2(-32.*abs(blade)); float tremble=.85+.19*sin(12.*Phase-6.*seed);\n"
		"float3 leaf=lerp(float3(.03,.17,.04),float3(.20,.34,.03),seed)*skin*(.55+.9*vein+4.*flash);\n"
		"float3 needles=hot*(.10*center+.15*bevel);\n"
		"return Power*smoothstep(.03,.21,Phase+.08*seed)*float4((leaf+needles)*tremble,.94*skin+.06*bevel);"),
		0.f, false, BLEND_AlphaComposite);
}

UStaticMesh* BuildBinding(UMaterialInterface& Material)
{
	FSkillStrips Batch;
	for (int32 I = 0; I < 3; ++I)
	{
		int32 Previous = INDEX_NONE;
		constexpr int32 Steps = 30;
		for (int32 K = 0; K <= Steps; ++K)
		{
			const float U = static_cast<float>(K) / Steps;
			const float A = I * (UE_TWO_PI / 3.f) + 4.35f * U;
			const FVector3f Axis(FMath::Cos(A), FMath::Sin(A), 0.f);
			const float R = 81.f - 23.f * U + 4.f * FMath::Cos(5.f * A);
			const FVector3f Center = Axis * R + FVector3f(0.f, 0.f, 7.f + 46.f * U + 6.f * FMath::Sin(3.f * A + U));
			const FVector3f Across = Axis * 8.4f + FVector3f(0.f, 0.f, 13.f);
			Previous = Batch.Pair(Center, Across, U, I, Previous);
			if (K >= 6 && K < Steps && K % 4 == 2)
			{
				const float Sign = K % 8 == 2 ? 1.f : -1.f;
				const FVector3f Side(-Axis.Y, Axis.X, 0.f);
				Batch.Strip(Center, Center + Axis*20.f + Side*(18.f*Sign) + FVector3f(0.f, 0.f, 24.f),
					(Axis - Side*Sign)*11.4f, 3 + I*6 + (K-6)/4);
			}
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
		Batch.Strip(Center - Axis * 19.f, Center + Axis * 19.f, Around * 19.f, 2*I);
		Batch.Strip(Center - Around * 56.f - Axis * 17.f, Center, Axis * 12.f, 2*I+1);
	}
	return Batch.Finish(TEXT("/Game/Effects/SM_Daze"), Material);
}

bool RefineConditions(UMmoCues& Cues)
{
	UMaterial* Vines = BindingSurface();
	UMaterial* Stars = MakeStreakMaterial(TEXT("M_Daze"), TEXT(
		"float id=floor(.5*UV.y)-1.; float t=UV.x; float s=2.*(UV.y-2.*id-2.)-1.;\n"
		"float3 honey=float3(6.4,1.9,.10);\n"
		"if(frac(.5*id)>.25){\n"
		" float v=abs(s-.76*sin(t*3.14159)); float tail=exp2(-16.*v*v)*t*t;\n"
		" return Power*tail*float4(honey*.5,.28);\n"
		"}\n"
		"float2 p=float2(2.*t-1.,s);float r=length(p);float a=atan2(p.y,p.x+.0001);\n"
		"float spikes=pow(saturate(.5+.5*cos(5.*a+Phase*4.)),2.);\n"
		"float d=r-.29-.45*spikes; float edge=exp2(-19.*abs(d));\n"
		"float star=1.-smoothstep(-.055,.014,d); float glow=exp2(-4.7*r*r);\n"
		"float core=exp2(-26.*r*r);\n"
		"float flare=.83+.24*cos(18.*Phase+2.2*id);\n"
		"return Power*float4(flare*(honey*(.8*edge+.16*glow+.22*star)+Tint.rgb*1.6*core),saturate(.95*star+.12*glow));"),
		0.f, false, BLEND_AlphaComposite);
	if (!Vines || !Stars)
	{
		return false;
	}
	UStaticMesh* Feet = BuildBinding(*Vines);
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
		Layer.Material = bHead ? Stars : Vines;
		Layer.Spin = bHead ? 213.f : 0.f;
		Layer.StartScale = bHead ? FVector(.83) : FVector(1.19, 1.19, .81);
		Layer.FadeIn = .064f;
		Layer.FadeOut = .19f;
		Layer.Color = bHead ? FLinearColor(7.6f, 5.4f, 2.14f) : FLinearColor(.34f, 3.4f, 1.82f);
	}
	return true;
}
