// 수호와 매의 눈은 발동 시각을, 치유는 회복 시각을 따른다.
// 바닥 평면과 공중 메시가 같은 진행도·재질을 쓴다. FSkillStrips에서 만든 띠는 UV.y가 2 이상이다.
FString BoonSurface()
{
	return TEXT(
		"float3 gold=float3(5.82,3.31,.87);\n"
		"if(UV.y<1.5){\n"
		" float2 p=2.*UV-1.; float r=length(p); float a=atan2(p.y,p.x+.0001);\n"
		" float t=smoothstep(0.,.39,Phase); float s=r/(.58+.42*t);\n"
		" float quarter=cos(a*4.); float facet=abs(s-.722)+.122*(1.-quarter);\n"
		" float arc=smoothstep(.38,.76,cos(8.*a-4.5*Phase));\n"
		" float glint=exp2(-135.*abs(s-.768))+.73*arc*exp2(-113.*abs(s-.834));\n"
		" float pin=exp2(-135.*abs(facet-.051))*(1.-smoothstep(.056,.095,abs(s-.722)));\n"
		" float pulse=exp2(-31.*abs(s-.59-.26*Phase));\n"
		" float shade=exp2(-78.*(s-.719)*(s-.719));\n"
		" float light=Power*(1.-smoothstep(.85,.98,r));\n"
		" return light*float4(Tint.rgb*(glint+.26*pulse+.087*shade)+gold*pin, .36*shade+.18*pin);\n"
		"}\n"
		"float slot=floor(.5*UV.y)-1.; float x=UV.y-2.*slot-2.; float h=UV.x;\n"
		"float w=2.*x-1.; float seed=frac(slot*.618034+.28);\n");
}

// 성벽처럼 선 여섯 방패가 발밑에서 솟아오른다. 가장자리를 두 겹으로 두르고 가운데에 태양을 놓는다.
UMaterial* AegisSurface()
{
	const FString Stroke = BoonSurface() + TEXT(
		"float t=slot>5.5?saturate(Phase*2.91):saturate((Phase-.051*abs(slot-2.5))*1.54);\n"
		"float y=h*2.-1.; float b=abs(w);\n"
		"float top=.94-.23*sin(2.86*b)-.18*b;\n"
		"float width=.78+.04*y-.69*pow(saturate(.38-y)*.78,3.4);\n"
		"float d=max(b-width,max(b*.74-.97-y,y-top));\n"
		"float edge=exp2(-68.*abs(d)); float rim=exp2(-95.*abs(d+.087));\n"
		"float inside=1.-smoothstep(-.02,.02,d);\n"
		"float2 sun=float2(w,y*1.36-.175);float a=atan2(sun.y,sun.x+.0001);\n"
		"float r=length(sun); float wave=cos(a*8.);float ray=pow(saturate(.5+.5*wave),3.);\n"
		"float crescent=.12+.18*ray+.038*cos(a*4.);float flare=1.-smoothstep(.0,.034,r-crescent);\n"
		"float curl=exp2(-71.*abs(r-.315-.043*wave));\n"
		"float needle=abs(b-.092*abs(sin(6.*y))+.057*y);float filigree=exp2(-51.*needle)*smoothstep(.12,.31,abs(y));\n"
		"float crest=.57*curl+.77*flare+.68*filigree+.56*exp2(-60.*b);\n"
		"float sweep=exp2(-11.*abs(y+.91-3.6*t-.34*b));\n"
		"float corner=exp2(-38.*abs(d+.173))*smoothstep(.21,.72,abs(y));\n"
		"float flame=saturate(.34+.42*sin(31.*w+6.*y+Phase*18.)+.24*sin(47.*w-29.*y));\n"
		"float plate=(.033+.094*b+.32*sweep+.056*flame+.19*corner)*inside;\n"
		"float lift=Power*(slot>5.5?1.61:1.)*smoothstep(0.,.12,t)*(1.-smoothstep(.73,1.,Phase+.19*flame-.26*h));\n"
		"float3 color=Tint.rgb*(plate+.73*edge+.21*rim)+gold*(.83*crest*inside+.64*rim+.13*edge);\n"
		"return lift*float4(color,.38*inside+.23*edge+.12*crest*inside);");
	const TCHAR* Rise = TEXT(
		"float slot=floor(UV.y*.5)-1.;float a=slot*1.04719755;\n"
		"float t=smoothstep(.013,.31,Phase-.051*abs(slot-2.5));\n"
		"return (UV.y<1.5 || slot>5.5)?float3(0.,0.,0.):float3(-29.*cos(a),-29.*sin(a),-74.)*(1.-t);");
	return MakeStreakMaterial(TEXT("M_Aegis"), *Stroke, 0.f, false, BLEND_AlphaComposite, nullptr, Rise);
}

UStaticMesh* BuildAegis(UMaterialInterface& Material)
{
	FSkillStrips Batch;
	for (int32 I = 0; I < 6; ++I)
	{
		const float A = UE_TWO_PI * I / 6.f;
		const FVector3f Axis(FMath::Cos(A), FMath::Sin(A), 0.f);
		const FVector3f Base = Axis * 92.f + FVector3f(0.f, 0.f, 12.f);
		Batch.Strip(Base, Base + FVector3f(0.f, 0.f, 128.f), FVector3f(-Axis.Y, Axis.X, 0.f) * 54.f, I);
	}
	return Batch.Finish(TEXT("/Game/Effects/SM_Aegis"), Material);
}


// 시전 중에는 바닥만 조이고, 회복이 확정되면 세 가닥의 빛이 교대로 올라간다.
UMaterial* HealingSurface()
{
	const FString Stroke = BoonSurface() + TEXT(
		"if(slot<2.5){\n"
		" float advance=Phase*1.57-.055*slot; float age=advance-h;\n"
		" float life=smoothstep(-.1,.058,age)*(1.-smoothstep(.086,.51,age));\n"
		" float taper=smoothstep(0.,.11,h)*(1.-smoothstep(.84,1.,h));\n"
		" float core=exp2(-38.*w*w); float aura=exp2(-3.3*w*w);\n"
		" float wire=exp2(-39.*abs(w-.45+.14*sin(12.*h+slot)));\n"
		" float3 gleam=lerp(Tint.rgb,gold,.36*h+.21*slot);\n"
		" return Power*life*taper*float4(gleam*(.93*core+.27*aura)+gold*wire,.37*aura);\n"
		"}\n"
		"float v=h*2.-1.; float q=abs(w)+.7*abs(v);\n"
		"float age=(Phase-.26*seed)*1.49;\n"
		"float t=Power*smoothstep(0.,.31,age)*(1.-smoothstep(.64,1.,age));\n"
		"float kernel=exp2(-5.*q*q);float inner=1.-smoothstep(.04,.24,q);\n"
		"float ray=exp2(-35.*min(abs(w),abs(v))-3.*q);\n"
		"return t*float4(lerp(Tint.rgb,gold,seed)*(.44*kernel+1.26*ray)+float3(6.,6.,4.)*inner,.32*kernel);");
	const TCHAR* Rise = TEXT(
		"float slot=floor(.5*UV.y)-1.; float seed=frac(slot*.618034+.28);\n"
		"float t=saturate((Phase-.26*seed)*1.49);\n"
		"return slot<2.5?float3(0.,0.,0.):float3(8.*cos(t*8.+slot),8.*sin(t*8.+slot),(t-1.)*(94.+63.*seed));");
	return MakeStreakMaterial(TEXT("M_Wellspring"), *Stroke, 0.f, false, BLEND_AlphaComposite, nullptr, Rise);
}

UStaticMesh* BuildWellspring(UMaterialInterface& Material)
{
	FSkillStrips Batch;
	for (int32 I = 0; I < 3; ++I)
	{
		int32 Previous = INDEX_NONE;
		constexpr int32 Steps = 32;
		for (int32 K = 0; K <= Steps; ++K)
		{
			const float H = static_cast<float>(K) / Steps;
			const float A = I * (UE_TWO_PI / 3.f) + 4.68f * H;
			const float Radius = 43.f + 29.f * FMath::Sin(H * UE_PI);
			const FVector3f Axis(FMath::Cos(A), FMath::Sin(A), 0.f);
			const FVector3f Center = Axis * Radius + FVector3f(0.f, 0.f, 6.f + 201.f * H);
			const FVector3f Wide = Axis * 7.f + FVector3f(0.f, 0.f, 18.f);
			Previous = Batch.Pair(Center, Wide, H, I, Previous);
		}
	}
	for (int32 I = 0; I < 31; ++I)
	{
		const float A = I * 2.39996f;
		const FVector3f Axis(FMath::Cos(A), FMath::Sin(A), 0.f);
		const float Step = FMath::Frac(.618034f * (I + 3) + .28f);
		const FVector3f Center = Axis * (49.f + 31.f * FMath::Sin(I * 3.02f)) + FVector3f(0.f, 0.f, 116.f + 63.f * Step);
		const FVector3f Up = FVector3f(0.f, 0.f, 10.f + 7.f * Step) - Axis * 6.f;
		Batch.Strip(Center - Up, Center + Up, FVector3f(-Axis.Y, Axis.X, 0.f) * (7.f + 6.f * Step), I + 3);
	}
	return Batch.Finish(TEXT("/Game/Effects/SM_Wellspring"), Material);
}

// 양옆의 긴 깃부터 안쪽으로 시차를 두고 펼친다. 끝을 휘게 하고, 깃대 양쪽 잔가지의 간격도 나눈다.
UMaterial* HawkSurface()
{
	const FString Stroke = BoonSurface() + TEXT(
		"float i=floor(slot*.5); float t=(Phase-.031*i)*1.37;\n"
		"float open=smoothstep(.03,.41,t);float retract=smoothstep(.63,1.,t);\n"
		"float reach=1.-smoothstep(open-.055,open+.028,h);\n"
		"float show=Power*reach*smoothstep(retract-.015,retract+.18,h);\n"
		"float b=w+.68*sin(h*3.14159)-.13; float side=abs(b);\n"
		"float gap=frac(12.*h-.93*side+.16*sin(13.*h+seed*5.)+.23*step(0.,b));\n"
		"float vane=pow(saturate(sin(h*3.14159)),.87)*(.53-.27*smoothstep(.69,.988,gap));\n"
		"float wing=1.-smoothstep(-.03,.056,side-vane);\n"
		"float spine=exp2(-28.*side);float barbs=smoothstep(.58,.84,gap)*wing;\n"
		"float rim=exp2(-31.*abs(side-vane))*(1.-smoothstep(.76,1.,h));\n"
		"float fire=exp2(-35.*abs(h-open));\n"
		"float3 color=Tint.rgb*(.14*wing+.25*barbs+.38*rim+.79*spine)+gold*(.44*rim+1.17*spine+.55*fire*wing);\n"
		"float glitter=exp2(-113.*abs(h-.7-.27*sin(4.*t-i*1.7)) - 4.*side);\n"
		"color+=gold*glitter*1.37;\n"
		"return show*float4(color,.68*wing+.23*rim);");
	const TCHAR* Fan = TEXT(
		"float slot=floor(.5*UV.y)-1.; float t=(Phase-.031*floor(slot*.5))*1.37;\n"
		"float hand=4.*frac(slot*.5)-1.;float arc=smoothstep(.012,.42,t);\n"
		"float drift=smoothstep(.43,1.,t);\n"
		"return UV.y<1.5?float3(0.,0.,0.):float3(0.,-hand*38.*UV.x*(1.-arc),UV.x*(-42.*(1.-arc)+19.*drift));");
	return MakeStreakMaterial(TEXT("M_Hawk"), *Stroke, 0.f, false, BLEND_AlphaComposite, nullptr, Fan);
}

UStaticMesh* BuildHawk(UMaterialInterface& Material)
{
	FSkillStrips Batch;
	for (int32 I = 0; I < 7; ++I)
	{
		for (int32 J = 0; J < 2; ++J)
		{
			const float Sign = J ? 1.f : -1.f;
			const FVector3f Base(-21.f, Sign * (16.f + 2.25f * I), 138.f - 3.2f * I);
			const FVector3f Tip(-63.f + 7.f * I, Sign * (148.f - 13.f * I), 217.f - 22.f * I);
			const FVector3f Side = FVector3f::CrossProduct(Tip - Base, FVector3f(Sign, 0.f, 0.f)).GetSafeNormal();
			Batch.Strip(Base, Tip, Side * (22.f - 1.55f * I), 2*I + J);
		}
	}
	return Batch.Finish(TEXT("/Game/Effects/SM_Hawk"), Material);
}


bool BuildBash(UMmoCues& Cues, UMaterialInterface& Surface)
{
	FMmoCueRow* Motion = Cues.Rows.FindByPredicate([](const FMmoCueRow& Row)
	{
		return Row.Cue == EMmoCue::SkillCast && Row.Kind == 0 && Row.Key == 102;
	});
	// 앞의 여섯 칸은 수호용이다. 일곱 번째 칸은 손목 앞에서 펼치는 단일 방패다.
	FSkillStrips Batch;
	Batch.Strip({15.f, 0.f, -61.f}, {15.f, 0.f, 46.f}, {0.f, 52.f, 0.f}, 6);
	UStaticMesh* Shield = Batch.Finish(TEXT("/Game/Effects/SM_Bash"), Surface);
	if (!Motion || !Shield)
	{
		return false;
	}
	FMmoFxLayer Plate;
	Plate.Mesh = Shield;
	Plate.Material = &Surface;
	Plate.Color = FLinearColor(.77f, 3.13f, 6.86f);
	Plate.From = FVector(6.f, 0.f, 0.f);
	Plate.Delay = .036f;
	Plate.Duration = .605f;
	Plate.StartScale = FVector(.42);
	Plate.EndScale = FVector(1.13);
	Plate.FadeIn = .135f;
	Plate.FadeOut = .255f;
	Motion->Layers = { Plate };
	return true;
}

bool RefinePlayerBoons(UMmoCues& Cues)
{
	UStaticMesh* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
	if (!Plane)
	{
		return false;
	}
	for (const int32 Id : { 103, 203, 303 })
	{
		auto RowFor = [&](EMmoCue Cue)
		{
			return Cues.Rows.FindByPredicate([&](const FMmoCueRow& Row)
			{
				return Row.Cue == Cue && Row.Kind == 0 && Row.Key == Id;
			});
		};
		const bool bKnight = Id == 103;
		const bool bHeal = Id == 203;
		FMmoCueRow* Bloom = RowFor(bHeal ? EMmoCue::SkillHit : EMmoCue::SkillCast);
		UMaterial* Surface = bKnight ? AegisSurface() : bHeal ? HealingSurface() : HawkSurface();
		if (!Bloom || !Surface)
		{
			return false;
		}
		UStaticMesh* Shape = bKnight ? BuildAegis(*Surface) : bHeal ? BuildWellspring(*Surface) : BuildHawk(*Surface);
		if (!Shape || (bKnight && !BuildBash(Cues, *Surface)))
		{
			return false;
		}
		FMmoFxLayer Seal;
		Seal.Mesh = Plane;
		Seal.Material = Surface;
		Seal.bGround = true;
		Seal.Color = bKnight ? FLinearColor(.41f, 2.35f, 6.68f) :
			bHeal ? FLinearColor(.51f, 5.98f, 2.38f) : FLinearColor(.18f, 4.09f, 2.47f);
		Seal.From = Seal.To = FVector(0., 0., -93.);
		Seal.StartScale = Seal.EndScale = bKnight ? FVector(2.6, 2.6, 1.) : FVector(2.24, 2.24, 1.);
		Seal.Duration = bKnight ? 1.3f : bHeal ? 1.1f : 1.08f;
		Seal.FadeIn = .058f;
		Seal.FadeOut = .37f;
		FMmoFxLayer Body = Seal;
		Body.Mesh = Shape;
		Body.bGround = false;
		Body.StartScale = Body.EndScale = FVector::OneVector;
		Bloom->Effect.Reset();
		Bloom->Layers = { Seal, Body };
		if (bHeal)
		{
			FMmoCueRow* Preparing = RowFor(EMmoCue::SkillCharge);
			if (!Preparing)
			{
				return false;
			}
			Seal.bHold = true;
			Seal.StartScale = FVector(2.8, 2.8, 1.);
			Seal.EndScale = FVector(1.46, 1.46, 1.);
			Seal.Duration = 1.f;
			Seal.FadeOut = .09f;
			Preparing->Layers = { Seal };
		}
	}
	return true;
}
