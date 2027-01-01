// 직업 스킬 열여덟의 이펙트가 쓰는 재질. MmoPlayerVfx.inl 다음에 넣는다.
// 스킬마다 그 이름이 되는 형체 하나와 색 하나만 둔다. 흰 심은 0.1초 안에 식고, 남는 것은 가늘고 어둡다. 형체를 다른 스킬과 돌려 쓰지 않는다.

/** p에 월드 방향의 어긋남 o(cm)를 층의 자리로 바꿔 더한다. */
constexpr const TCHAR* LocalAxes =
	TEXT("float3 X = TransformLocalVectorToWorld(Parameters,float3(1.,0.,0.)), Y = TransformLocalVectorToWorld(Parameters,float3(0.,1.,0.)), Z = TransformLocalVectorToWorld(Parameters,float3(0.,0.,1.));\n"
		"p += float3(dot(o,X)/dot(X,X),dot(o,Y)/dot(Y,Y),dot(o,Z)/dot(Z,Z))*length(X);");

/** Strands는 휘는 가닥 24줄, Dots는 카메라를 보는 판 110장, Sheet는 굽은 면(SM_VfxSheet 한 장, SM_VfxPanes 열두 장)이다. Sheet의 v는 0–1이다. */
enum class ESwarmShape { Strands, Dots, Sheet };

bool AddSkillSurfaces(FVfxKit& Kit, UTexture2D* Streaks)
{
	bool bGood = true;
	// Pixel은 세기와 가림을 돌려준다(Tone). bPainted이면 빛나지 않는 것이라 색과 투명도를 그대로 돌려준다.
	const auto Add = [&](const TCHAR* Name, ESwarmShape Shape, bool bPainted, const TCHAR* Path, const TCHAR* Size, const TCHAR* Pixel)
	{
		const bool bSheet = Shape == ESwarmShape::Sheet;
		const FString Motion = bSheet ? SheetMotion(Path) : SwarmMotion(Shape == ESwarmShape::Strands, Path, Size);
		const FString Shade = FString(TEXT("float id = floor(UV.x*.5+.01), s = saturate(UV.x-2.*id), v = ")) + (bSheet ? TEXT("UV.y") : TEXT("UV.y*2.-1.")) +
			TEXT(", t = Phase;\nfloat4 r = Seed;\n") + Pixel;
		UMaterial* Material = MakeStreakMaterial(*(FString(TEXT("M_Vfx")) + Name), bPainted ? *Finish(*Shade, TEXT("half4"), TEXT("return lit_;")) : *Tone(*Shade),
			0.f, BLEND_AlphaComposite, Streaks, *Motion, true);
		Kit.Surfaces.Add(Name, Material);
		bGood &= Material != nullptr;
	};
	// 101 베기: 칼이 지나간 길에 곧게 그어지는 빛 한 줄. 곧 두 입술로 벌어지고 조각으로 뜯겨 칼이 가던 쪽으로 흩어진다.
	Add(TEXT("Edge"), ESwarmShape::Strands, false,
		*(FString(TEXT("float draw_ = 1.-exp2(-34.*t), gap = 13.*smoothstep(.14,.75,t); float a = (r.x-.5)*330.; float k = max(t-.05,0.);\n"
			"p = id < 3. ? float3((e-.44)*390.*(.35+.65*draw_)+20.*t,0.,0.) : float3(a+(e-.5)*(26.+66.*r.y)*(1.-.4*t)+(90.+330.*r.z)*(1.-exp2(-5.*k)),(r.w-.5)*60.*k,40.*k*(r.y-.5));\n"
			"float3 o = normalize(cross(ResolvedView.ViewForward,TransformLocalVectorToWorld(Parameters,float3(1.,0.,0.))))*(id < 1. ? 0. : id < 2. ? gap : id < 3. ? -gap : (r.y-.5)*170.*(1.-exp2(-4.*k)))-60.*ResolvedView.ViewForward;\n")) + LocalAxes),
		TEXT("float lens_ = pow(saturate(s*2.6),.8)*pow(saturate((1.-s)*1.5),1.1); w = id < 1. ? 9.5*lens_*exp2(-4.6*t) : id < 3. ? 6.*lens_*smoothstep(.02,.12,t)*(1.-.8*t) : id < 12. ? (1.2+2.*r.w)*sin(3.1416*s)*step(.05,t)*(1.-smoothstep(.55,1.,t+.3*r.x)) : 0.;"),
		TEXT("float3 k_ = tex(float2(s*1.3+r.x,v*.18+r.y)); float eat = id < 3. ? smoothstep(t*1.35-.45,t*1.35-.25,.7*k_.g+.3*k_.b+.15*s) : 1.;\n"
			"float c_ = exp2(-7.*v*v); return Power*eat*(id < 1. ? float2(c_*2.5,.0) : id < 3. ? float2((c_*(.34+.5*k_.r)+exp2(-30.*v*v)*.9)*(.35+1.*exp2(-4.*t)),.5*c_*(1.-t)) : float2(exp2(-3.*v*v)*(.3+1.2*exp2(-9.*t)),.4));"));
	// 103 수호: 몸을 둘러싸는 유리 방패 여섯 장. 높이를 엇갈려 윗변이 고리로 이어져 보이지 않는다. 땅에서 차례로 솟아 맞물렸다가 몸으로 스민다. 카메라 쪽 석 장은 옅게 두어 안의 기사가 비친다.
	Add(TEXT("Plates"), ESwarmShape::Sheet, false,
		TEXT("float on = step(id,5.5), late = fmod(id*5.,6.)*.035, up = 1.-pow(1.-saturate((t-late)*6.),3.), in_ = smoothstep(.72,1.,t), a = id*1.0472+.35*in_; float R = lerp(lerp(150.,104.,up),46.,in_*in_), x = (s-.5)*102.*lerp(1.,.55,in_), z = -96.+v*(204.-46.*fmod(id,2.))*lerp(1.,.82,in_)-110.*(1.-up);\n"
			"float bow = R*(1.+.10*(v-.5))-.0036*x*x; p = on*float3(cos(a)*bow-sin(a)*x,sin(a)*bow+cos(a)*x,z);"),
		nullptr,
		TEXT("float x = s*2.-1., hw = v > .50 ? 1. : pow(saturate(v/.50),.60); float edge = min((hw-abs(x))*.5,(1.-v-.13*pow(abs(x),1.6))*1.2);\n"
			"float3 k_ = tex(float2(x*.12+id*.37,v*.5-t*.2)), n_ = tex(float2(v*.5+id*.21,x*.10+.3)); float on = step(0.,edge)*step(id,5.5), late = fmod(id*5.,6.)*.035, since = max(t-late,0.);\n"
			"float day_ = saturate((clamp(1./max(ResolvedView.PreExposure,.05),1.,2.6)-1.)*.9), a = id*1.0472, near_ = saturate(.5-.62*dot(TransformLocalVectorToWorld(Parameters,float3(cos(a),sin(a),0.)),ResolvedView.ViewForward));\n"
			"float rim = exp2(-pow(edge*27.,2.))*(1.-.55*smoothstep(.80,.93,v)), groove = exp2(-pow((edge-.10)*64.,2.)), spine = exp2(-pow(x*24.,2.))*step(.12,edge), glint = exp2(-300.*pow(v+.28*x-2.9*(since-.12),2.)), born = exp2(-16.*since), left = 1.-smoothstep(.72,1.,t), lock = exp2(-pow((t-.27)*17.,2.));\n"
			"float face = (x > 0. ? .13 : .07)+.09*n_.g*v+.06*v*v;\n"
			"return Power*on*left*lerp(1.,.55,near_)*step(.001,since)*float2(face*(edge > .10 ? 1. : 1.6)+rim*(.62+(2.2*born+2.*lock)*(1.-.5*day_)+1.3*glint)+.22*lock*(1.-.6*day_)*(.4+k_.g)+(groove*.14+spine*.24)*(1.+3.*glint)+glint*(.14+.20*k_.g),lerp(.66,.22,near_));"));
	// 201 마력탄의 앞 판. 사용자가 남겨 두라고 해 지우지 않는다(지금은 쓰지 않음). 날아간 쪽으로 몸을 꿰뚫고 나가는 보랏빛 수정 바늘. 한 면은 밝고 한 면은 어두우며, 멎었다가 토막으로 부서져 떨어진다.
	Add(TEXT("Needle"), ESwarmShape::Strands, false,
		TEXT("float z = r.y*1.5-.62, a = r.x*6.2832, c = sqrt(saturate(1.-z*z)); float3 dir = normalize(float3(1.5+1.3*r.z,cos(a)*c,z*.8+.22)); float L = (id < 4. ? 255. : 90.+130.*r.w)*(1.-exp2(-60.*t)), fall = max(t-.5-.1*r.z,0.);\n"
			"p = float3(0.,cos(a)*c,z)*(10.+26.*r.w)+dir*(-34.+(L+34.)*e+90.*fall)-float3(0.,0.,340.*fall*fall);"),
		TEXT("w = (id < 4. ? 7.5 : 4.+5.*r.w)*pow(saturate(1.-s),.75)*smoothstep(-.12,.10,s)*(1.-smoothstep(.82,1.,t));"),
		TEXT("float3 k_ = tex(float2(s*.5+r.x,v*.3+r.y)); float cut = floor(s*(5.+4.*r.w)+r.x*3.), gone = step(frac(sin(cut*7.3+id*3.1)*41.7)*.42+.50,t), day_ = saturate((clamp(1./max(ResolvedView.PreExposure,.05),1.,2.6)-1.)*.9), hot_ = exp2(-7.*t)*(1.-.45*day_);\n"
			"float ridge = exp2(-60.*pow(v-.12,2.)), rim = smoothstep(.72,.95,abs(v)); return Power*(1.-gone)*float2(((v > .12 ? .32 : .13)+.12*k_.g)*(id < 2. ? 1. : smoothstep(.22,.50,s))+(ridge*(.90+3.8*hot_)+rim*(.30+1.*hot_))*(id < 2. ? smoothstep(.10,.50,s) : smoothstep(.30,.62,s))*(1.-.30*day_)+hot_*.10*(1.-s),.86*(id < 2. ? smoothstep(.10,.30,s) : smoothstep(.22,.50,s)));"));
	// 203 치유: 머리 위에서 몸을 감아 내려와 가슴으로 스미는 얇은 비단 자락 네 가닥.
	Add(TEXT("Silk"), ESwarmShape::Sheet, false,
		TEXT("float on = step(id,3.5), y = saturate(t*1.18-id*.06), u = saturate(y*1.95-(1.-s)*.95), a = id*1.571+u*4.6-t*.7, R = lerp(128.,34.,smoothstep(0.,.55,u))*(.45+.55*smoothstep(0.,.22,u))*(1.-.75*smoothstep(.72,1.,u)), W = (id < 2. ? 84. : 54.)*pow(saturate(4.*s*(1.-s)),.45);\n"
			"p = on*(float3(cos(a)*R,sin(a)*R,lerp(222.,-46.,smoothstep(0.,.86,u))+54.*smoothstep(.72,1.,u)+7.*sin(s*9.-t*8.+id*2.))+(v-.5)*W*float3(cos(a)*.42,sin(a)*.42,.91));"),
		nullptr,
		TEXT("float y = saturate(t*1.18-id*.06), u = saturate(y*1.95-(1.-s)*.95); float3 k_ = tex(float2(s*.75-t*.35+id*.23,v*.30+id*.17)); float x = abs(v*2.-1.), tail = smoothstep(.0,.30,s-.35*(1.-k_.g)), show = step(id,3.5)*smoothstep(0.,.05,u)*(1.-smoothstep(.90,1.,u))*smoothstep(1.,.97,s);\n"
			"float hem = exp2(-1100.*pow(x-.92,2.)), head = pow(s,7.), fold = .5+.5*sin(v*7.+s*5.-t*6.+id);\n"
			"return Power*show*tail*float2(.08+.55*k_.g*k_.g*fold+1.1*k_.r*k_.r*k_.r+hem*(1.35+1.6*head)+head*.42,.14+.36*k_.g);"));
	// 실이 스민 가슴의 한 번 박동. 고리가 아니라 안에서 밖으로 풀리는 결이다.
	Add(TEXT("Heart"), ESwarmShape::Dots, false,
		*(FString(TEXT("p = ResolvedView.ViewForward*0.; float3 o = -40.*ResolvedView.ViewForward;\n")) + LocalAxes),
		TEXT("w = id < 1. ? 150. : 0.; h = w;"),
		TEXT("float2 q = float2(v,s*2.-1.); float d = length(q), a_ = atan2(q.y,q.x)*.159155+.5; float3 k_ = texl(float2(d*.35-t*.5,a_*2.),0.); float reach = .16+.80*(1.-exp2(-5.*t)); float beam = pow(saturate(k_.r*1.4),2.)*exp2(-14.*pow(d/reach-.72,2.));\n"
			"return Power*(1.-smoothstep(.8,.98,d))*float2(exp2(-170.*d*d)*2.6*exp2(-5.*t)+beam*1.25*(1.-t),0.);"));
	// 205 화염구: 지팡이 끝에서 자라는 불덩이. 속이 하얗게 끓고, 식은 껍질이 갈라지며, 둘레의 불혀가 위로 핥는다.
	Add(TEXT("Fireseed"), ESwarmShape::Dots, false,
		*(FString(TEXT("p = 0.; float3 o = -30.*ResolvedView.ViewForward+36.*ResolvedView.ViewUp;\n")) + LocalAxes),
		TEXT("w = id < 1. ? 100. : 0.; h = id < 1. ? 136. : 0.;"),
		TEXT("float2 c0 = float2(v*100.,(s*2.-1.)*136.+36.); s = saturate(c0.y*.005+.5); v = c0.x*.01;\n"
			"float2 q = float2(v,s*2.-1.); float T = ResolvedView.GameTime+r.x*9., d = length(q)*1.75, z = sqrt(saturate(1.-d*d)), a_ = atan2(q.y,q.x)*.159155+.5; float2 m_ = q*1.75/(1.+z);\n"
			"float3 n_ = texl(m_*.30+float2(T*.34,T*.15),0.), k_ = texl(m_*.62+float2(T*.62,-T*.21)+.45*n_.gb,0.), c_ = texl(float2(d*.30-T*.8,a_*2.+.15*d),0.); float ball = smoothstep(1.02,.94,d+.52*(1.-c_.b)-.20), melt = n_.b*.55+k_.b*.45, crack = smoothstep(.38,.58,melt), white = smoothstep(.52,.70,melt);\n"
			"float day_ = saturate((clamp(1./max(ResolvedView.PreExposure,.05),1.,2.6)-1.)*.9), lick = smoothstep(.0,.22,1.62-d-1.15*(1.-c_.b)-.12*c_.g)*(1.-ball)*step(.9,d);\n"
			"float2 ball_ = float2(ball*(.12+.34*crack*(.4+.6*z)+.95*white*z+.98*exp2(-3.*d*d)*(.35+.75*crack))*(1.-.30*day_)+lick*(.42-.20*(d-1.)),max(ball*.95,lick*.5)/(1.-.75*day_));\n"
			"float2 b2 = c0*.01; float up = b2.y; float2 g1 = texl(float2(b2.x*.42+r.y,-b2.y*.22+T*.85),0.).gb, g2 = texl(float2(b2.x*.95+.3*g1.x,-b2.y*.46+T*1.5),0.).gb; float flow = g1.y*.6+g2.y*.4, half_ = up < 0. ? sqrt(saturate(1.-up*up*2.2))*.68 : .68*pow(saturate(1.-up/1.66),.8);\n"
			"float edge = half_*(1.12-.55*saturate(up)*(1.-g2.x))-abs(b2.x), fire = smoothstep(0.,.05,edge)*smoothstep(0.,.07,flow-lerp(-.1,.62,saturate(up*.66)))*(1.-ball*.93);\n"
			"return Power*(ball_*float2(1.,1.)+fire*float2((.09+.36*saturate(edge*2.2)*(1.-.5*saturate(up)))*(1.-.30*day_),.7*(1.-.4*saturate(up))));"));
	// 던진 불덩이. 머리가 가장 뜨겁고 불꼬리가 뒤로 갈수록 혀처럼 갈라지며 불티를 떨군다. 탄은 겹 하나로만 그려야 한다.
	Add(TEXT("Fireball"), ESwarmShape::Strands, false,
		*(FString(TEXT("float k = id-2.; float3 o = id > .5 && id < 1.5 ? ResolvedView.ViewUp*(e*2.-1.)*52.-46.*ResolvedView.ViewForward : id < .5 ? -20.*ResolvedView.ViewForward : 0.; float a = r.x*6.2832, y = frac(ResolvedView.GameTime*(2.2+1.6*r.w)+r.y);\n"
			"float back = min(255.,24.+57.*t); p = id < .5 ? float3(lerp(-back,46.,e),(1.-e)*(1.-e)*16.*sin(ResolvedView.GameTime*19.+e*5.),(1.-e)*(1.-e)*12.*cos(ResolvedView.GameTime*16.+e*4.)) : id < 1.5 ? 0. : float3(-30.-y*back-(1.-e)*(14.+20.*r.z),cos(a)*(18.+44.*y*r.z),sin(a)*(18.+44.*y*r.z)-26.*y*y);\n")) + LocalAxes),
		TEXT("float y = frac(ResolvedView.GameTime*(2.2+1.6*r.w)+r.y); w = id < .5 ? 66. : id < 1.5 ? 52. : id < 14. ? (1.3+1.9*r.w)*(1.-y) : 0.;"),
		TEXT("float2 q = float2(v,s*2.-1.); float T = ResolvedView.GameTime+r.x*9., d = length(q)*1.75, z = sqrt(saturate(1.-d*d)), a_ = atan2(q.y,q.x)*.159155+.5; float2 m_ = q*1.75/(1.+z);\n"
			"float3 n_ = texl(m_*.30+float2(T*.34,T*.15),0.), k_ = texl(m_*.62+float2(T*.62,-T*.21)+.45*n_.gb,0.), c_ = texl(float2(d*.30-T*.8,a_*2.+.15*d),0.); float ball = smoothstep(1.02,.94,d+.52*(1.-c_.b)-.20), melt = n_.b*.55+k_.b*.45, crack = smoothstep(.38,.58,melt), white = smoothstep(.52,.70,melt);\n"
			"float day_ = saturate((clamp(1./max(ResolvedView.PreExposure,.05),1.,2.6)-1.)*.9), lick = smoothstep(.0,.22,1.62-d-1.15*(1.-c_.b)-.12*c_.g)*(1.-ball)*step(.9,d);\n"
			"float2 ball_ = float2(ball*(.12+.34*crack*(.4+.6*z)+.95*white*z+.98*exp2(-3.*d*d)*(.35+.75*crack))*(1.-.30*day_)+lick*(.42-.20*(d-1.)),max(ball*.95,lick*.5)/(1.-.75*day_));\n"
			"float back = min(255.,24.+57.*t), a2 = (1.-s)*(back+46.), b2 = v*66., u = saturate((a2-46.)/back); float2 f1 = texl(float2(a2*.0021-T*1.55,b2*.0052+r.y),0.).gb, f2 = texl(float2(a2*.0046-T*2.7,b2*.011+.25*f1.x+r.z),0.).gb;\n"
			"float half_ = a2 < 46. ? sqrt(saturate(1.-(46.-a2)*(46.-a2)/2116.))*43. : 43.*pow(1.-u,.62)+9.*u, flow = f1.y*.62+f2.y*.38, edge = half_*(1.05-.9*u*(1.-flow)-.30*(1.-f2.x))-abs(b2), gap = flow-lerp(-.2,.52,u*u*(1.8-.8*u));\n"
			"float body = smoothstep(0.,5.,edge)*smoothstep(0.,.07,gap), mid = saturate(edge/max(half_,1.));\n"
			"float2 tail_ = float2(body*(.10+.42*pow(mid,1.2)*(1.-.45*u)+1.25*exp2(-5.5*u)*mid*mid+.30*smoothstep(.55,.85,f2.x)*(1.-u))*(1.-.28*day_),body*.86*(1.-.6*u));\n"
			"return Power*(id < .5 ? tail_ : id < 1.5 ? ball_ : saturate(1.-v*v)*float2(.9*pow(s,1.5),.2));"));
	// 맞은 자리에서 대상의 등 뒤로 쏟아지는 불혀. 하얗게 나가 위로 말리며 끝부터 갈라져 식는다. 흰 심은 혀마다 가는 줄로 둔다. 넓히면 겹친 혀가 한 덩어리로 뭉쳐 번진다.
	Add(TEXT("Fireburst"), ESwarmShape::Strands, false,
		TEXT("float a = (id+.7*r.x)*.4833, c = .30+.62*r.y, g = 1.-exp2(-8.5*t*(1.+.4*r.w)); float3 dir = normalize(float3(1.,cos(a)*c*1.25,.16+(sin(a)*.6+.4)*c)); float L = 150.+190.*r.z;\n"
			"p = float3(-26.,0.,0.)+dir*L*g*(.12+.88*e)+float3(0.,0.,(60.+80.*r.w)*t*e*e*2.4)+(1.-g*.4)*e*15.*float3(0.,sin(e*7.+id*2.-t*9.),cos(e*6.+id-t*8.));"),
		TEXT("w = id < 13. ? (21.+20.*r.w)*pow(saturate(s*3.2),.6)*pow(saturate(1.-s),.42)*(.55+.75*saturate(t*4.)) : 0.;"),
		TEXT("float day_ = saturate((clamp(1./max(ResolvedView.PreExposure,.05),1.,2.6)-1.)*.9), T = t*(1.5+.5*r.w)+r.x*5.; float2 f1 = texl(float2(s*.55-T*1.1,v*.17+r.y),0.).gb, f2 = texl(float2(s*1.1-T*1.7,v*.34+.2*f1.x+r.z),0.).gb; float flow = f1.y*.6+f2.y*.4;\n"
			"float eat = lerp(-.12,.92,saturate(t*1.12)*(.62+.38*s)), edge = 1.-abs(v)*(1.+.55*(1.-f2.x))-.10*s, body = smoothstep(0.,.10,edge)*smoothstep(0.,.07,flow-eat), cool = exp2(-5.*t);\n"
			"return Power*body*float2((.12+.44*edge*edge+.20*smoothstep(.55,.85,f2.x)+1.25*cool*pow(saturate(edge),3.))*(1.+.05*day_)*(1.-.45*t),.80*(1.-.5*t));"));
	// 206 정령 소환: 지팡이에 모인 빛이 정령이 설 땅으로 쏟아져 내린다. +X가 주인에게서 정령 쪽이다.
	Add(TEXT("Inrush"), ESwarmShape::Strands, false,
		TEXT("float y = saturate(t*1.35-r.z*.30-e*.26), go = y*y*(3.-2.*y), a = r.x*6.2832+y*4., d = (8.+26.*r.y)*(1.-go)+34.*(r.w-.35)*sin(3.1416*go);\n"
			"p = float3(-168.*(1.-go)+cos(a)*d,sin(a)*d,lerp(168.,-78.,pow(go,1.7))+cos(a*1.3)*d*.6);"),
		TEXT("float y = saturate(t*1.35-r.z*.30-s*.26); w = (id < 9. ? 1. : 0.)*(3.4+6.*r.w*r.w)*smoothstep(0.,.06,y)*(1.-smoothstep(.90,1.,y))*(1.-.7*s);"),
		TEXT("float3 k_ = tex(float2(s*.5-t+r.x,v*.06+r.y)); float c_ = saturate(1.-v*v), h_ = pow(1.-s,1.2)*smoothstep(0.,.06,s);\n"
			"return Power*float2(c_*h_*(.10+.40*k_.r)+exp2(-12.*v*v)*h_*1.15,.25*c_*h_);"));
	// 땅에서 선 빛 한 줄이 좌우로 찢겨 벌어진 틈. 가장자리만 희고 속은 어두워 앞에 선 정령이 도드라진다. 정령이 나오면 다시 닫힌다.
	Add(TEXT("Rift"), ESwarmShape::Sheet, false,
		*(FString(TEXT("float3 F = normalize(float3(ResolvedView.ViewForward.xy,0.)), o = step(id,.5)*(normalize(cross(float3(0.,0.,1.),F))*(s-.5)*260.+float3(0.,0.,v*340.-98.)+F*34.);\n")) + LocalAxes),
		nullptr,
		TEXT("float T = t*1., x0 = (s-.5)*260., y = v*340., shut = saturate((T-.66)/.15), top = 300.*(1.-exp2(-60.*T))*(1.-.92*shut*shut), h = saturate(y/300.), x = x0-9.*sin(h*4.2+.5)*h, side = x < 0. ? 0. : .5;\n"
			"float3 n_ = texl(float2(y*.0021+side*1.3,.13+side*.7+T*.07),2.5), f_ = texl(float2(y*.0085+side*1.7,.61-T*.18),2.);\n"
			"float pop = saturate((T-.07)/.10), open = (1.-pow(1.-pop,3.))*(1.+.12*saturate((T-.17)*2.5))*(1.-smoothstep(.50,.68,T));\n"
			"float shape = 168.*pow(h,.42)*pow(1.-h,.92), w = open*max(shape*(1.+.85*(n_.b-.42))+(f_.b-.45)*3.5*saturate(shape*.03),0.), d = w-abs(x), u = abs(x)/max(w,1.);\n"
			"float3 k_ = tex(float2(y*.0050+side*.3,u*.32-T*1.1)), q_ = tex(float2(abs(x)*.006+side,y*.0030-T*.8));\n"
			"float on = smoothstep(top,top-34.,y)*smoothstep(0.,16.,y), thick = lerp(1.5,.8+2.4*n_.g+.9*f_.g,pop), core = exp2(-pow(d/thick,2.)), in_ = smoothstep(-.6,.8,d);\n"
			"float peel = (1.-in_)*exp2(d/9.)*q_.r*pop, deep = in_*u*u, flash = exp2(-22.*max(T-.07,0.))*step(.07,T);\n"
			"float heat = core*(.55+.55*n_.g+.75*exp2(-7.*max(T-.10,0.)))+peel*.60+deep*(.07+.75*k_.r*k_.r)+in_*(.012+.07*k_.r+.75*flash);\n"
			"return Power*on*float2(heat,max(in_*.90*open,.35*peel));"));
	// 틈이 찢기며 가장자리에서 돋는 빛의 살. 멀리 날지 않고 돋은 자리에서 사그라든다.
	Add(TEXT("Cleft"), ESwarmShape::Strands, false,
		*(FString(TEXT("float k = r.w < .62 ? 1. : -1., h = k > 0. ? .10+.80*r.x : .60+.32*r.x, q_ = max(t*.34-.05*r.z,0.), go = 1.-exp2(-16.*q_), b = -.05+1.25*h+.7*(r.y-.5), n = 34.+110.*r.z*r.z; float3 R = normalize(cross(float3(0.,0.,1.),float3(ResolvedView.ViewForward.xy,0.)));\n"
			"float edge = 168.*pow(h,.42)*pow(1.-h,.92)*.80, l_ = n*go*(1.05-e); float3 o = R*k*(edge+cos(b)*l_)+float3(0.,0.,h*300.-98.+sin(b)*l_);\n")) + LocalAxes),
		TEXT("float q_ = t*.34-.05*r.z; w = (id < 15. ? 1. : 0.)*(2.4+3.4*r.z)*smoothstep(0.,.01,q_)*(1.-smoothstep(.03+.03*r.y,.08+.05*r.y,q_));"),
		TEXT("float c_ = saturate(1.-v*v), tip = smoothstep(0.,.6,s);\n"
			"return Power*float2(tip*(exp2(-12.*v*v)*1.2+c_*.10),.10*c_*tip);"));
	// 201 마력탄: 서로 감기며 나는 작은 탄 셋. t는 날아간 거리(m)다. 탄은 겹 하나로만 그려야 하므로 지나간 자리의 빛 부스러기까지 한 재질에 있다.
	Add(TEXT("Triad"), ESwarmShape::Strands, false,
		*(FString(TEXT("float3 F_ = normalize(TransformLocalVectorToWorld(Parameters,float3(1.,0.,0.))), S_ = normalize(cross(ResolvedView.ViewForward,F_)), U_ = cross(F_,S_), o = 0.;\n"
			"float k = fmod(id,3.), L = min(135.,34.+t*70.)*(id < 3. ? 1. : .8), d_ = (1.-e)*L, ph = (t-d_*.01)*2.5+k*2.0944, R = 21.*saturate(t*.55)*(id < 6. ? 1. : 1.+.5*r.y), a = r.x*6.2832, back = frac(r.z+t*100./380.)*380.;\n"
			"if (id < 6.) { p = float3(24.-k*30.-d_,0.,0.); o = (S_*cos(ph)+U_*sin(ph))*R; } else { p = float3(-60.-back+(e-.5)*8.,0.,0.); o = (S_*cos(a)+U_*sin(a))*(8.+26.*r.y); }\n")) + LocalAxes),
		TEXT("float back = frac(r.z+t*100./380.); w = id < 3. ? 12.5 : id < 6. ? 5. : (1.6+2.4*r.w)*(1.-back)*step(back*3.8+.5,t);"),
		TEXT("float3 k_ = tex(float2(s*.8+t*.35,v*.2+r.y)); float h_ = sqrt(saturate((.985-s)*9.))*pow(saturate(s*1.03),1.15), q_ = abs(v)/max(h_,.02), c_ = saturate(1.-v*v), body = smoothstep(1.,.84,q_)*step(.03,h_);\n"
			"return Power*(id < 3. ? float2(body*(.16+.50*k_.g)*(.25+.75*s)+body*smoothstep(.62,.92,q_)*.75*s,body*.7*s) : id < 6. ? float2(exp2(-14.*q_*q_)*smoothstep(.25,.80,s)*(.9+3.6*s*s*s*s),0.) : float2(c_*4.*s*(1.-s)*1.5,0.));"));
	// 바늘(Needle)이 그대로 몸을 꿰뚫고 0.12초쯤 박혀 있다가 금 세 줄로 부러져 등 뒤로 터진다. 폭, 면, 모서리, 결은 Needle과 같은 식이다. 토막의 끝을 다시 뾰족하게 깎으면 작은 바늘 여러 개로 보이므로 비스듬히 끊기만 한다. K는 가닥 16칸 가운데 금이 가는 칸, f는 토막 번호, T는 부러진 뒤의 시간이다.
	Add(TEXT("Shatter"), ESwarmShape::Strands, false,
		TEXT("float z = r.y*1.5-.62, a = r.x*6.2832, c = sqrt(saturate(1.-z*z)), full = id < 4. ? 255. : 90.+130.*r.w, L = full*(1.-exp2(-60.*t)); float3 dir = normalize(float3(1.5+1.3*r.z,cos(a)*c,z*.8+.22));\n"
			"float T = max(t-(.19+.05*r.z),0.); float3 K = floor(float3(3.,7.,11.)+2.99*frac(float3(r.x*7.,r.w*5.,r.y*9.)));\n"
			"float f = dot(step(K+.5,floor(s*16.+.5)),float3(1.,1.,1.)), m = (f < .5 ? K.x : f < 1.5 ? K.x+1.+K.y : f < 2.5 ? K.y+1.+K.z : K.z+17.)/32., push = 1.-exp2(-5.*T);\n"
			"float4 g = frac(sin(id*12.9898+f*78.233+float4(1.,2.,3.,4.))*437.5453);\n"
			"float3 side = normalize(cross(dir,float3(0.,.3,1.))), up = cross(side,dir), off = side*cos(g.x*6.2832)+up*sin(g.x*6.2832), axis = normalize(dir+off*(.03+.24*g.y)*push);\n"
			"p = float3(0.,cos(a)*c,z)*(10.+26.*r.w)+dir*lerp(-34.,L,m)+axis*(e-m)*(L+34.)+push*(dir*lerp(60.,.65*full+80.,m)*(.80+.4*g.z)+off*(5.+19.*g.w)*(.4+m))-float3(0.,0.,150.*T*T);"),
		TEXT("w = (id < 4. ? 7.5 : 4.+5.*r.w)*pow(saturate(1.-s),.75)*smoothstep(-.12,.10,s);"),
		TEXT("float3 k_ = tex(float2(s*.5+r.x,v*.3+r.y));\n"
			"float T = max(t-(.19+.05*r.z),0.); float3 K = floor(float3(3.,7.,11.)+2.99*frac(float3(r.x*7.,r.w*5.,r.y*9.)));\n"
			"float x = s*16., f = dot(step(K+.5,x),float3(1.,1.,1.));\n"
			"float4 g = frac(sin(id*12.9898+f*78.233+float4(1.,2.,3.,4.))*437.5453);\n"
			"float open_ = smoothstep(0.,.03,T), day_ = saturate((clamp(1./max(ResolvedView.PreExposure,.05),1.,2.6)-1.)*.9), hot_ = max(exp2(-7.*t),open_*(.45+.5*g.z)*exp2(-5.*T))*(1.-.45*day_);\n"
			"float3 cut_ = abs(x-K-.5), bias_ = abs(x-K-.5+(frac(r.w*float3(9.,13.,17.))-.5)*2.2*v+(k_.g-.5)*.5); float gap_ = min(min(min(cut_.x,cut_.y),cut_.z),min(min(bias_.x,bias_.y),bias_.z)), mask_ = lerp(1.,smoothstep(.48,.60,gap_),step(.0001,T))*(1.-smoothstep(0.,.16,t-(.56+.26*g.x)));\n"
			"float seen_ = lerp(id < 2. ? 1. : smoothstep(.22,.50,s),step(.5,f),open_), keen_ = lerp(id < 2. ? smoothstep(.10,.50,s) : smoothstep(.30,.62,s),step(.5,f)*(f < 1.5 ? .6 : 1.),open_), ridge = exp2(-60.*pow(v-.12,2.)), rim = smoothstep(.72,.95,abs(v));\n"
			"return Power*mask_*float2(((v > .12 ? .32 : .13)+.12*k_.g)*seen_+(ridge*(.90+3.8*hot_)+rim*(.30+1.*hot_))*keen_*(1.-.30*day_)+hot_*.10*(1.-s)*(1.-open_),.86*lerp(id < 2. ? smoothstep(.10,.30,s) : smoothstep(.22,.50,s),step(.5,f),open_));"));
	// 활을 떠나는 가는 살 한 줄. 색만 스킬마다 다르다.
	Add(TEXT("Shot"), ESwarmShape::Strands, false,
		TEXT("float L = 420.; float head = saturate(t*7.)*L; p = float3(head*e,(r.x-.5)*(id < 1. ? 0. : 26.)*(1.-e),(r.y-.5)*(id < 1. ? 0. : 26.)*(1.-e));"),
		TEXT("w = (id < 1. ? 4.6 : id < 5. ? 1.6 : 0.)*pow(s,.6)*(1.-smoothstep(.985,1.,s));"),
		TEXT("float x = s-saturate(t*1.5-.35)*1.15; float c_ = exp2(-6.*v*v); return Power*float2(c_*smoothstep(0.,.25,x)*(.40+1.1*exp2(-9.*t)),.25*c_*smoothstep(0.,.25,x));"));
	// 303 매의 눈: 실눈의 빛이 번쩍 떠지며 동공이 확 조여들고, 결이 있는 홍채가 타오른다. 흰자는 어둡게 두고 홍채와 눈꺼풀 선만 빛난다.
	Add(TEXT("Eye"), ESwarmShape::Dots, false,
		*(FString(TEXT("p = float3(-40.,0.,228.); float3 o = ResolvedView.ViewRight*0.;\n")) + LocalAxes),
		TEXT("w = id < 1. ? 142. : 0.; h = w;"),
		TEXT("float2 q = float2(v,s*2.-1.)*float2(1.32,1.12); q = float2(q.x*.985-q.y*.17,q.y*.985+q.x*.17); float x = q.x, open_ = smoothstep(.055,.10,t)*(1.+.15*exp2(-24.*max(t-.10,0.))*step(.09,t))*(1.-smoothstep(.80,.93,t)), arc_ = saturate(1.-x*x);\n"
			"float up = open_*.40*pow(arc_,.62)*(1.-.42*x)+.012, low = open_*.44*pow(arc_,.9)*(1.+.15*x)+.012, in_ = smoothstep(-.010,.012,min(up-q.y,q.y+low))*step(.004,arc_);\n"
			"float2 c = q-float2(0.,.02); float d = length(c), a_ = atan2(c.y,c.x)*.159155+.5, tight = smoothstep(.11,.18,t); float R = .455, P_ = lerp(.29,.18,tight)-.03*tight*exp2(-22.*max(t-.18,0.));\n"
			"float3 f_ = texl(float2(d*.30+.1,a_*4.),0.), g_ = texl(float2(d*.55,a_*9.),0.); float iris = smoothstep(R+.010,R-.010,d)*smoothstep(P_-.006,P_+.008,d), dusk = smoothstep(R,R-.13,d), y = saturate((d-P_)/(R-P_));\n"
			"float flash = smoothstep(.06,.10,t)*exp2(-13.*max(t-.11,0.)), burn = smoothstep(.10,.17,t)*exp2(-.7*max(t-.17,0.)), slit = smoothstep(0.,.02,t)*(1.-smoothstep(.055,.085,t)), lid = exp2(-3800.*pow(q.y-up,2.))+.5*exp2(-5200.*pow(q.y+low,2.)), glint = exp2(-1500.*dot(c-float2(-.12,.15),c-float2(-.12,.15)));\n"
			"float quill = tex(float2(x*.9+.2,(q.y-up)*1.1+.3*x)).g, over = q.y-up, ridge = step(0.,over)*smoothstep(.36*(1.-x*x*.6)*(.45+.9*quill),0.,over)*smoothstep(1.12,.85,abs(x)); float fibre = .16+.60*f_.g*f_.g+.55*g_.r*g_.r, shade_ = .45+.55*smoothstep(.0,.22,up-q.y);\n"
			"float heat = in_*(iris*shade_*dusk*(fibre*fibre*(1.15+5.2*flash+3.6*burn)*(1.-.40*y)+.30*(1.-y)*(1.-y))+iris*(1.-dusk)*.07+glint*1.3)+lid*smoothstep(1.02,.80,abs(x))*(.26+1.85*flash+.42*burn)*step(.01,open_)+1.6*slit*exp2(-9000.*q.y*q.y/max(arc_*arc_,.02))*smoothstep(1.,.55,abs(x))+ridge*open_*(.05+.34*quill*quill)*(1.-in_);\n"
			"float snow = saturate((clamp(1./max(ResolvedView.PreExposure,.05),1.,2.6)-1.)*.9); return Power*float2(heat,max(in_*.95,ridge*.88)*smoothstep(0.,.10,open_)/(1.-.75*snow));"));
	// 305 고요의 화살: 몸에 박힌 달빛 화살. 부르르 떨다가 멎고, 둘레의 빛을 삼켜 한 번 빛난 뒤 깃부터 스러진다. 화살의 크기는 몬스터 크기와 상관없이 같다.
	Add(TEXT("Lodged"), ESwarmShape::Strands, false,
		TEXT("float3 N_ = normalize(float3(1.,0.,-.20)); float T = t*1.7, sway = 9.*exp2(-5.*T)*sin(74.*T);\n"
			"float x = id < 1. ? lerp(-112.,62.,e) : lerp(-120.,-66.,e), k_ = 1.1/length(TransformLocalVectorToWorld(Parameters,float3(1.,0.,0.))); p = N_*(x*(x < 0. ? k_ : 1.)-16.*k_*exp2(-60.*t))+float3(0.,0.,k_*sway*saturate(-x/115.));"),
		TEXT("w = (id < 1. ? 4.2 : id < 2. ? 18. : 0.)/(length(TransformLocalVectorToWorld(Parameters,float3(1.,0.,0.)))*(1.-Slim));"),
		TEXT("float3 n_ = tex(float2(s*.7,v*.2+.3)); float x = id < 1. ? s*174.-112. : s*54.-120., y = abs(v), g_ = (x+120.)/154.*.75+.25*n_.b, eat = smoothstep(.60,.97,t)*1.25, keep = smoothstep(eat-.10,eat,g_), burn = eat > .02 ? exp2(-20.*abs(g_-eat)) : 0.;\n"
			"float hot_ = exp2(-7.*t), pulse = exp2(-9.*max(t-.24,0.))*smoothstep(.17,.24,t), run_ = exp2(-60.*pow((x+120.)/154.-saturate((t-.02)*4.2),2.))*step(t,.30);\n"
			"float shaft = exp2(-10.*y*y), lo_ = s-.02-.14*y, hi_ = 1.-.66*pow(y,1.4)-s, vane = step(.16,y)*smoothstep(0.,.04,lo_)*smoothstep(0.,.04,hi_)*smoothstep(1.,.94,y), edge = max(exp2(-900.*lo_*lo_),max(exp2(-900.*hi_*hi_),smoothstep(.80,.95,y)))*vane;\n"
			"return Power*keep*(id < 1. ? float2(shaft*(.10+.7*hot_+.7*pulse+.9*run_)+burn*shaft*.5,.85*shaft) : float2(vane*(.050+.06*n_.g+.10*hot_+.10*pulse+.3*burn)+edge*(.13+.3*hot_+.35*pulse),.88*vane));"));
	// 흩어져 있던 빛이 박힌 화살로 빨려 드는 결. 밖에서 안으로만 움직인다.
	Add(TEXT("Swallow"), ESwarmShape::Strands, false,
		TEXT("float z = r.y*2.-1., a = r.x*6.2832, c = sqrt(saturate(1.-z*z)), R0 = 150.+190.*r.w, g = saturate((t-.34*r.z)*1.75-(1.-e)*.20), rr = R0*pow(1.-g,1.6), b = a+1.5*(1.-rr/R0);\n"
			"p = float3(cos(b)*c,sin(b)*c,z*.8+.1)*(rr+3.)+float3(-6.,0.,2.);"),
		TEXT("float g = saturate((t-.34*r.z)*1.75); w = (id < 20. ? 1. : 0.)*(2.2+3.*r.w)*smoothstep(0.,.10,g)*(1.-smoothstep(.86,1.,g));"),
		TEXT("float c_ = exp2(-5.*v*v)*pow(s,1.3)*smoothstep(1.,.92,s), g = saturate((t-.34*r.z)*1.75); return Power*float2(c_*(.45+2.6*g*g),.15*c_);"));
	// 스러진 화살이 있던 자리에서 떠오르는 가루.
	Add(TEXT("Motes"), ESwarmShape::Dots, false,
		TEXT("float k = max(t-.10*r.y,0.); p = normalize(float3(1.,0.,-.20))*lerp(-118.,20.,r.x)*1.1/length(TransformLocalVectorToWorld(Parameters,float3(1.,0.,0.)))+float3((r.z-.5)*26.*k,(r.w-.5)*46.*k,(20.+70.*r.y)*k);"),
		TEXT("w = (id < 26. ? 1. : 0.)*(1.3+2.4*pow(r.w,3.))*smoothstep(0.,.12,t)*(1.-smoothstep(.45,1.,t)); h = w;"),
		TEXT("float d = length(float2(v,s*2.-1.)); return Power*float2(exp2(-6.*d*d)*(1.-smoothstep(.8,1.,d))*1.6,0.);"));
	return bGood;
}
