# 어둠 구슬: 사용자가 이펙트는 마음에 들지만 마력탄과 맞지 않아 나중에 쓰려고 남긴 시안이다(2026-12-31). 고치지 않고 그대로 둔다.
# 게임에는 들어 있지 않다. BoltD는 나는 탄, HitD는 맞을 때다. surface(이름, 모양, 자리, 폭, 색)의 HLSL은 MmoSkillVfx.inl의 Add와 같은 순서이고,
# 탄의 t는 날아간 거리(m)다. HitD는 물감 번짐 그림(art/effects/fluid_ink.png)을 읽는다. 맨 아래 세 줄이 겹과 시간, 빛의 값이다.
FS="float3 F_ = normalize(TransformLocalVectorToWorld(Parameters,float3(1.,0.,0.))), S_ = normalize(cross(ResolvedView.ViewForward,F_)), U_ = cross(F_,S_), o = 0.;\n"
# 4 어둠 구슬: 빛을 삼키는 검은 구슬에 테만 밝다. 뒤로 검보라 연기 자락이 끌린다. 맞으면 안으로 확 빨려들었다가 먹물처럼 터진다.
surface('BoltD','strands',FS+
 "float a = r.x*6.2832, back = frac(r.z+t*100./360.)*360.;\n"
 "if (id < 1.) { p = 0.; o = cross(ResolvedView.ViewForward,S_)*(e*2.-1.)*44.-ResolvedView.ViewForward*20.; } else if (id < 12.) { float y = 14.+16.*r.w; p = float3(-8.-e*(70.+130.*r.y)*saturate(t*.6+.2),0.,0.); o = (S_*cos(a)+U_*sin(a))*(y*(1.-.7*e)+7.*e*sin(ResolvedView.GameTime*22.+e*6.+id*2.)); } else { p = float3(-20.-back+(e-.5)*5.,0.,0.); o = (S_*cos(a)+U_*sin(a))*(8.+26.*r.y); }\n"+AXES,
 "float back = frac(r.z+t*100./360.); w = id < 1. ? 44. : id < 12. ? (7.+8.*r.w)*pow(saturate(1.-s),.8)*smoothstep(-.05,.15,s) : (1.2+1.8*r.w)*(1.-back)*step(back*3.6+.4,t);",
 "float2 q = float2(v,s*2.-1.); float T = ResolvedView.GameTime+r.x*9., d = length(q)*1.75, a_ = atan2(q.y,q.x)*.159155+.5, c_ = saturate(1.-v*v); float3 k_ = texl(float2(a_*2.+T*.35,d*.35-T*.9),0.), n_ = tex(float2(s*.7-T*1.3+r.x,v*.35+r.y));\n"
 "float R_ = .80+.10*(k_.g-.5), orb = smoothstep(R_+.03,R_-.03,d), rim = exp2(-pow((d-R_)*(d > R_ ? 13. : 7.),2.)), lit = .55+.45*q.x, halo = smoothstep(1.55,.8,d+.45*(1.-k_.b))*(1.-orb);\n"
 "return Power*(id < 1. ? float2(rim*(.55+.95*k_.g)*lit+orb*pow(saturate(d/R_),5.)*.18+halo*.13,saturate(orb*1.4+halo*.45)) : id < 12. ? float2(c_*n_.g*n_.g*.30*(1.-s)+exp2(-30.*v*v)*.30*(1.-s)*(1.-s),c_*(.35+.6*n_.g)*(1.-s)) : float2(c_*4.*s*(1.-s)*.9,.3*c_));",slot='M_VfxSlam')
# t < .16은 휘어 빨려드는 결, 그 뒤는 물감 번짐(fluid_ink)을 넘기며 터지는 먹빛 덩이와 튀는 방울. 가장자리와 실만 밝고 속은 어둡다.
surface('HitD','dots',FS+
 "float T = saturate((t-.16)/.84), out_ = 1.-exp2(-6.*T), in_ = saturate(t/.16*1.3-(1.-e)*.3), a = r.x*6.2832+(id < 14. ? 1.9*(1.-in_) : 0.); float3 V_ = cross(ResolvedView.ViewForward,S_), dir = S_*cos(a)+V_*sin(a)*.86;\n"
 "o = (id < 14. ? dir*lerp(125.+30.*r.y,9.,in_) : id < 21. ? dir*(12.+74.*r.y)*out_ : dir*(24.+210.*r.y-(1.-e)*(7.+9.*r.w))*out_-float3(0.,0.,120.*T*T*r.z))-ResolvedView.ViewForward*(45.+12.*r.z); p = 0.;\n"+AXES,
 "float T = saturate((t-.16)/.84); w = id < 14. ? 1.5*step(t,.16) : id < 21. ? (56.+46.*r.w)*(.42+.80*(1.-exp2(-7.*T)))*step(.16,t) : id < 48. ? (1.3+1.9*r.w)*step(.16,t)*(1.-T) : 0.; h = id < 14. || id >= 21. ? 0. : w;",
 "float T = saturate((t-.16)/.84), hot_ = exp2(-8.*T), ca = cos(r.x*6.2832), sa = sin(r.x*6.2832); float2 q = float2(v,s*2.-1.), u = float2(q.x*ca-q.y*sa,q.x*sa+q.y*ca)*1.08; float f = 7.+fmod(id,4.)*3.+T*38.; float3 K = texl((clamp(u*.5+.5,.01,.99)+float2(fmod(floor(f),8.),floor(f/8.)))*.125,0.);\n"
 "float g_ = K.g*step(max(abs(u.x),abs(u.y)),1.), cut = .10+.62*T*T, body = smoothstep(cut,cut+.16,g_), edge = body*(1.-smoothstep(cut+.10,cut+.34,g_)), c_ = saturate(1.-v*v);\n"
 "return Power*(id < 14. ? float2(c_*s*1.1,0.) : id < 21. ? float2(K.r*K.r*body*(.07+.85*hot_)+edge*(.10+.45*hot_)*(1.-.5*T),body*(.94-.5*T)) : float2(c_*4.*s*(1.-s)*(.5+2.2*hot_),.5*c_));",tex='ink',slot='M_VfxSpiral')
bolt([Layer('Strands','BoltD',Arcane,1.,1.)])
cast(201,muzzle(.8),Arcane,4,4,.2,.29,1)
hit(201,[Layer('Dots','HitD',Arcane*1.1,.72,1.).Impact(True).Fade(0,0),Glow(Arcane*1.4,1.7,.08).Late(.11)],Arcane,11,5,.22,.10,5)
