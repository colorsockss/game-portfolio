// 전투 구역의 공기에 떠 있는 것들. MmoMapCommandlets의 AddAir와 AddPropLight가 놓는다.
// 자리·개수·크기·움직임·빛은 모두 둥근 점과 각진 조각이던 때의 식 그대로 두고 그림만 바꾼다. 움직임까지 바꾸면 화면의 느낌이 달라진다.
// 모양은 흑백 아틀라스 mmo/art/effects/zone_air.png(4×4칸)에서 읽는다. 진행도 칸의 정수부가 모양의 번호(EAir)이고 소수부는 물체마다 어긋나는 시차다.

/** Motion은 진행도와 자리 p, Size는 반지름(cm), Light는 빛이다. m은 모양의 밝기, d는 가운데에서 1인 둥근 빛, pick이 음수면 예전의 둥근 점이다. */
bool MakeAir(const TCHAR* Name, UTexture2D& Pictures, const TCHAR* Motion, const TCHAR* Size, const TCHAR* Light, EBlendMode Blend)
{
	const FString Look = FString(Motion) + TEXT(
		"const float3 cells[8] = { float3(-1.,-1.,-1.), float3(0.,12.,1.), float3(2.,3.,13.), float3(4.,4.,4.), float3(5.,5.,5.), float3(8.,14.,8.), float3(9.,15.,9.), float3(10.,10.,10.) };\n"
		"float kind = floor(t), pick = cells[int(kind)][int(r.x*2.999)];\n");
	return MakeSwarm(Name, false, *(FString(Motion) + TEXT("p = path;")),
		*(Look + TEXT(
			// 꽃잎·잎·눈은 아무 쪽으로나 기울고, 홀씨·도깨비불·별빛은 바로 선다.
			"float loose = kind == 1. || kind == 2. || kind == 6. ? 1. : 0., spin = loose*r.z*6.2832+(.2+.4*loose)*sin(T*.8+r.x*20.);\n"
			"corner = float2(corner.x*cos(spin)-corner.y*sin(spin),corner.x*sin(spin)+corner.y*cos(spin));\n") + Size),
		*(Look + TEXT(
			"float2 q = float2(v,1.-2.*s);\n"
			"float d = saturate(1.-length(q)), m = 0.;\n"
			"if (pick >= 0.) m = Texture2DSampleBias(Noise,NoiseSampler,(float2(fmod(pick,4.),floor(pick/4.+.01))+clamp(q/1.4+.5,.004,.996))/4.,-.6).r;\n") + Light),
		// 공기의 빛은 맵의 색이라 노출을 되돌리지 않는다.
		Blend, &Pictures, 0.f, nullptr, ESwarmColor::VividFlat) != nullptr;
}

bool BuildZoneAir()
{
	UTexture2D* Pictures = ImportParticle(TEXT("zone_air"));
	if (!Pictures)
	{
		return false;
	}
	const FString Clock(TEXT("float T = ResolvedView.GameTime;\n"));
	// 천천히 감돌며 떠오르는 빛 점.
	const FString Rise = Clock + TEXT("float y = frac(T*(.05+.05*r.w)+r.z+t);\n");
	const bool bMote = MakeAir(TEXT("M_VfxMote"), *Pictures, *(Rise + TEXT(
		"float a = r.x*6.2832+(r.w-.5)*5.*y, reach = 60.+230.*r.y;\n"
		"float3 path = float3(cos(a)*reach,sin(a)*reach,12.+(60.+170.*r.w)*y+14.*sin(y*17.+r.x*30.));\n")),
		TEXT("w = h = (id < 40. ? 1. : 0.)*(6.+9.*r.y*r.w)*sin(3.1416*y)*(.6+.4*sin(T*(1.+2.*r.w)+r.x*40.));"),
		TEXT("float3 light = pick < 0. ? Tint*(d*d*.55+pow(d,5.)*1.4)+pow(d,9.)*2.2 : Tint*(d*d*.3+m*1.9)+m*d*d*2.2;\n"
			"return Power*light;"), BLEND_Additive);
	// 구역 전체(한 변 36 m)에 흩어진 조각의 처음 자리. 장식 메시(details.py의 fleck)에 들어 있던 것과 같은 범위다.
	const FString Spread = Clock + TEXT(
		"float4 u = frac(r*float4(7.,11.,13.,17.)+frac(t)*float4(5.3,9.7,3.1,7.9));\n"
		"float wind = T*.89+u.w*6.2832; float3 path = float3((u.xy-.5)*3600.,20.+460.*u.z);\n");
	// 제자리 둘레를 떠도는 빛.
	const bool bDrift = MakeAir(TEXT("M_VfxDrift"), *Pictures, *(Spread + TEXT("path += float3(34.*sin(wind),27.*cos(wind*1.7),15.*sin(wind*1.4));\n")),
		TEXT("w = h = (id < 62. ? 1. : 0.)*(kind == 7. ? 1.5 : 1.)*(5.6+7.6*r.y);"),
		TEXT("float halo = d*(2.-d);\n"
			"return float4(Power*Tint*4.4*(.78+.22*sin(r.w*57.+T*2.7))*(m*(1.+d*d)+halo*halo*(kind == 7. ? .07 : .2)),0.);"), BLEND_AlphaComposite);
	// 흔들리며 떨어지는 조각.
	const bool bFall = MakeAir(TEXT("M_VfxFall"), *Pictures, *(Spread + TEXT(
		"float fall = frac(T*.21+u.w);\n"
		"path += float3(34.*sin(wind),27.*cos(wind*1.7)+54.*(fall-.5),(.5-fall)*235.);\n")),
		TEXT("w = h = (id < (kind == 2. ? 62. : 87.) ? 1. : 0.)*(5.4+(kind == 1. ? 15. : 7.4)*r.y)*smoothstep(0.,.08,min(fall,1.-fall));"),
		TEXT("return Power*float4(Tint*(.7+.3*m),1.)*smoothstep(.10,.62,m);"), BLEND_AlphaComposite);
	return bMote && bDrift && bFall;
}
