# 밤나비: 고요의 화살(305)의 시안 3번. 사용자가 2번(잠잠해지는 화살)을 고르면서 나중에 쓰게 남겨 두라고 했다(2027-01-01). 고치지 않고 그대로 둔다.
# 게임에는 들어 있지 않다. surface(이름, 모양, 자리, 폭, 색)의 HLSL은 MmoSkillVfx.inl의 Add와 같은 순서이다. 맨 아래 줄이 맞을 때의 겹과 시간, 빛의 값이다.
# 3 밤나비: 맞은 자리에서 빛나는 밤나비가 소리 없이 날아올라 둘레를 떠돌다가 가루로 스러진다.
surface('Moth','dots',
 "float z = r.y*2.-1., a = r.x*6.2832, c = sqrt(saturate(1.-z*z*.6)), T = max(t-.10*r.w,0.), go = 1.-exp2(-7.5*T); float3 out0 = float3(.20+cos(a)*c,sin(a)*c,z*.62+.30);\n"
 "float b = a+1.1*T*(r.z > .5 ? 1. : -1.); out0 = lerp(out0,float3(cos(b)*c,sin(b)*c,z*.62+.42),smoothstep(0.,.6,T)); float3 head = normalize(out0+float3(0.,0.,.7)+.8*float3(sin(T*7.+r.x*9.),cos(T*6.+r.y*9.),0.));\n"
 "p = out0*(112.+105.*r.z)*go+float3(0.,0.,14.+62.*T+7.*sin(T*19.+r.w*6.))+head*(e-.5)*.6;",
 "w = (id < 13. ? 1. : 0.)*(23.+16.*r.w)*smoothstep(0.,.05,t-.10*r.w); h = w;",
 "float flap = .22+.78*abs(cos((t*13.+r.z*3.)*(1.+.35*r.x)*3.1416*.55)), x = abs(v)/flap, y = s*2.-1.; float3 k_ = tex(float2(x*.35+r.x,y*.25+r.y));\n"
 "float3 A_ = float3((.22+.61*x-y)/1.17,(.80+.21*(y-.08)-x)/1.02,(y+.10-.22*x)/1.02), B_ = float3(.06+.05*x-y,(.70+.37*(y-.08)-x)/1.07,(y+.30+1.26*(x-.04))/1.61); float a_ = -log2(dot(exp2(-22.*A_),1.))/22., b_ = -log2(dot(exp2(-22.*B_),1.))/22., d_ = max(a_,b_), in_ = smoothstep(0.,.05,d_)*step(x,1.), spot = exp2(-170.*dot(float2(x-.54,y-.34),float2(x-.54,y-.34)))+.6*exp2(-240.*dot(float2(x-.38,y+.26),float2(x-.38,y+.26)));\n"
 "float eat = smoothstep(.55,.98,t+.12*(r.y-.5))*1.15, keep = smoothstep(eat-.10,eat,.15+.85*k_.b), rim = exp2(-420.*pow(d_-.03,2.)), vein = pow(abs(sin(atan2(y+.05,x)*9.)),8.)*smoothstep(.02,.2,d_), body = smoothstep(.075,.03,abs(v)/max(flap,.5))*smoothstep(.62,.45,abs(y));\n"
 "float hot_ = exp2(-7.*t); return Power*keep*float2(in_*(.022+.05*k_.g+.40*rim*(1.+2.8*hot_)+.10*vein+.42*spot+.34*hot_)+body*(.24+.5*hot_),max(in_*.80,body*.85));",slot='M_VfxFireburst')
hit(305,[Dots('Moth',Moon*1.2,1.,1.6).Fade(0,.05),Glow(Moon*1.5,3.0,.22)],C(.6,.5,1.),7,5,.35,0,2)
