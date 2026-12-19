"""지역별 전용 몬스터보다 먼저 제작된 몬스터의 기본 자세를 기준으로 재질을 구분한다."""
import numpy as np

from dye import fur, mix, noise
from surface_bake import smooth


def crown(x, y, z, density):
    # 주둥이에서 귀 쪽으로 퍼지는 짧은 털은 얼굴 중심선을 가로지르지 않는다.
    x,y,z = x*density, y*density, z*density
    s = x/(.77+.53*smooth(-1.9,-1.21,y)+.25*smooth(.75,1.27,z))
    t = z+.65*y
    s += .017*noise(s*8.+.66*t,t*4.1) + .006*noise(22.*s,15.*t)
    return .48*noise(118.*s,24.*t)+.55*noise(185.*s+.12*y,33.*t)+.24*noise(84.*s+77.*t,123.*y)


def bristles(x, y, z, color, rough, metal):
    # 등에서 목덜미로 갈수록 갈기의 길이가 늘어나고, 옆구리와 다리에는 짧고 억센 털이 난다.
    r,g,b = color.T.copy()
    head = smooth(-1.9,-2.69,y)
    eye = head*smooth(.29,.23,rough)*smooth(2.34,2.51,z)*smooth(2.87,2.61,z)
    ivory = head*smooth(.26,.59,abs(x))*smooth(2.77,2.28,z)*smooth(.28,.52,g)
    snout = smooth(-2.8,-3.44,y)*smooth(.51,.34,abs(x))*smooth(2.39,1.69,z)
    hoof = smooth(.44,.19,z)
    hide = 1.-np.maximum.reduce((eye,ivory,snout,hoof))
    red = smooth(.042,.186,r-g)*smooth(1.96,3.11,z)*smooth(.17,.32,r)
    strand = fur(x*.27,y*.27,z*.27,1.17,True)
    hair = fur(x*.34,y*.34,z*.34,1.42,False)
    ripple = noise((z+.32*y+abs(x)*.76)*17.,(y-z)*4.)
    flow = (1.-red)*hair+red*(strand+.41*ripple)
    flank = smooth(.4,1.27,abs(x))*smooth(1.,1.77,z)*smooth(3.68,2.86,z)
    face = smooth(-1.52,-2.68,y)*smooth(1.38,.694,abs(x))
    flow = flow*(.78-.67*face)+face*crown(x,y,z,.451)
    guard = smooth(.61,1.21,flow)*hide
    color *= (1.+hide*(.221*flow-.096*flank))[:,None]
    color += (red*hide)[:,None]*np.array([.061,.017,-.009],dtype='f')
    mix(color,.081*guard,np.array([.87,.71,.47],dtype='f'))
    metal[:] = .0
    mix(rough,hide,.816-.129*red-.073*flow)
    # 엄니 가장자리는 마찰로 밝아지고 코의 젖은 돌기는 작은 반사광만 남긴다.
    ring = np.sin((z+.66*abs(x)+.22*y)*97.+3.*ripple)
    mix(color,ivory*.51,np.array([.959,.837,.641],dtype='f'))
    mix(rough,ivory,.355+.043*ring)
    grain = noise(x*79.+y*78.,z*86.)
    mix(rough,snout,.388+.091*grain)
    mix(rough,hoof,.514+.068*ripple)
    mix(rough,eye,.16)
    glint = eye*smooth(.035,.133,r-b)*smooth(.12,.31,r)
    mix(color,glint*.81,np.array([1.,.633,.135],dtype='f'))
    return hide*(.325*flow+.084*guard)+.095*ivory*ring+.172*snout*grain+.15*hoof*ripple


def timber(x, y, z, color, rough, metal):
    r,g,b = color.T.copy()
    face = smooth(-1.35,-1.58,y)
    eye = face*smooth(.41,.29,rough)*smooth(2.198,2.28,z)*smooth(2.465,2.38,z)
    nose = smooth(-1.894,-1.977,y)*smooth(2.217,2.102,z)
    claw = smooth(.159,.084,z)*smooth(.241,.115,g)
    mask = 1.-np.maximum.reduce((eye,nose,claw))
    # 등의 짙은 겉털을 어깨까지 늘어뜨리고 턱과 뺨에서 얇은 밝은 털로 전환한다.
    strand = fur(.48*x,.48*y,.48*z,1.23,True)
    facefur = smooth(-.63,-1.28,y)
    muzzle = crown(x,y,z,.866)
    hair = (.86-.77*facefur)*strand+facefur*muzzle
    rise = z-.44*abs(x)+.084*hair+.17*np.cos(y*3.2)
    cape = smooth(1.712,2.29,rise)*smooth(-1.481,-.46,y)
    chin = smooth(-.62,-1.42,y)*smooth(2.36,1.91,z)*smooth(.46,.154,abs(x))*smooth(.11,.28,g)
    silver = smooth(.425,1.15,hair)*mask
    color *= (1.+mask*(.221*hair-.226*cape+.151*chin))[:,None]
    color += (mask*cape)[:,None]*np.array([-.024,-.012,.012],dtype='f')
    mix(color,.107*silver,np.array([.941,.918,.831],dtype='f'))
    metal[:] = .0
    mix(rough,mask,.82-.066*hair-.043*cape)
    amber = eye*smooth(.096,.277,r-b)*smooth(.154,.411,g)
    mix(color,amber*.63,np.array([1.,.678,.176],dtype='f'))
    mix(rough,eye,.117)
    pebble = noise((x+y)*184.,z*143.)
    mix(rough,nose,.262+.072*pebble)
    mix(rough,claw,.43)
    return (.335*hair+.089*silver)*mask+.166*nose*pebble


def gel(x, y, z, color, rough, metal):
    r,g,b = color.T.copy()
    gem = smooth(.012,.14,b-r)*smooth(.867,1.11,z)
    eye = smooth(-1.48,-1.689,y)*smooth(.009,.092,r-g)*smooth(.075,.197,g-b)
    skin = (1.-gem)*(1.-eye)
    # 옅은 가장자리 아래에는 작은 기포, 두꺼운 몸통에는 흐릿한 안쪽 층을 겹쳐 그린다.
    lobes = noise(3.4*x+.94*y,3.86*y-1.6*z)
    swirl = noise(8.*x+1.1*lobes+z*4.7,9.*y+z*3.)
    chamber = .46*lobes+.63*swirl
    edge = smooth(.316,.024,z)*smooth(.73,1.82,np.hypot(x,y))
    mass = smooth(.06,.72,z)
    color *= (1.+skin*(.098*chamber-.072*mass+.057*edge))[:,None]
    color += (skin*mass)[:,None]*np.array([-.038,.026,.004],dtype='f')
    mix(color,skin*edge*.213,np.array([.789,.877,.392],dtype='f'))
    # 서로 다른 크기의 둥근 점을 기복으로 만들고 밝은 외곽과 짙은 중심을 구분한다.
    u,v,w = x*6.28,y*6.28,z*6.28
    i,j,k = np.floor(u),np.floor(v),np.floor(w)
    # 한 칸 안에 반경이 다른 구를 두고 실제 표면과 만나는 곳에만 얇은 테를 낸다.
    a,bx = i+17.*k,j-23.*k
    dx = u-i-.5-.17*noise(a,bx)
    dy = v-j-.5-.18*noise(a+6.,bx-3.)
    dz = w-k-.5-.16*noise(a-13.,bx+12.)
    radius = .186+.113*noise(a-8.,bx-4.)
    distance = np.sqrt(dx*dx+dy*dy+dz*dz)/radius
    bead = smooth(1.1,.67,distance)*skin
    core = smooth(.79,.31,distance)*bead
    rim = bead*(1.-core)
    mix(color,core*.36,np.array([.188,.321,.19],dtype='f'))
    mix(color,.315*rim,np.array([.787,.908,.411],dtype='f'))
    rough[:] = .309+.061*swirl-.073*edge+.034*lobes-.09*bead
    metal[:] = .0
    vein = noise((z+.71*x-.33*y)*37.,y*6.2)
    mix(color,.32*gem,np.array([.061,.694,.581],dtype='f'))
    color *= (1.+gem*(.116*vein+.21*smooth(1.51,1.97,z)))[:,None]
    mix(rough,gem,.151+.047*vein)
    mix(rough,eye,.122)
    mix(color,.45*eye,np.array([1.,.536,.027],dtype='f'))
    return skin*(.129*chamber+.038*swirl)+.283*bead-.127*rim+.112*vein*gem


def flycap(x, y, z, color, rough, metal):
    r,g,b = color.T.copy()
    radial = np.hypot(x,y+.074)
    angle = np.arctan2(y+.074,x)
    dome = smooth(1.68,1.94,z+.089*radial)
    red = smooth(.107,.254,r-g)*dome
    white = smooth(.272,.506,g)*smooth(.224,.089,r-g)*dome
    eye = (smooth(.172,.272,g-b)*smooth(.376,.213,b)*smooth(.478,.314,abs(x))*
           smooth(-.46,-.594,y)*smooth(1.302,1.431,z)*smooth(1.741,1.571,z))
    body = (1.-dome)*(1.-eye)
    # 방사형 주름살, 축을 감싼 섬유질, 갓 바깥의 작은 비늘에 서로 다른 거칠기를 준다.
    scale = noise(27.*x-8.*z,31.*y+13.*z)
    flecks = noise(73.*x+26.*y,72.*y+46.*z)
    waves = noise(2.78*x+3.55*z,3.53*y-4.41*z)
    line = 106.*angle+2.4*waves+radial*3.45
    ridge = np.cos(line)*smooth(.21,.59,radial)
    crown = smooth(1.91,2.83,z)
    bloom = smooth(.43,.756,scale+.16*flecks)*red
    mix(color,red*.49,np.array([.687,.104,.046],dtype='f'))
    color *= (1.+red*(.074*scale+.133*waves-.127*crown+.084*ridge*(1.-crown)))[:,None]
    mix(color,bloom*.347,np.array([.942,.598,.228],dtype='f'))
    mix(color,white*.51,np.array([.958,.892,.748],dtype='f'))
    fiber = noise(42.*(x+.75*y)+1.8*waves,7.*z+y*7.+.71*waves)
    gill = smooth(1.178,1.61,z)*body*smooth(.428,.718,radial)
    color *= (1.+.177*body*fiber+gill*(.213*ridge+.134)+.087*white*flecks)[:,None]
    mix(rough,red,.478+.06*waves+.047*scale)
    mix(rough,white,.695+.063*flecks)
    mix(rough,body,.746+.086*fiber)
    mix(rough,eye,.145)
    mix(color,eye*.85,np.array([1.,.841,.182],dtype='f'))
    metal[:] = .0
    detail = red*(.111*scale+.23*bloom)+white*(.18+.187*flecks)+gill*.279*ridge+.248*fiber*body
    # 눈과 흰 돌기는 유지한다. 방사형 골과 마모된 바깥 테두리에서 색이 다르게 빠진다.
    rim = smooth(2.69,1.85,z+.123*waves+.033*ridge)
    worn = np.clip(.12+.66*rim+.21*waves+.11*ridge+.16*scale,0.,1.)*red
    return detail, red*(1.-white), worn


def leather(x, y, z, color, rough, metal, mask, wrist):
    # 손등 양끝의 두 금속 띠 사이에 마름모 모양의 각인을 새긴다.
    mottling = noise(18.*x+6.*y,24.*z)
    pit = noise(x*116.+y*49.,z*124.-84.*y)
    cuff = abs(x)
    hem = abs(abs(cuff-1.019)-.091)
    edge = smooth(.018,.008,hem)*wrist
    seam = smooth(.009,.0013,abs(hem-.032))*wrist
    diamond = np.abs(np.sin(36.*(z+.387*y)))-.56+.55*np.cos(31.*(cuff-1.019))
    incision = smooth(.26,.073,abs(diamond))*smooth(.077,.04,abs(cuff-1.019))*wrist
    color *= (1.+mask*(.194*mottling+.167*pit))[:,None]
    mix(rough,mask,.583+.08*mottling-.059*pit)
    mix(color,.441*(seam+incision),np.array([.106,.048,.026],dtype='f'))
    mix(color,.849*edge,np.array([.787,.542,.276],dtype='f'))
    mix(rough,edge,.344+.059*pit)
    mix(metal,edge,.76)
    return mask*(.128*pit+.049*mottling)+.338*edge-.217*seam-.175*incision


def goblin(x, y, z, color, rough, metal, bow=False):
    r,g,b = color.T.copy()
    p = abs(x)
    eye_z, eye_y = (2.237,-.428) if bow else (2.309,-.347)
    iris = (smooth(.17,.131,p)*smooth(.067,.031,abs(z-eye_z))*
            smooth(.084,.036,abs(y-eye_y))*smooth(.064,.187,r-g))
    pore = noise(x*186.+y*84.,z*233.+y*142.)
    freckle = noise(x*44.+y*51.,z*61.-x*26.)
    hood = smooth(.054,.008,r-g)*smooth(.496,.327,g)*smooth(1.771,1.989,z) if bow else np.zeros_like(r)
    cuff = smooth(.765,.91,p)*smooth(1.199,1.121,p)
    skin = smooth(.074,.017,r-g)*smooth(.073,.117,g-b)*smooth(.18,.331,g)*(1.-hood)*(1.-cuff)
    hide = smooth(.028,.093,r-g)*smooth(2.241,2.061,z)
    hide = np.maximum(hide,cuff)
    # 피부는 노란 녹색 기운을 유지하고 코·뺨에만 옅은 반점과 잔주름을 더한다.
    face = smooth(1.95,2.116,z)*smooth(.299,.195,p)*smooth(-.111,-.278,y)
    spot = smooth(.253,.795,freckle)*skin
    mix(color,.341*skin,np.array([.754,1.,.511],dtype='f')*(g+.047)[:,None])
    color *= (1.+skin*(.073*pore+.071*freckle)-(.172+.073*face)*spot)[:,None]
    mix(rough,skin,.643-.109*face+.091*freckle)
    metal[:] = .0
    base = leather(x,y,z,color,rough,metal,hide,cuff)
    grain = .083*pore*skin+.076*spot
    mix(rough,iris,.134)
    mix(color,.503*iris*smooth(.376,.774,r),np.array([1.,.614,.115],dtype='f'))
    if bow:
        # 짙은 녹색 후드의 경사를 따라 금실로 좁은 띠를 짠다.
        weave = np.sin(x*393.+y*216.)*np.cos(z*387.-x*81.)
        border = z+.611*p-2.439
        band = smooth(.009,.003,abs(abs(border)-.021))*smooth(.019,.047,p)*smooth(.142,.085,p)
        knot = smooth(.008,.003,abs(abs(z-2.433)+1.17*p-.038))
        thread = np.maximum(band,knot)*hood*smooth(-.342,-.476,y)
        fabric = np.array([.713,1.,.758],dtype='f')*(g*(1.13+.091*weave+.102*freckle))[:,None]
        mix(color,hood,fabric)
        mix(rough,hood,.815+.044*weave)
        mix(color,.812*thread,np.array([.869,.659,.255],dtype='f'))
        mix(rough,thread,.394)
        mix(metal,thread,.421)
        return base+grain+.097*weave*hood+.279*thread
    # 한쪽 어깨만 덧댄 가죽 갑옷과 허리의 해진 붉은 천을 분리한다.
    plate = hide*smooth(.084,.244,x)*smooth(.64,.452,x)*smooth(1.695,1.892,z)
    skirt = smooth(.121,.207,r-g)*smooth(.073,.036,g-b)*smooth(1.39,1.17,z)
    cord = np.sin((x+.23*y)*343.)*np.sin(z*336.-53.*y)
    color += skirt[:,None]*np.array([.111,-.018,-.006],dtype='f')
    mix(rough,skirt,.827-.064*cord)
    u = x-.371+.649*(y-.012)
    v = z-1.995+.166*(y-.012)
    cut = abs(.82*u+.516*v)+.72*abs(.82*v-.516*u)
    edge = smooth(.011,.003,abs(cut-.054))
    pin = smooth(.024,.009,cut)
    trim = plate*np.maximum(pin,edge)*smooth(.125,.081,y)*smooth(.252,.287,x)*smooth(1.899,1.934,z)
    mix(color,.77*trim,np.array([.827,.499,.192],dtype='f'))
    mix(rough,trim,.325)
    mix(metal,trim,.773)
    return base+grain+.144*cord*skirt+.387*trim


def bowman(x, y, z, color, rough, metal):
    return goblin(x, y, z, color, rough, metal, bow=True)


def blacksteel(x,y,z,color,rough,metal,mask):
    # 드러난 강철과 산화된 자국을 나눈다. 긁힌 부분은 노멀과 거칠기에도 같은 방향으로 남긴다.
    r,g,b = color.T.copy()
    scale = noise(x*42.+y*8.,z*61.-y*24.)
    grain = noise(119.*x+74.*z,159.*y-21.*z)
    flow = noise(13.*x-8.*y,18.*z+y*16.)
    stain = smooth(.243,.544,.38*scale+.42*flow+.31*grain+.65*(.261-g))
    scratch = noise((z+.21*x+.56*y+.001*scale)*221.,y*22.-x*18.)
    scuff = smooth(.329,.828,scratch)*smooth(.022,.485,flow+.21)
    rim = smooth(.305,.553,g)*(.734+.152*grain)+.16*scuff
    metalness = mask*(1.-stain)
    steel = np.array([.928,.969,1.015],dtype='f')*(.146+.93*g+.192*rim+.052*grain)[:,None]
    rust = np.array([1.32,.709,.412],dtype='f')*(.133+.557*g+.064*scale)[:,None]
    mix(color,mask,rust)
    mix(color,metalness,steel)
    mix(rough,mask,.727+.084*scale)
    mix(rough,metalness,.475+.066*flow-.152*rim+.051*grain)
    mix(metal,mask,.025)
    mix(metal,metalness,.929)
    return mask*(.104*grain+.063*scale-.162*stain-.189*scuff)


def marauder(x, y, z, color, rough, metal):
    r,g,b = color.T.copy()
    p = abs(x)
    crimson = smooth(.138,.217,r-g)*smooth(.082,.031,g-b)*smooth(2.181,2.047,z)
    olive = smooth(.067,.148,g-b)*smooth(.127,.056,r-g)*smooth(.194,.351,g)
    iris = smooth(.064,.121,r-g)*smooth(.024,.009,abs(z-2.473))*smooth(-.039,-.071,y)*smooth(.043,.019,abs(p-.061))
    plate = smooth(.223,.337,x)*smooth(.717,.525,x)*smooth(1.866,2.066,z)
    wrist = smooth(.737,.824,p)*smooth(1.038,.914,p)
    steel = np.maximum(plate,wrist*.94)*(1.-crimson)*(1.-olive)
    skin = olive*(1.-iris)*(1.-crimson)
    braid = noise((z*.63+y+x*.381)*171.,(x+y*.41)*58.)
    pores = noise(x*171.+y*132.,z*184.-y*89.)
    tint = noise(27.*x+12.*y,39.*z-17.*y)
    # 콧등과 이마에서는 녹색을 덜 올리고 어깨 근육은 탁한 올리브색으로 잡는다.
    skin_mix = np.array([.78,1.025,.492],dtype='f')*(g+.039)[:,None]
    mix(color,skin*(.514-.168*smooth(2.13,2.31,z)),skin_mix)
    color *= (1.+skin*(.124*tint+.072*pores)+crimson*.125*braid)[:,None]
    color += crimson[:,None]*np.array([.091,-.022,-.006],dtype='f')
    mix(rough,skin,.579+.067*tint)
    mix(rough,crimson,.82-.064*braid)
    hide = (1.-steel)*(1.-crimson)*(1.-skin)*smooth(2.29,2.064,z)*smooth(.059,.127,r)
    metal[:] = .0
    leatherwork = leather(x,y,z,color,rough,metal,hide,np.zeros_like(x))
    cut = blacksteel(x,y,z,color,rough,metal,steel)
    fang = (smooth(.137,.116,p)*smooth(.048,.074,p)*smooth(.049,.029,abs(2.372-z))*
            smooth(-.086,-.118,y)*smooth(.378,.542,g))
    mix(color,.464*fang,np.array([.879,.765,.557],dtype='f'))
    mix(rough,fang,.362)
    mix(color,.597*iris,np.array([1.,.443,.036],dtype='f'))
    mix(rough,iris,.136)
    return cut+.101*skin*pores+.183*crimson*braid+leatherwork


def revenant(x, y, z, color, rough, metal):
    r,g,b = color.T.copy()
    # 어깨 철갑과 고리에만 금속을 남기고 갈비뼈는 광택이 낮은 오래된 뼈로 맞춘다.
    pauldron = smooth(.168,.299,x)*smooth(.961,.736,x)*smooth(2.895,3.219,z)
    belt = smooth(.276,.137,abs(z-2.264))
    buckle = smooth(.061,.209,metal)*np.maximum(belt,smooth(3.13,3.281,z))
    steel = np.maximum(pauldron*smooth(.437,.326,g),buckle)
    bone = smooth(.203,.376,g)*(1.-steel)
    cloth = smooth(2.47,2.067,z)*smooth(.96,1.33,z)*smooth(.457,.333,abs(x))*(1.-bone)
    pits = noise(92.*x+132.*y,111.*z)
    dust = noise(16.*x+7.*z,9.*z+8.*y)
    stain = smooth(.187,.528,.436*dust+.17*pits+.42*(.433-g))
    vein = noise(39.*x+42.*y,47.*z)
    d = np.abs(noise(17.*x-11.*y,5.*z-4.*y)+.15*vein)
    craquelure = smooth(.057,.019,d)*smooth(.11,.45,dust+.11)*bone
    mask = .283*stain*bone+.248*craquelure
    mix(color,mask,np.array([.193,.117,.041],dtype='f'))
    color *= (1.+bone*(.092*vein+.107*pits+.062))[:,None]
    metal[:] = .0
    mix(rough,bone,.704+.069*dust+.069*pits)
    warp = np.cos(291.*x-28.*y)*np.sin(274.*z+13.*x)
    color += cloth[:,None]*np.array([.006,.019,.044],dtype='f')
    mix(rough,cloth,.823+.084*warp)
    cut = blacksteel(x*.56,y*.56,z*.56,color,rough,metal,steel)
    return cut+bone*(.118*pits+.068*vein-.087*stain)-.263*craquelure+.155*cloth*warp


def cyclops(x, y, z, color, rough, metal):
    r,g,b = color.T.copy()
    p = abs(x)
    # 왼쪽과 오른쪽의 큰 엄니, 작은 위 송곳니, 눈을 피부와 분리한다.
    pupil = np.hypot(x/.05,(z-1.529)/.045)
    eye = smooth(1.12,.78,pupil)*smooth(-.527,-.561,y)
    fang = (smooth(.031,.075,p)*smooth(.181,.122,p)*smooth(.452,.57,g)*
            smooth(-.454,-.547,y)*smooth(.117,.049,abs(z-1.337)))
    blood = smooth(.091,.153,r-g)*smooth(.099,.047,g-b)*smooth(1.098,.876,z)
    strap = smooth(.416,.518,p)*smooth(.277,.432,z)*smooth(.967,.716,z)*smooth(.398,.241,g)
    loin = smooth(1.097,.941,z)*smooth(.235,.538,z)*smooth(.526,.344,p)*smooth(.404,.224,g)
    guard = np.maximum(strap,loin)
    skin = (1.-np.maximum.reduce((eye,fang,blood,guard)))*smooth(.112,.296,g)
    # 피부의 큰 얼룩과 각질은 등이 둥글게 넘어가는 곳과 어깨에 집중한다.
    curl = noise(9.*x+z*11.,5.*z-7.*y)
    field = noise(23.*y-32.*x+.72*curl,z*37.+x*26.)
    pore = noise(228.*y+194.*x+curl,z*187.-156.*x-33.*y)
    scar = noise(93.*x-61.*y+66.*z,z*37.+4.*curl)
    back = smooth(-.391,-.071,y)*smooth(1.124,1.369,z)
    shoulder = smooth(.173,.413,p)*smooth(.879,1.226,z)
    shell = np.maximum(shoulder,back)*skin
    crease = smooth(.03,.003,abs(.215*field+.091*scar+.465*curl))
    crust = shell*smooth(.024,.597,field+.261*curl+.14*pore)
    color *= (1.+skin*(.105*field+.071*pore+.046*scar-.056)-.158*crust-.145*crease*shell)[:,None]
    mix(color,shell*.338,np.array([.584,.462,.366],dtype='f')*(.473+g)[:,None])
    mix(rough,skin,.688+.063*curl+.067*field+.056*pore)
    mix(rough,crust,.827)
    mix(color,.483*fang,np.array([.936,.802,.542],dtype='f'))
    rings = np.cos(306.*(z-.49*p)+2.3*field)
    mix(rough,fang,.367+.047*rings)
    # 홍채의 결은 방사형이고 어두운 동공에는 그리지 않는다.
    angle = np.arctan2(z-1.529,x)
    amber = eye*smooth(.23,.409,pupil)*smooth(1.,.753,pupil)*smooth(.311,.711,r)
    strand = np.cos(53.*angle+field*4.)
    mix(color,amber*.6,np.array([1.,.467,.079],dtype='f')*(.961+.147*strand)[:,None])
    mix(rough,eye,.162)
    metal[:] = 0.
    hide = leather(x,y,z,color,rough,metal,guard,np.zeros_like(x))
    weave = np.cos(x*317.+y*99.)*np.sin(z*382.-y*44.)
    mix(rough,blood,.797+.058*weave)
    color += blood[:,None]*np.array([.102,-.019,.002],dtype='f')
    detail = (skin*(.087*pore+.095*scar+.073*field)+.154*crust-.237*crease*shell+
            .093*rings*fang+.031*amber*strand+hide+.148*weave*blood)
    # 등에는 어깨를 타고 내려오는 두 갈래 문양을, 눈썹 위에는 세로 붓자국을 남긴다.
    # 피부를 기준값으로 두고 칠이 짙을수록 알파를 높여 게임에서 문양의 농도를 바꾼다.
    streak = x + .31*(z-1.47) + .18*(y+.17) + .021*curl + .008*field
    span = smooth(1.12,1.32,z)*smooth(.69,.52,p)
    ridge = z - 1.21 - .97*p + .54*(y-.08)**2 + .014*curl + .009*field
    mantle = (smooth(.074,.032,abs(ridge))+.78*smooth(.035,.014,abs(ridge-.13)))
    mantle *= smooth(-.16,.02,y)*span
    arm = np.hypot((x+.52)*1.08,z-1.363)+.015*curl+.007*field
    ring = smooth(.045,.017,abs(arm-.152))*smooth(-.074,-.19,y)
    claw = smooth(.049,.028,abs(streak-.506))*span
    claw += smooth(.025,.01,abs(streak-.39))*.82*span
    brow = smooth(.051,.022,abs(streak+.057))*smooth(1.532,1.602,z)*smooth(-.25,-.44,y)
    pigment = np.maximum.reduce((mantle, ring, claw, brow))
    flake = smooth(-.69,-.13,field+.41*pore+.17*scar)
    paint = np.clip(pigment,0.,1.)*skin*(.26+.74*flake)
    mask = .41*skin + .59*paint
    # 다른 무리는 굽은 등 위로 평행하게 세 획을 긋고 한쪽 팔에만 둘러 칠한다.
    trail = x + .306*(z-1.42) + .19*(y-.221)+.022*field+.016*curl
    high = z+.137*y+.07*field
    center = smooth(.065,.025,abs(trail))*smooth(1.06,1.24,high)
    flank = smooth(.056,.034,abs(abs(trail)-.153))*smooth(1.275,1.38,high)
    back_art = np.maximum(center,flank)*smooth(-.117,.097,y)
    wrap = z-.35*p-.948+.191*y+.014*curl+.012*field
    cuff = np.maximum(smooth(.063,.026,abs(wrap)), .83*smooth(.039,.012,abs(wrap-.12)))
    cuff *= smooth(.31,.49,x)
    face = smooth(-.45,-.519,y)*smooth(1.41,1.50,z)*smooth(.18,.087,p)
    face *= smooth(.053,.027,abs(z-1.542-.61*x-.018*field))
    stripes = skin*np.maximum.reduce((back_art,cuff,face))*(.28+.72*flake)
    return detail, mask, stripes


finishes = (cyclops, marauder, revenant, goblin, bowman, gel, flycap, bristles, timber,)
