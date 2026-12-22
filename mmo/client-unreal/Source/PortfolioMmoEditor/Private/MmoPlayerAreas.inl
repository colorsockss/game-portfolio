// MmoCreateEffectAssetsCommandlet.cpp의 머티리얼 생성 함수와 메시 빌더를 공유한다.

// 세 직업의 네 번째 기술. 바닥과 공중에 각 한 겹을 쓰고 소리와 발동은 기존 전투 사건에서 받는다.
// 바닥은 엔진의 단위 평면이다. 공중의 띠는 UV.y의 정수부로 순서, 소수부로 폭을 정한다.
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

UStaticMesh* BuildRain(UMaterialInterface& Material)
{
	FSkillStrips Batch;
	// 흙에 박힐 지점, 화살대, 그 자리에서 스치는 빛이 같은 순번을 쓴다.
	for (int32 I = 0; I < 23; ++I)
	{
		const float T = I / 22.f;
		const float Angle = 2.39996f * I;
		const FVector3f Axis(FMath::Cos(Angle), FMath::Sin(Angle), 0.f);
		const FVector3f Tip = Axis * (372.f * FMath::Sqrt(T));
		const float Left = 90.f*FMath::Sin(2.39996f*I);
		const FVector3f Path(-215.f, Left, 463.f);
		const FVector3f Along = Path.GetSafeNormal();
		const FVector3f Side = FVector3f::CrossProduct(Along, FVector3f::UpVector).GetSafeNormal();
		const FVector3f Up = FVector3f::CrossProduct(Along, Side);
		// 깃 뒤에 빛이 시작되도록 실제 촉과 대는 정점 이동으로 낙하시키고 긴 띠에는 잔상만 남긴다.
		Batch.Strip(Tip, Tip + Path, Side * 12.f, 6*I);
		Batch.Strip(Tip, Tip + Path, Up * 12.f, 6*I+1);
		Batch.Strip(Tip - Axis * 47.f, Tip + Axis * 47.f, FVector3f(-Axis.Y, Axis.X, 0.f) * 47.f, 6*I+2);
		const auto Face = [&](int32 Part, const FVector3f& A, const FVector3f& B, const FVector3f& C, float Shine)
		{
			const int32 N = Batch.Points.Num();
			const float V = 2.f * (6*I + Part + 1);
			Batch.Points.Append({ A, B, C });
			Batch.UVs.Append({ {Shine, V}, {Shine+.09f, V+.5f}, {Shine-.08f, V+1.f} });
			Batch.Indices.Append({ N, N+1, N+2 });
		};
		const FVector3f Edges[] = { Side, Up, -Side, -Up };
		for (int32 J = 0; J < 4; ++J)
		{
			const FVector3f U = Edges[J];
			const FVector3f V = Edges[(J+1)%4];
			const FVector3f Head = Tip + Along * 21.f;
			const FVector3f Tail = Tip + Along * 122.f;
			const float Tone = J % 2 ? .28f : .84f;
			Face(3, Tip, Head + U*9.f, Head + V*9.f, Tone);
			Face(3, Head+U*9.f, Head+Along*7.f, Head+V*9.f, Tone*.6f);
			const FVector3f A = Head + U*2.6f, B = Head + V*2.6f;
			const FVector3f C = Tail + V*2.6f, D = Tail + U*2.6f;
			Face(4, A, B, C, Tone);
			Face(4, C, D, A, Tone);
			Face(5, Tail-Along*35.f, Tail+U*10.f, Tail-Along*6.f, Tone);
		}
	}
	return Batch.Finish(TEXT("/Game/Effects/SM_WindRain"), Material);
}

UMaterial* WindRain()
{
	const FString Time = TEXT(
		"float slot=floor(UV.y*.5)-1.; float id=floor(slot/6.); float mode=slot-id*6.;\n"
		"float seed=frac(id*.381966); float arrive=.055+.41*id/22.+.17*seed;\n"
		"float age=Phase-arrive; float tip=max(0.,-age*3.47);\n");
	const FString Lift = Time + TEXT(
		"return (UV.y>1.5 && mode>2.5)? min(1.,tip)*float3(-215.,90.*sin(2.39996*id),463.):float3(0.,0.,0.);");
	const FString Stroke = Time + TEXT(
		"if (UV.y < 1.5) {\n"
		" float r=length(UV*2.-1.);\n"
		" float d=r-.96*sqrt(saturate(Phase*1.54));\n"
		" float glint=exp2(-2280.*d*d)+.32*exp2(-80.*d*d);\n"
		" float life=Power*(1.-smoothstep(.36,.86,Phase))*(1.-smoothstep(.89,1.,r));\n"
		// 비취색이 여울과 겹쳐도 퍼지는 쪽이 읽히도록 진행 방향에 금빛 윤곽과 짧은 어두운 띠를 둔다.
		" float rim=exp2(-139.*abs(d+.035));float shade=exp2(-280.*d*d);\n"
		" return life*float4(Tint*.12*glint+float3(1.94,.96,.19)*rim,.48*shade); }\n"
		"float y=abs(frac(UV.y*.5)*4.-1.); float x=UV.x;\n"
		"if(mode>1.5 && mode<2.5){\n"
		" float2 p=float2(abs(x*2.-1.),y); float r=length(p);\n"
		" float flare=exp2(-16.*r*r)+exp2(-43.*p.x-2.*p.y)+exp2(-28.*p.y-3.*p.x);\n"
		" float hit=exp2(-10.*abs(age)); float dust=exp2(-260.*pow(abs(r-.12-3.5*age),2.));\n"
		" float life=Power*smoothstep(-.035,.01,age)*(1.-smoothstep(.18,.34,age))*(1.-smoothstep(.82,1.,r));\n"
		" float chips=smoothstep(.79,.98,cos(7.*atan2(p.y,p.x+.0001)+id))*dust;\n"
		" float3 gold=float3(5.18,2.64,.37);float echo=exp2(-58.*abs(r-.085-age*2.8));\n"
		" float3 flash=(Tint*.55+gold*1.21)*flare*hit+gold*chips*(1.-smoothstep(.02,.19,age));\n"
		" return life*float4(flash+echo*Tint*.31,(.82*hit*exp2(-5.*r*r)+.44*dust)); }\n"
		"float life=Power*(1.-smoothstep(.16+.035*seed,.35,age))*(1.-smoothstep(.76,.98,tip));\n"
		"if(mode>2.5){\n"
		" float3 head=lerp(float3(.027,.042,.079),float3(2.8,1.35,.19),x*x);\n"
		" head+=float3(2.6,1.32,.33)*exp2(-112.*abs(x-.875));\n"
		" float3 shaft=lerp(float3(.025,.012,.006),float3(.50,.22,.035),x);\n"
		" float3 vane=lerp(float3(.012,.19,.105),Tint*.31,x);\n"
		" return life*float4(mode<3.5?head:mode<4.5?shaft:vane,.99); }\n"
		"float u=(x-tip)*4.15;\n"
		"float trace=smoothstep(.78,1.1,u)*exp2(-max(0.,u-1.)*1.96-13.*y*y)*(1.-smoothstep(.82,1.,x));\n"
		"trace*=1.-smoothstep(-.01,.07,age);\n"
		"float heart=exp2(-41.*y*y); float flank=exp2(-33.*abs(y-.31));\n"
		"float mist=trace*exp2(6.*y*y);float3 gleam=lerp(Tint*.7,float3(5.95,2.91,.47),heart);\n"
		"return life*float4(gleam*trace+Tint*.35*flank*mist,.63*mist+.23*trace);");
	return MakeStreakMaterial(TEXT("M_WindRain"), *Stroke, 0.f, false, BLEND_AlphaComposite, nullptr, *Lift);
}


UStaticMesh* BuildHoarfrost(UMaterialInterface& Material)
{
	FSkillStrips Batch;
	// 각 결정은 서로 다른 각도와 높이로 비스듬하게 솟는다. 중심부는 비워 시전자의 자세를 남긴다.
	FRandomStream Stream(20417);
	for (int32 I = 0; I < 36; ++I)
	{
		const int32 Group = I / 3;
		const float Range = 135.f + 204.f * FMath::Frac(Group * .618034f);
		const float Angle = Group * 2.39996f + Stream.FRandRange(-.13f, .13f);
		const FVector3f Forward(FMath::Cos(Angle), FMath::Sin(Angle), 0.f);
		const FVector3f Side(-Forward.Y, Forward.X, 0.f);
		const FVector3f Base = Forward * (Range + Stream.FRandRange(-23.f, 31.f));
		if (I % 3 == 0)
		{
			// 시전자와 먼 쪽으로 뻗는 균열과 서릿발을 세 결정 밑에 함께 심는다.
			const FVector3f Root = Base + Forward * 12.f + FVector3f(0.f, 0.f, 3.f);
			Batch.Strip(Root - Forward * 112.f, Root + Forward * 112.f, Side * 82.f, 36 + Group);
		}
		const float Height = Stream.FRandRange(83.f, 136.f) * (I % 3 == 0 ? 1.f : Stream.FRandRange(.25f, .74f));
		const float Width = Stream.FRandRange(.12f, .27f) * Height;
		const FVector3f Axis = Forward * Stream.FRandRange(.12f, .96f) + Side * Stream.FRandRange(-.71f, .71f);
		const FVector3f Tip = Base + Height * (FVector3f::UpVector + Axis);
		// 같은 높이의 단면이 반복되지 않도록 결정마다 가장 두꺼운 곳과 꺾이는 모서리를 다르게 둔다.
		FVector3f Ring[5];
		for (int32 J = 0; J < 5; ++J)
		{
			const float A = J * 1.25664f;
			const FVector3f Out = Side * FMath::Cos(A) + Forward * FMath::Sin(A);
			Ring[J] = Base + (Tip-Base)*Stream.FRandRange(.08f, .55f) + Out * Width;
		}
		const FVector3f Anchor = Base - FVector3f(0.f, 0.f, Height * .48f);
		for (int32 J = 0; J < 5; ++J)
		{
			const int32 N = Batch.Points.Num();
			const float Y = 2.f * (I+1);
			Batch.Points.Append({ Anchor, Ring[J], Ring[(J+1)%5], Tip });
			Batch.UVs.Append({ {0.f, Y+.09f}, {.35f, Y}, {.35f, Y+.17f}, {1.f, Y+.09f} });
			for (int32 K = N; K < N+4; ++K)
			{
				Batch.UVs[K].Y += .19f * J;
			}
			Batch.Indices.Append({ N, N+1, N+2, N+2, N+1, N+3 });
		}
	}
	return Batch.Finish(TEXT("/Game/Effects/SM_Hoarfrost"), Material);
}

UMaterial* Hoarfrost(UTexture2D* Noise)
{
	const FString Time = TEXT(
		"float id=floor(UV.y*.5)-1.; float seed=frac(.618034*(id<36.?floor(id/3.):id-36.));\n"
		"float age=Phase-.14*seed-(id<36.?.019*fmod(id,3.):0.);\n");
	const FString Lift = Time + TEXT(
		"float buried=1.-smoothstep(-.027,.115,age)+smoothstep(.25+.16*seed,.59,age);\n"
		"return float3(0.,0.,(UV.y<1.5 || id>=36.) ? 0. : -137.*buried);");
	const FString Frost = Time + TEXT(
		"float2 p=2.*UV-1.; float r=length(p);\n"
		"float3 facets=Texture2DSample(Noise,NoiseSampler,UV*2.7).rgb;\n"
		"if (UV.y<1.5) {\n"
		" float a=atan2(p.y,p.x+.00003); float grit=facets.r+.6*facets.g+.26*facets.b;\n"
		" float arm=abs(sin(9.*a+.46*sin(17.*r)+.65*grit));\n"
		" float split=abs(sin(18.*a+sin(22.*r)+2.7*grit));\n"
		" float rays=exp2(-39.*arm*arm)+.37*exp2(-92.*split*split);\n"
		" float reach=1.-pow(1.-saturate(Phase*3.34),2.);\n"
		" float d=r+.048*grit-.99*reach;\n"
		" float wave=exp2(-1323.*d*d)*(1.-smoothstep(.14,.43,Phase));\n"
		" float ice=(1.-smoothstep(-.077,.042,d))*(.16+grit*.38+.23*rays);\n"
		" float settle=smoothstep(.03,.28,Phase)*(1.-smoothstep(.29,.81,Phase));\n"
		" float life=Power*(1.-smoothstep(.84,1.,r))*smoothstep(.055,.25,r);\n"
		// 퍼지는 고리 앞은 밝고 뒤는 짙은 남색이다. 부채꼴의 금은 고리가 지난 뒤까지 보인다.
		" float crest=exp2(-10600.*d*d)*(1.-smoothstep(.18,.46,Phase));\n"
		" float3 cold=float3(.009,.048,.108)*ice+Tint*(.29*wave+.21*ice*rays*(.7+settle));\n"
		" cold+=float3(1.53,3.34,4.29)*crest;\n"
		" return life*float4(cold,saturate(.80*ice+.34*wave)); }\n"
		"if(id>=36.){\n"
		" float2 q=float2(2.*UV.x-1.,frac(.5*UV.y)*4.-1.); float radius=length(q);\n"
		" float2 field=Texture2DSample(Noise,NoiseSampler,q*.6+seed).rg;\n"
		" float angle=atan2(q.y,q.x+.00003)+seed*6.;\n"
		" float split=abs(sin(5.*angle+.45*sin(15.*radius)+field.x*3.8));\n"
		" float cracks=exp2(-48.*split*split)+.38*exp2(-2.9*split*split);\n"
		" float haze=exp2(-3.4*radius*radius)*(1.-smoothstep(.12,.55,age));\n"
		" float mask=smoothstep(-.06,.03,age)*(1.-smoothstep(.44,.74,age));\n"
		" float life=Power*mask*(1.-smoothstep(.31,.98,radius+.29*field.y));\n"
		" float3 frost=float3(.008,.027,.061)+Tint*(cracks*(.18+.21*field.x)+haze*.031);\n"
		" return life*float4(frost,.58+.21*haze); }\n"
		"float w=frac(.5*UV.y)*2./.19; float facet=floor(w); float t=frac(w);\n"
		"float u=UV.x; float facing=cos(facet*1.25664+5.1*seed-.85);\n"
		"float edge=exp2(-178.*min(t,1.-t)*min(t,1.-t));\n"
		"float glint=exp2(-30.*(u-.18-4.*age)*(u-.18-4.*age));\n"
		"float3 face=lerp(float3(.004,.031,.107),float3(.08,.53,.82),.5+facing*.5);\n"
		"float life=smoothstep(-.034,.012,age)*(1.-smoothstep(.28+.16*seed,.61,age));\n"
		"float crack=exp2(-2100.*pow(abs(u-.53-.17*seed+.069*t+.12*facets.x),2.));\n"
		"float3 icy=face*(.42+.71*u)+Tint*(.007+edge*(.27+.23*u)+.46*glint+.26*crack+.041*facets.b);\n"
		"icy+=float3(1.34,1.91,2.47)*smoothstep(.71,1.,u)+float3(.81,1.,1.)*edge*glint;\n"
		"return Power*life*float4(icy,.92);");
	return MakeStreakMaterial(TEXT("M_Hoarfrost"), *Frost, 0.f, false, BLEND_AlphaComposite, Noise, *Lift);
}

// 칼끝의 잔상이 끝날 무렵 낮은 호를 이어 간다. 큰 두 갈래와 짧은 파편은 하나의 메시다.
UStaticMesh* BuildSunSweep(UMaterialInterface& Material)
{
	FSkillStrips Batch;
	FRandomStream Stream(10418);
	for (int32 I = 0; I < 34; ++I)
	{
		const float Angle = I * 2.39996f;
		const FVector3f N(FMath::Cos(Angle), FMath::Sin(Angle), 0.f);
		const FVector3f Side(-N.Y, N.X, 0.f);
		const FVector3f Base = N * Stream.FRandRange(92.f, 280.f) + FVector3f(0.f, 0.f, Stream.FRandRange(7.f, 54.f));
		const FVector3f End = Base + Side * Stream.FRandRange(62.f, 145.f) + N*65.f + FVector3f(0.f, 0.f, Stream.FRandRange(5.f, 65.f));
		Batch.Strip(Base, End, (N+FVector3f(0.f, 0.f, .61f))*8.f, I);
	}
	return Batch.Finish(TEXT("/Game/Effects/SM_SunSweep"), Material);
}


UMaterial* SunSweep(UTexture2D* Noise)
{
	return MakeStreakMaterial(TEXT("M_SunSweep"), TEXT(
		"float grit=Texture2DSample(Noise,NoiseSampler,UV*2.6).r;\n"
		"if (UV.y<1.5) {\n"
		" float2 p=UV*2.-1.; float r=length(p);\n"
		" float angle=atan2(p.y,p.x+.0001); float spin=Phase*(2.-Phase)*6.9;\n"
		" float k=frac((angle-spin+.73)*.31831);\n"
		" float blade=.245+.675*k+.075*Phase;\n"
		" float d=r-blade+(.019+.1*(1.-k))*grit;\n"
		" float w=.012+.235*(1.-k); float side=abs(d)/w;\n"
		" float fringe=exp2(-7200.*d*d); float fire=exp2(-side*side*3.);\n"
		" float ribs=exp2(-4100.*pow(abs(d+.054+.033*grit),2.));\n"
		" float spark=smoothstep(.07,.62,k)*(1.-smoothstep(.97,1.,k));\n"
		" float halo=.43*exp2(-71.*d*d)*grit;\n"
		" float torn=smoothstep(.02,.52,grit+k*.32); float3 ember=float3(3.7,.37,.052);\n"
		" float3 light=ember*(.68*halo+fire*torn)+Tint*(fringe+.65*ribs)*torn+float3(4.7,4.3,2.9)*fringe;\n"
		" return Power*spark*(1.-smoothstep(.89,1.,r))*float4(light,.57*fire+.35*halo); }\n"
		"float seed=frac(floor(UV.y*.5)*.618034); float v=frac(UV.y*.5)*4.-1.;\n"
		"float u=(UV.x-Phase*(.69+seed*.7));\n"
		"float chip=exp2(-193.*u*u-9.*v*v); float ember=exp2(-27.*u*u-3.*v*v);\n"
		"float fade=Power*(1.-smoothstep(.46,.98,Phase));\n"
		"return fade*float4(Tint*(chip+ember*.46)+chip*2.5,.7*chip);"), 0.f, false, BLEND_AlphaComposite, Noise);
}

bool RefinePlayerAreas(UMmoCues& Cues)
{
	UStaticMesh* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
	UTexture2D* Noise = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Effects/Textures/noise.noise"));
	if (!Plane || !Noise)
	{
		return false;
	}
	for (const int32 Key : {104, 204, 304})
	{
		auto Find = [&](EMmoCue Cue)
		{
			return Cues.Rows.FindByPredicate([&](const FMmoCueRow& Item)
			{
				return Item.Cue == Cue && Item.Kind == 0 && Item.Key == Key;
			});
		};
		FMmoCueRow* Cast = Find(EMmoCue::SkillCast);
		FMmoCueRow* Strike = Find(EMmoCue::SkillHit);
		const bool bIce = Key == 204;
		const bool bRain = Key == 304;
		UMaterial* Skin = bIce ? Hoarfrost(Noise) : bRain ? WindRain() : SunSweep(Noise);
		if (!Skin || !Cast || !Strike)
		{
			return false;
		}
		UStaticMesh* Stream = bIce ? BuildHoarfrost(*Skin) : bRain ? BuildRain(*Skin) : BuildSunSweep(*Skin);
		if (!Stream)
		{
			return false;
		}
		// 수치나 음향은 유지한다. 본 효과와 점광은 공격이 적중하는 시각에만 나타나도록 나눈다.
		if (!bRain)
		{
			if (Cast->Light.Intensity > 0.f)
			{
				Strike->Light = Cast->Light;
			}
			Cast->Light = {};
			Cast->Layers.Reset();
		}
		Strike->Effect.Reset();
		const float Radius = bIce ? 5.f : 4.f;
		FMmoFxLayer Ground;
		Ground.Mesh = Plane;
		Ground.Material = Skin;
		Ground.bGround = true;
		Ground.Color = bIce ? FLinearColor(.63f, 2.92f, 5.36f) :
			bRain ? FLinearColor(.47f, 3.85f, 2.83f) : FLinearColor(5.74f, 1.66f, .27f);
		Ground.StartScale = Ground.EndScale = FVector(Radius * 2., Radius * 2., 1.);
		Ground.From = Ground.To = FVector(0., 0., (bIce || bRain) ? -94. : -54.);
		Ground.Duration = bIce ? 1.24f : bRain ? .66f : .43f;
		Ground.FadeIn = .013f;
		Ground.FadeOut = Ground.Duration * .42f;
		FMmoFxLayer Air = Ground;
		Air.Mesh = Stream;
		Air.From = Air.To = FVector(0., 0., -94.);
		Air.StartScale = Air.EndScale = FVector::OneVector;
		Strike->Layers = { Ground, Air };
	}
	return true;
}
