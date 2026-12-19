// 기사 분노와 마법사 화염은 같은 불길 재질을 쓴다. 기사는 바깥쪽에, 마법사는 중심에 불길을 모은다.
UMaterial* ForgeSurface()
{
	UTexture2D* Noise = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Effects/Textures/noise.noise"));
	if (!Noise)
	{
		return nullptr;
	}
	const TCHAR* Glow = TEXT(
		"float3 hot=float3(7.2,4.3,1.1);float3 soot=float3(.063,.008,.003);\n"
		"if(UV.y<1.5){\n"
		" float2 p=UV*2.-1.;float a=atan2(p.y,p.x+.0001);float r=length(p);float k=Phase;\n"
		" float grit=Texture2DSample(Noise,NoiseSampler,UV*1.78).r;\n"
		" float u=(r+.035*(grit-.22))/(.44+.56*smoothstep(0.,.36,k));\n"
		" float wave=sin(a*13.+.74*sin(a*5.)-12.*k);\n"
		" float ridge=abs(u-.64-.028*wave);float runes=cos(12.*a+.83*wave);\n"
		" float ring=exp2(-102.*ridge);float rim=exp2(-75.*abs(ridge-.092))*smoothstep(-.2,.86,runes);\n"
		" float crack=exp2(-27.*abs(sin(a*9.+.62*sin(18.*u))))*smoothstep(.42,.73,u);\n"
		" float charred=exp2(-18.*(u-.654)*(u-.654))*saturate(.84+grit);float spark=exp2(-62.*abs(u-.34-1.01*k));\n"
		" float focus=1.-smoothstep(.72,.945,u);float disc=focus*Power;\n"
		" return disc*float4(Tint.rgb*(.35*rim+.026*charred+.53*spark)+hot*(.53*ring+.75*crack),.86*charred+.12*rim);\n"
		"}\n"
		"float id=floor(.5*UV.y)-1.;float u=UV.x;float w=2.*(UV.y-2.*id-2.)-1.;\n"
		"float seed=frac(id*.618034+.17);float t=Phase-.22*seed;\n"
		"if(id<11.5){\n"
		" float2 v=float2(.29*w+seed*2.1,1.21*u-1.83*t);\n"
		" float3 gust=Texture2DSample(Noise,NoiseSampler,v).rgb;\n"
		" float3 fold=Texture2DSample(Noise,NoiseSampler,v*2.91+float2(.23*t,-.56*t)+.23*gust.xy).rgb;\n"
		" float smoke=saturate(.31*fold.r+.96*gust.g+.4*gust.b+.32*fold.b);\n"
		" float heat=smoothstep(.19,.79,smoke);\n"
		" float rush=smoothstep(.01,.34,t);float crown=(.61+.26*seed+.22*gust.g)*rush-.24*smoothstep(.43,.81,t);\n"
		" float curl=sin(16.*u-18.*t+7.*seed)+.5*sin(28.*u-24.*t+id);\n"
		" float x=w+.33*curl*u+.36*(gust.r-.25)+.15*(fold.g-.25)+.06*cos(13.*u+18.*t);float b=abs(x);\n"
		" float taper=(.51+.081*curl+.32*smoke)*(1.-smoothstep(.06,.97,u));\n"
		" float split=abs(x-.43*sin(14.*u-20.*t+seed))+.26*sin(23.*u-14.*t)+1.13*(.56-smoke);\n"
		" float inside=1.-smoothstep(-.059,.092,b-taper+.24*split);\n"
		" float rim=exp2(-42.*abs(b-taper+.24*split));float core=exp2(-10.*b*b-4.*u);\n"
		" float alive=smoothstep(0.,.045,u)*(1.-smoothstep(crown-.18,crown+.03,u+.066*curl+.25*b));\n"
		" float burn=alive*smoothstep(-.15,.055,u+.54-.9*t)*Power;\n"
		" float flare=exp2(-18.*abs(u-.04-1.76*t));\n"
		" float3 color=soot+Tint.rgb*(.034+.17*heat+.07*curl*curl+.33*core)*(.16+1.36*heat);\n"
		" color+=hot*(.56*core+.32*flare)*heat*heat;float rag=lerp(.27,1.,heat);\n"
		" float sparks=smoothstep(.44,.75,fold.b)*(.12+.88*heat);\n"
		" return burn*float4(color*inside+Tint.rgb*.51*rim*rag+hot*sparks*inside,.79*inside*rag+.14*rim);\n"
		"}\n"
		"float ember=frac(.41673*id+.271);t=(Phase-.078-.39*ember)*(1.55+.76*seed);\n"
		"float h=u-saturate(t);float b=abs(w+.24*sin(7.*u+id));\n"
		"float c=exp2(-5.*b*b-89.*abs(h));float s=exp2(-19.*b*b-44.*abs(h-.021));\n"
		"float v=Power*smoothstep(0.,.13,t)*(1.-smoothstep(.64,.98,t));\n"
		"return v*float4(Tint.rgb*(.86*s+.69*c)+hot*c,.84*c+.28*s);");
	return MakeStreakMaterial(TEXT("M_Forge"), Glow, 0.f, false, BLEND_AlphaComposite, Noise);
}

UStaticMesh* BuildForge(UMaterialInterface& Material, bool bFury)
{
	FSkillStrips Batch;
	for (int32 I = 0; I < 48; ++I)
	{
		const bool bCinder = I >= 12;
		const float A = bCinder ? 2.39996f * I : I * (UE_TWO_PI / 12.f);
		const float Height = FMath::Frac(.38f + .618034f * I);
		const float Radius = bFury ? 72.f : 26.f;
		const float Rise = bFury ? 152.f + 84.f * Height : 410.f - 235.f * Height;
		const float Pitch = bCinder ? 30.f + 117.f * FMath::Frac(.368f * I) : bFury ? 27.f : 66.f * Height;
		int32 Previous = INDEX_NONE;
		const int32 Steps = bCinder ? 3 : 8;
		for (int32 K = 0; K <= Steps; ++K)
		{
			const float U = static_cast<float>(K) / Steps;
			const float Turn = A + U * (bCinder ? .31f + .89f * Height : bFury ? .95f : .43f);
			const FVector3f Axis(FMath::Cos(Turn), FMath::Sin(Turn), 0.f);
			const FVector3f Side(-Axis.Y, Axis.X, 0.f);
			const FVector3f Center = Axis * (Radius + Pitch * U) + FVector3f(0.f, 0.f, U * (Rise + (bCinder ? 107.f * FMath::Frac(.227f * I) - 36.f : 0.f)));
			Previous = Batch.Pair(Center, Side * (bCinder ? 7.f : bFury ? 25.f : 41.f), U, I, Previous);
		}
	}
	return Batch.Finish(bFury ? TEXT("/Game/Effects/SM_Fury") : TEXT("/Game/Effects/SM_Pyro"), Material);
}


// 별빛 관통은 실제로 맞기 전에 표적에 이펙트를 그리지 않는다. 활 앞에 조였다가 사선 방향으로 풀리는 별을 놓는다.
UMaterial* LensSurface()
{
	const TCHAR* Light = TEXT(
		"float id=floor(.5*UV.y)-1.;float u=UV.x;float w=2.*(UV.y-2.*id-2.)-1.;\n"
		"float seed=frac(id*.618034+.17);float3 sun=float3(6.2,3.2,.54);float3 silk=float3(.12,2.8,2.11);\n"
		"if(id<1.5){\n"
		" float2 p=float2(2.*u-1.,w);float r=length(p);float a=atan2(w,p.x+.0001);\n"
		" float t=Phase-.046*id;float k=smoothstep(0.,.49,t);\n"
		" float flare=exp2(-23.*abs(t-.53));float wave=.84-.48*k+.61*smoothstep(.5,.9,t);\n"
		" float s=r-wave;float ray=cos(4.*a+1.26+1.882*t);float q=abs(ray);\n"
		" float ring=exp2(-115.*abs(s));float rim=exp2(-80.*abs(s+.042))*step(.36,cos(32.*a));\n"
		" float star=exp2(-77.*abs(s-.09-.2*pow(q,7.)))*smoothstep(.68,1.,q);\n"
		" float edge=exp2(-37.*abs(s+.08))*smoothstep(.6,.87,ray);\n"
		" float pin=exp2(-23.*abs(p.x*p.y)*18.-4.1*r);float haze=exp2(-32.*s*s);\n"
		" float show=Power*smoothstep(.01,.24,t)*(1.-smoothstep(.55,.94,t))*(1.-smoothstep(.85,1.,r));\n"
		" float3 gold=sun*(ring+.75*star+.86*edge+pin*(.31+3.5*flare));\n"
		" return show*float4(gold+silk*(rim+.12*haze)+Tint.rgb*flare*pin,.28*haze+.52*ring);\n"
		"}\n"
		"float t=(Phase-.46-.13*seed)*3.72;float h=saturate(t)-u;\n"
		"float beam=exp2(-26.*w*w-14.*abs(h));float spike=exp2(-5.7*w*w-78.*abs(h));\n"
		"float fade=smoothstep(.0,.095,t)*(1.-smoothstep(.68,1.12,t))*Power;\n"
		"return fade*float4(lerp(silk,sun,seed)*beam+Tint.rgb*spike,.64*beam+.42*spike);");
	return MakeStreakMaterial(TEXT("M_Starlens"), Light, 0.f, false, BLEND_AlphaComposite);
}

UStaticMesh* BuildLens(UMaterialInterface& Material)
{
	FSkillStrips Batch;
	for (int32 I = 0; I < 2; ++I)
	{
		// MmoArrowFlight::Lens가 발사 궤적의 두 지점에 놓을 수 있도록 가로축 1 m를 기준으로 만든다.
		const float X = 100.f * I;
		const float Radius = 72.f - 21.f * I;
		Batch.Strip({X, -Radius, 0.f}, {X, Radius, 0.f}, {0.f, 0.f, Radius}, I);
	}
	for (int32 I = 0; I < 21; ++I)
	{
		const float A = I * 2.39996f;
		const float Radius = 10.f + 24.f * FMath::Frac(.618034f * I);
		const FVector3f Axis(0.f, FMath::Cos(A), FMath::Sin(A));
		const FVector3f Side(0.f, -Axis.Z, Axis.Y);
		const FVector3f Base = FVector3f(-31.f, 0.f, 0.f) + Axis * Radius;
		const FVector3f End = FVector3f(136.f + 4.4f * Radius, 0.f, 0.f) + Axis * (1.62f * Radius) - Side * 24.f;
		Batch.Strip(Base, End, Side * 6.5f, 2 + I);
	}
	return Batch.Finish(TEXT("/Game/Effects/SM_Starlens"), Material);
}


bool RefinePlayerFlares(UMmoCues& Cues)
{
	UStaticMesh* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
	UMaterial* Forge = ForgeSurface();
	UMaterial* Lens = LensSurface();
	if (!Plane || !Forge || !Lens)
	{
		return false;
	}
	for (const int32 Id : { 106, 205, 306 })
	{
		const bool bFury = Id == 106;
		const bool bPyro = Id == 205;
		const EMmoCue Event = bPyro ? EMmoCue::SkillHit : EMmoCue::SkillCast;
		FMmoCueRow* Row = Cues.Rows.FindByPredicate([&](const FMmoCueRow& Item)
		{
			return Item.Cue == Event && Item.Key == Id && Item.Kind == 0;
		});
		UStaticMesh* Effect = Id == 306 ? BuildLens(*Lens) : BuildForge(*Forge, bFury);
		if (!Row || !Effect)
		{
			return false;
		}
		Row->Effect.Reset();
		FMmoFxLayer Air;
		Air.Mesh = Effect;
		if (Id == 306)
		{
			Air.Material = Lens;
			Air.Duration = .92f;
			Air.Color = FLinearColor(6.3f, 5.3f, 2.32f);
			Air.FadeOut = .14f;
			Row->Layers = { Air };
			continue;
		}
		Air.Material = Forge;
		Air.Duration = bFury ? 1.11f : .83f;
		Air.Delay = bFury ? .18f : 0.f;
		Air.FadeIn = .027f;
		Air.FadeOut = .26f;
		Air.From = Air.To = FVector(0., 0., -93.);
		Air.Color = bFury ? FLinearColor(4.3f, .21f, .043f) : FLinearColor(5.74f, .74f, .035f);
		FMmoFxLayer Floor = Air;
		Floor.bGround = true;
		Floor.Mesh = Plane;
		Floor.StartScale = Floor.EndScale = bFury ? FVector(2.75, 2.75, 1.) : FVector(3.34, 3.34, 1.);
		Row->Light.Delay = bFury ? .4f : .05f;
		Row->Light.Duration = bFury ? .77f : .65f;
		Row->Layers = { Floor, Air };
		if (bPyro)
		{
			FMmoCueRow* Charge = Cues.Rows.FindByPredicate([](const FMmoCueRow& Item)
			{
				return Item.Cue == EMmoCue::SkillCharge && Item.Key == 205 && Item.Kind == 0;
			});
			if (!Charge)
			{
				return false;
			}
			Floor.bHold = true;
			Floor.StartScale = FVector(3.38, 3.38, 1.);
			Floor.EndScale = FVector(1.61, 1.61, 1.);
			Floor.FadeOut = .078f;
			Charge->Layers = { Floor };
		}
	}
	return true;
}

