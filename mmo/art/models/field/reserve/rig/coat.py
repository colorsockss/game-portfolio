"""지역 몬스터의 털, 뿔, 갑옷, 광물 무늬를 기본 자세의 미터 단위 좌표에서 굽는다."""
import json
from pathlib import Path
import sys

import bpy
import numpy as np

sys.dont_write_bytecode = True
here = Path(__file__).resolve().parent
sys.path[:0] = [str(here), str(here.parents[2])]
from occlusion import body, models, pixels
from surface_bake import SIZE, fill, relief, smooth, surface
from dye import fur, mix, noise
import bestiary


def stag(x, y, z, color, rough, metal):
    r, g, b = color.T.copy()
    tine = smooth(1.74, 1.85, z) * smooth(.35, .56, r)
    leaf = smooth(.005, .115, r - g) * smooth(.17, .39, g) * (1. - tine)
    coat = smooth(.035, .16, g) * (1. - leaf - tine) * smooth(.14, .22, z)
    strand = fur(x, y, z, 1.42, False)
    # 사슴 무늬는 어깨와 엉덩이의 잎 아래에서만 반점으로 드러낸다.
    fleck = noise(y * 18. + x * 6., z * 26. + abs(x) * 18.)
    spots = smooth(.45, .86, fleck) * smooth(.07, .18, abs(x)) * smooth(.73, 1.17, z) * smooth(-.54, -.34, y) * coat
    length = (z - 1.7) + abs(x)
    grooves = noise((z - .54 * abs(x) + y) * 118., length * 13.)
    base = smooth(2.38, 1.77, z)
    vein = noise((y + 1.33 * abs(x)) * 74., z * 12.)
    color *= (1. + coat * (.25 * strand - .07) + leaf * (.18 * vein + .05)
              + tine * (.14 * grooves - .32 * base + .08))[:, None]
    color += spots[:, None] * np.array([.47, .38, .18], dtype='f')
    color += leaf[:, None] * np.array([.053, .024, -.023], dtype='f')
    mix(rough, coat, .79 - .059 * strand)
    mix(rough, tine, .36 + .23 * base - .07 * grooves)
    mix(rough, leaf, .57 - .077 * vein)
    return coat * (.31 * strand + .095 * spots) + .25 * tine * grooves + .21 * leaf * vein


def bison(x, y, z, color, rough, metal):
    r, g, b = color.T.copy()
    horn = smooth(.205, .32, abs(x)) * smooth(.96, 1.13, z) * smooth(-.56, -.74, y)
    mane = smooth(.23, .48, g) * smooth(.052, .14, g - b) * smooth(-.21, -.48, y) * smooth(.93, 1.27, z)
    strand = fur(x, y, z, 1.42, True)
    root = smooth(.37, -.44, y) * smooth(.48, .79, z)
    coat = smooth(.065, .17, r) * smooth(.11, .24, z) * (1. - horn)
    # 가슴은 짙은 겨울털, 등과 덧난 갈기는 적갈색으로 분리한다.
    rim = smooth(1.14, 1.51, z + strand * .042)
    color *= (1. + coat * (.295 * strand - .17 * root + .15 * rim))[:, None]
    color += (mane * coat)[:, None] * np.array([.138, .078, -.021], dtype='f')
    mix(rough, coat, .824 - .08 * strand - .2 * mane)
    ridges = noise((z + .46 * abs(x) - y) * 44., y * 8.)
    color *= (1. + horn * (.095 * ridges + .07))[:, None]
    mix(rough, horn, .42 + .08 * ridges)
    return (.38 + .12 * root) * coat * strand + .26 * horn * ridges

def wolf(x, y, z, color, rough, metal):
    r, g, b = color.T.copy()
    flank = smooth(-.79, -.66, y) * smooth(.58, .4, y) * smooth(.64, .88, z)
    brass = flank * smooth(.02, .087, r - g) * smooth(.016, .074, g - b)
    ice = smooth(.36, .68, g) * smooth(.071, .16, b - r) * smooth(1.03, 1.23, z) * smooth(-.23, -.52, y)
    plate = flank * smooth(.072, .182, b - r) * (1. - ice)
    fur_mask = (1. - plate - brass) * (1. - ice) * smooth(.12, .26, r)
    strand = fur(x, y, z, 1.2, False)
    polish = noise(y * 26., (z - y * .14 + abs(x)) * 148.)
    color *= (1. + .232 * strand * fur_mask + plate * (.08 + .051 * polish))[:, None]
    mix(rough, fur_mask, .78 - .085 * strand)
    mix(color, brass * .76, np.array([.94, .71, .34], dtype='f'))
    mix(rough, brass, .335)
    mix(metal, brass, .85)
    color += plate[:, None] * np.array([-.024, -.023, .069], dtype='f')
    mix(rough, plate, .447 + .045 * polish)
    mix(metal, plate, .456)
    color += ice[:, None] * np.array([.022, .093, .13], dtype='f')
    mix(rough, ice, .235)
    return .33 * fur_mask * strand + .06 * plate * polish


def hound(x, y, z, color, rough, metal):
    r, g, b = color.T.copy()
    gold = smooth(.13, .29, r - b)
    enamel = smooth(.042, .173, b - r)
    # 3차원 좌표에서 어깨의 별과 옆구리의 두 궤도를 나란히 새긴다.
    u, v = y + .626, z - .907 + .025 * abs(x)
    a = np.arctan2(v, u)
    t = np.hypot(u, v)
    medallion = np.minimum(abs(t - .091), abs(t - .075))
    star = t - (.019 + .049 * np.maximum(0., np.cos(a * 4.)) ** 3)
    edge = np.minimum(medallion, star)
    orbit = abs(v - .172 - .164 * np.sin(3.87 * u - .91))
    border = smooth(.0068, .0018, abs(orbit - .013)) * smooth(.112, .136, t)
    border *= smooth(.51, .22, y) * smooth(-.432, -.308, y) * smooth(.056, .093, abs(x))
    crest = smooth(.010, .002, edge) * smooth(.12, .166, abs(x))
    # 등의 중앙 문양은 몸통 윗면에만 새긴다.
    diamond = abs(x) + .52 * abs(y + .15)
    inlay = np.minimum(abs(diamond - .093), abs(diamond - .068))
    spine = np.maximum(smooth(.008, .0015, inlay), smooth(.035, .021, diamond)) * smooth(1.075, 1.149, z)
    band = np.maximum(crest, np.maximum(border * .84, spine)) * (1. - gold)
    mix(color, smooth(.128, .107, t) * smooth(.12, .166, abs(x)) * .74, np.array([.062, .126, .268], dtype='f'))
    polish = noise(y * 14., (z + .46 * abs(x)) * 176.)
    color += (enamel * (.63 + .33 * polish))[:, None] * np.array([.013, .052, .073], dtype='f')
    mix(rough, enamel, .385 + .048 * polish)
    mix(metal, enamel, .62)
    mix(color, band, np.array([.934, .75, .38], dtype='f'))
    trim = np.maximum(band, gold)
    mix(metal, trim, .9)
    mix(rough, trim, .242)
    return band * .6 + .047 * polish * enamel


def jackal(x, y, z, color, rough, metal):
    r,g,b = color.T.copy()
    jade = smooth(.005,.082,g-r)*smooth(.21,.38,g)
    bronze = smooth(.068,.16,r-b)*smooth(.24,.56,r)*(1.-jade)
    high = smooth(1.67,1.79,z)
    p = abs(x-.01)
    coat = smooth(.284,.137,r)*(1.-bronze-jade)*smooth(.0,.094,r)
    # 흑갈색 털은 뺨에서 뒤로, 팔에서는 손으로, 종아리에서는 발목으로 이어진다.
    shaft = noise((p*.51+y+.28*z)*123., z*12.+x*6.)
    collar = noise((z-.29*y+.13*p)*222., (y-.44*p)*42.)
    strand = collar*high + shaft*(1.-high)
    color *= (1.+coat*(.18*strand-.07))[:,None]
    color += (coat*high)[:,None]*np.array([.005,.019,.043],dtype='f')
    mix(rough,coat,.713+.074*strand)
    mix(metal,coat,0.)
    chisel = noise(158.*(z+x*.27),27.*y+11.*x)
    hammered = noise(47.*(y+.81*z),48.*(x-.42*z))
    color += (bronze*(1.+.23*hammered+.17*chisel))[:,None]*np.array([.162,.101,.023],dtype='f')
    color += (jade*(1.+.3*hammered))[:,None]*np.array([-.078,.125,.109],dtype='f')
    mix(metal,bronze,.86)
    mix(metal,jade,.16)
    mix(rough,bronze,.306+.055*hammered+.048*chisel)
    mix(rough,jade,.278+.038*hammered)
    # 머리 장식과 같은 금색으로 눈가를 두른다. 눈꺼풀의 기울기와 양쪽 눈높이가 약간 다르다.
    f = p-.065
    w = z-1.809-.49*f+.001*np.sign(x)
    depth = smooth(-.038,-.059,y)*smooth(-.129,-.11,y)
    eye = np.hypot(f/.0177,w/.0086)
    iris = smooth(1.12,.62,eye)*depth
    pupil = smooth(.0038,.0012,abs(f+.002))*iris
    arch = smooth(.0042,.0004,abs(w-.013)) * smooth(.042,.012,abs(f-.002))*depth
    tear = abs(p-.068-.26*(z-1.796)-.005*np.sin((z-1.76)*43.))
    taper = smooth(1.751,1.783,z)*smooth(1.804,1.796,z)
    line = smooth(.0043,.0016,tear)*taper*smooth(-.033,-.063,y)*smooth(-.126,-.111,y)
    band = np.maximum(arch*.68,line*.91)
    mix(color,band,np.array([.859,.602,.234],dtype='f'))
    mix(metal,band,.78)
    mix(rough,band,.283)
    mix(color,iris,np.array([1.,.733,.277],dtype='f'))
    mix(color,pupil,np.array([.093,.044,.012],dtype='f'))
    glint = smooth(.0038,.0011,np.hypot(f-.002,w-.002))*iris
    mix(color,glint,np.array([1.,.979,.862],dtype='f'))
    mix(rough,iris,.155)
    mix(metal,iris,0.)
    return coat*.175*strand+bronze*(.095*hammered+.056*chisel)+jade*.053*hammered+band*.36+iris*.12


def scarab(x, y, z, color, rough, metal):
    r,g,b = color.T.copy()
    p = abs(x)
    cover = smooth(.038,.158,b-r)*smooth(.018,.106,b-g)*smooth(.462,.708,z)
    alloy = smooth(.073,.195,r-b)*(1.-cover)
    iris = smooth(.081,.255,g-r)*smooth(-.445,-.518,y)
    # 청금석은 남색 바탕에 밝은 방해석 줄기와 드문 황철석 알갱이가 박힌다.
    vein = noise((y-1.34*p)*12.,(p+z*.37)*7.)
    spot = noise(p*169.+z*114.,y*143.-z*54.)
    bloom = noise((z-.716*p)*21.,(y+.26*z)*8.)
    pyrite = smooth(.6,.91,spot+.13*vein)*cover
    trace = smooth(.083,.007,abs(vein-.43+bloom*.243)) * cover
    color *= (1.+cover*(.097*bloom+.056*spot+.113*vein))[:,None]
    color += cover[:,None]*np.array([.013,.092,.047], dtype='f')
    color += trace[:,None]*np.array([.067,.092,.108],dtype='f')
    mix(rough,cover,.411+.061*bloom+.029*spot)
    mix(metal,cover,.054)
    # 두 날개에 태양과 날개뼈 모양의 금실을 새긴다. 외곽의 기존 테두리는 비운다.
    u = p-.332-.026*y
    v = y-.211
    plane = np.hypot(u,v*.52)
    ring = np.minimum(abs(plane-.088),abs(plane-.064))
    disk = smooth(.052,.032,plane)+smooth(.009,.002,ring)
    point = smooth(.058,.023,abs(u)+1.15*abs(abs(v)-.244))
    fan = abs(abs(v)-.205-abs(u)*.83-.33*u)
    veins = np.minimum(fan,abs(fan-.056))
    wire = smooth(.009,.001,veins)*smooth(.467,.32,abs(v))*smooth(.166,.091,abs(u))
    wear = smooth(.61,.95,spot+.32*bloom+.09*vein)
    band = np.clip(disk+point+wire,0.,1.)*cover*(1.-wear*.83)
    patina = noise((p-y)*36., (z+.4*x)*72.)
    color += (alloy*(1.+.16*patina))[:,None]*np.array([.121,.043,.023],dtype='f')
    chased = noise((z-.19*y+.44*p)*99.,y*56.)
    color *= (1.+alloy*(.071*chased-.052))[:,None]
    mix(rough,alloy,.366+.072*patina+.025*chased)
    mix(metal,alloy,.856)
    trim = np.maximum(pyrite,band)
    mix(color,trim,np.array([.97,.761,.35],dtype='f'))
    mix(metal,trim,.859)
    mix(rough,trim,.289+.034*spot)
    # 녹색 겹눈의 아래쪽을 어둡게 하고 작은 렌즈가 비치는 면을 분리한다.
    orb = smooth(.428,.523,z+.37*(p-.107))
    lens = noise((z+y)*226.,(p-.53*y)*227.)
    tint = np.array([.193,.841,.866],dtype='f')
    mix(color,iris,tint*(.51+.54*orb+.18*lens)[:,None])
    mix(rough,iris,.20+.043*lens)
    mix(metal,iris,.078)
    return alloy*(.085*patina+.049*chased) + .077*cover*spot + .119*pyrite + .34*band + .154*iris*lens


def hot_plate(x, y, z, color, rough, metal, plate, border, warm):
    """두 경비병이 같은 주물로 만든 흑철과 황동을 쓰도록 산화와 흠집의 크기를 맞춘다."""
    cinder = noise(29.*x - 18.*y + 10.*z, 17.*z + 9.*y)
    grind = noise(143.*x + 44.*y, 153.*z - 111.*y)
    streak = noise((z + .33*y + .24*x)*113., (y + .4*x)*9.)
    cut = smooth(.66, .93, streak+.08*cinder)
    bare = plate * (1.-warm)
    level = color.mean(1)
    edge = smooth(.28, .64, level)
    # 열원과 닿는 주물은 안쪽이 참숯색으로 그을리고, 빛을 받는 돌출면은 푸른 강철색으로 남는다.
    blue = np.array([.674,.84,1.119], dtype='f')
    scale = .92 + .085*cinder + .076*grind + .084*streak + .27*cut
    mix(color, bare, (level*scale)[:,None]*blue + .046 + .047*edge[:,None])
    mix(metal, bare, .78+.12*edge-.046*cinder)
    mix(rough, bare, .42+.074*grind+.063*cinder-.081*cut-.09*edge)
    brass = border * bare * (.97-.24*cut)
    copper = np.array([.818,.469,.173], dtype='f')
    mix(color, brass, copper*(.65+.91*level+.138*cinder+.093*grind)[:,None])
    mix(rough, brass, .328+.056*grind+.075*cinder)
    mix(metal, brass, .895)
    return bare*(.122*cinder+.083*grind-.25*cut) + .316*brass


def forge(x, y, z, color, rough, metal):
    r, g, b = color.T.copy()
    p = abs(x)
    fire = smooth(.146,.376,r-b)*smooth(.37,.78,r)
    # 불꽃 열량을 밝기와 위치 모두로 제한한다. 가슴의 쇠창살과 상·하체 사이의 그늘은 꺼져 있다.
    core = np.hypot(x,z-2.025)
    port = smooth(.253,.184,core)*smooth(-.289,-.37,y)
    helmet = smooth(2.56,2.62,z)*smooth(.154,.101,p)*smooth(-.14,-.201,y)
    slit = helmet * smooth(.023,.008,p) * smooth(2.811,2.718,z)
    heat = np.maximum(fire*(.42+.51*port)*(.57+.43*g),.92*slit)
    fire = np.maximum(fire,slit)
    mix(color,slit,np.array([1.,.43,.061]))
    mix(metal,fire,.012)
    # 원형 화구의 두 겹 띠와 열두 개의 눈금은 뒤쪽으로 번지지 않게 한다.
    theta = np.arctan2(z-2.025,x)
    dial = smooth(.013,.003,np.minimum(abs(core-.242),abs(core-.294)))
    tick = smooth(.39,.13,abs(np.sin(6.*theta))) * smooth(.027,.009,abs(core-.267))
    grate = np.maximum(dial,tick)*smooth(-.285,-.37,y)
    shield = np.hypot((p-.69)*1.03, z-2.23)
    bar = smooth(.254,.191,shield)*smooth(-.08,-.163,y)
    rank = np.minimum(abs(z-2.27+.63*abs(p-.69)),abs(z-2.34+.63*abs(p-.69)))
    mark = smooth(.018,.007,rank)*bar
    band = smooth(.023,.011,np.minimum(abs(z-1.467),abs(z-1.54))) * smooth(.697,.868,p)
    shin = smooth(.017,.006,abs(z-.594-.42*abs(p-.39)))*smooth(-.063,-.151,y)*smooth(.581,.482,p)
    # 내려다볼 때 견갑 윗면에서 여덟 톱니와 중앙 쐐기가 읽히도록 한다.
    u, v = p-.674, y-.046
    upper = np.hypot(1.29*u,v)
    angle = np.arctan2(v,1.29*u)
    radius = .121+.025*smooth(-.08,.29,np.cos(8.*angle))
    wheel = smooth(.016,.006,abs(upper-radius))
    bore = smooth(.018,.007,abs(abs(v)+1.69*abs(u)-.076))
    sigil = np.maximum(wheel,bore)*smooth(2.331,2.436,z)
    trim = np.maximum.reduce((grate,mark,band,shin,sigil))
    plate = smooth(.17,.451,metal)*smooth(.044,.16,r)
    high = hot_plate(x,y,z,color,rough,metal,plate,trim,fire)
    return high - .19*slit, heat


def mastiff(x, y, z, color, rough, metal):
    r, g, b = color.T.copy()
    p = abs(x)
    seams = smooth(.131,.462,r-b)*smooth(.319,.73,r)
    eye = smooth(-.765,-.846,y)*smooth(1.088,1.127,z)*smooth(1.191,1.157,z)
    # 등뼈 쪽의 겹판과 목의 사슬에만 광택을 준다. 가슴과 다리는 검게 탄 거친 털이다.
    mantle = smooth(.65,.8,z+.93*p)*smooth(.7,.5,y)*smooth(-.69,-.52,y)*smooth(.72,.86,z)
    plate = np.maximum(mantle,smooth(.224,.45,metal)*smooth(.48,.63,z))
    plate *= smooth(.059,.14,r)
    strand = fur(x,y,z,1.145,False)
    coat = (1.-plate)*(1.-seams)
    color *= (1.+coat*(.152*strand-.101))[:,None]
    mix(metal,coat,.027)
    mix(rough,coat,.752+.046*strand)
    # 등판에 좌우로 벌어진 쐐기 네 개를 반복하고, 그 끝은 판 가장자리에서 끊는다.
    run = y-.81*p+.197
    strip = abs(run-.154*np.round(run/.154))
    rows = smooth(-.302,-.241,run)*smooth(.392,.294,run)*smooth(.22,.138,p)*smooth(.94,1.038,z)
    line = smooth(.019,.007,strip)*rows* smooth(-.425,-.341,y)
    chain = smooth(.083,.218,r-b+.063)*smooth(.35,.57,r)*smooth(-.28,-.44,y)*smooth(-.713,-.555,y)
    trim = np.maximum(line,chain)
    warm = seams*(.72+.28*g)
    heat = np.minimum(1.,warm*(.82+.68*eye))
    return hot_plate(x,y,z,color,rough,metal,plate,trim,seams) + .148*strand*coat-.241*seams, heat



def bandit(x,y,z,color,rough,metal):
    r,g,b = color.T.copy()
    p = abs(x)
    # 견갑과 붉은 두건은 위에서 보이므로 색을 분리한다. 얼굴과 가죽끈에는 누비 무늬가 들어가지 않는다.
    cowl = smooth(1.33,1.457,z)*smooth(.091,.205,r-g)*smooth(.224,.142,p)
    cowl *= 1.-smooth(1.586,1.635,z)*smooth(1.708,1.676,z)*smooth(-.073,-.111,y)*smooth(.101,.068,p)
    pad = smooth(.035,.118,g-b)*smooth(.225,.38,g)*smooth(1.58,1.435,z)*smooth(.599,.68,z)
    iron = smooth(.087,.448,metal)*(1.-pad)
    braid = noise(217.*(z-.47*x),126.*y+37.*x)
    warp = noise(92.*x-14.*y,z*7.+y*9.)
    grain = noise(118.*x+63.*z,147.*y+31.*x)
    laps = (np.cos(45.*z+17.*y)+1.)*.5
    trim = smooth(.013,.002,abs(p-.048+.135*y))*smooth(1.654,1.731,z)
    mix(color,cowl,np.array([.495,.043,.094])+(.051*warp+.023*braid+.027*laps+.47*(r-.302))[:,None])
    mix(color,cowl*trim,np.array([.87,.499,.19]))
    mix(rough,cowl,.758+.081*braid)
    mix(metal,cowl,.31*trim)
    distance = np.minimum(abs(np.sin(47.*(z+x*.93)+33.*y)),abs(np.sin(47.*(z-x*.93)+33.*y)))
    tuft = smooth(.055,.78,distance)
    thread = smooth(.24,.037,distance)
    mix(color,pad,np.array([.723,.536,.274])*(.834+.114*tuft+.057*braid-.17*thread+.98*(g-.41))[:,None])
    mix(rough,pad,.741+.138*grain)
    mix(color,iron,np.array([.825,1.047,1.235])*((g+.043)*(.901+.091*warp+.084*grain))[:,None])
    mix(rough,iron,.414+.104*grain)
    mix(metal,iron,.862)
    return .062*grain + .17*cowl*trim + pad*(.261*tuft+.071*braid) + .087*iron*warp


def ranger(x,y,z,color,rough,metal):
    r,g,b = color.T.copy()
    p = abs(x)
    leaf = smooth(-.014,.032,g-r)*smooth(.03,.105,g-b)
    hood = leaf*smooth(1.428,1.536,z)
    wood = (1.-leaf)*smooth(.026,.134,r-b)*smooth(.47,.321,r)
    bark = noise(98.*x+123.*y+.75*np.sin(17.*z),9.*z)
    flake = noise(41.*x-23.*z,53.*y+9.*z)
    fiber = noise(179.*p+46.*y,95.*z+91.*y)
    # 갈라진 거목의 껍질과 올리브색 겹잎 사이에 가느다란 금빛 잎맥을 넣는다.
    groove = smooth(.48,.84,bark-.219*flake)
    mix(color,wood,np.array([1.32,1.09,.81])*((r+.019)*(.84+.261*bark+.131*flake-.36*groove))[:,None])
    mix(rough,wood,.799+.112*flake)
    mid = abs(p-.024+.019*np.sin(z*21.+12.*y))
    step = abs(np.sin(46.*(z-.57*p-.86*y)+.13*flake))
    ribs = smooth(.205,.053,step)*smooth(.27,.186,p)
    gold = hood*smooth(.008,.002,abs(p-.031-.45*abs(y+.037)))
    pigment = np.array([.342,.403,.112])*(.87+1.82*(g-.23)+.069*flake+.058*fiber)[:,None]
    mix(color,leaf,pigment)
    mix(color,hood,np.array([.089,.239,.147])*(.964+2.12*(g-.19)+.146*flake+.055*fiber)[:,None])
    vein = np.maximum(.59*ribs*leaf*(1.-hood),.97*gold)
    vein = np.maximum(vein,smooth(.007,.001,mid)*.461*leaf)
    mix(color,vein,np.array([.943,.716,.207]))
    mix(metal,leaf,.031+vein*.758)
    mix(rough,leaf,.56+.092*flake-.18*vein)
    mask = smooth(1.51,1.574,z)*smooth(-.085,-.133,y)*smooth(.434,.672,r)
    color += mask[:,None]*np.array([.144,.179,.184])
    return leaf*(.076*fiber+.061*flake)+vein*.324+wood*(.185*bark+.106*flake-.121*groove)


def breaker(x,y,z,color,rough,metal):
    r,g,b = color.T.copy()
    p = abs(x)
    leather = smooth(.145,.263,r-g)*smooth(2.024,1.873,z)
    hammer = noise(43.*x+24.*z,36.*y-13.*z)
    dust = noise(113.*x-96.*y,145.*z+17.*x)
    grit = noise(14.*x+6.*z,11.*y-7.*z)
    # 두꺼운 앞치마에는 덧댄 가죽, 솔기와 짧은 마름모 꼴의 광산 표식을 남긴다.
    seam = abs(p-.218+.027*np.cos(9.*z))
    stitch = smooth(.014,.004,seam)*smooth(-.26,.31,np.sin(z*143.))*smooth(-.151,-.21,y)
    stamp = abs(.92*p+abs(z-1.33)-.151)
    inlay = np.maximum(smooth(.014,.005,stamp),smooth(.011,.004,abs(stamp-.049))*.73)
    inlay *= smooth(-.143,-.225,y)*smooth(.21,.131,p)*smooth(.201,.125,abs(z-1.33))
    trim = leather*np.maximum(stitch,inlay)
    hide = np.array([.374,.074,.098])*(.995+1.64*(r-.417)+.109*grit+.128*dust)[:,None]
    mix(color,leather,hide)
    mix(color,trim,np.array([.904,.57,.226]))
    mix(rough,leather,.631+.074*dust-.227*trim)
    mix(metal,leather,.034+.621*trim)
    # 광부의 살갗에 번진 원본 금속 마스크가 견갑 전체에 닿지 않도록 한다.
    steel = smooth(.231,.496,metal)*smooth(1.966,1.847,z)*(1.-leather)
    skin = smooth(1.42,1.68,z)*smooth(.783,.551,p)*smooth(.277,.379,p)
    steel *= 1.-skin
    mix(metal,skin,.034)
    mix(rough,skin,.739+.077*grit)
    color += skin[:,None]*np.array([.062,.029,.012])
    mix(color,steel,np.array([.775,.983,1.175])*(g+.037+.038*hammer+.021*dust)[:,None])
    mix(rough,steel,.429+.069*hammer)
    mix(metal,steel,.856)
    copper = smooth(1.887,2.004,z)*smooth(.129,.378,r-b)*smooth(.21,.64,metal)
    mix(color,copper,np.array([1.183,.687,.443])*(r+.047*hammer+.031*dust)[:,None])
    mix(rough,copper,.408+.092*dust+.056*hammer)
    mix(metal,copper,.907)
    lamp = smooth(.114,.056,np.hypot(x,z-2.072))*smooth(-.201,-.238,y)*smooth(.21,.493,g-b)
    mix(color,lamp,np.array([1.,.841,.25]))
    mix(rough,lamp,.226)
    return .072*dust+.191*trim+.108*leather*hammer+.137*(copper+steel)*hammer, lamp*.83


def warden(x, y, z, color, rough, metal):
    # 짙은 청색은 칠보, 황금 테와 노출된 은색 모서리만 금속이다.
    r, g, b = color.T.copy()
    p = abs(x)
    gilt = smooth(.021, .137, r-b)*smooth(.19, .48, r)
    silver = smooth(.251, .544, r)*smooth(.198, .063, abs(b-r))*(1.-gilt)
    enamel = smooth(.105, .302, b)*smooth(.02, .151, b-r)
    crystal = smooth(.08, .168, g-r)*smooth(.31, .514, b)
    peen = noise((p+.43*y)*149., (z-.31*y)*109.)
    cloud = noise((p-.6*y)*18., (z+.41*x)*13.)
    scratch = noise((y+.59*x+.106*z)*193., (x-z*.42)*9.)
    # 몸판과 견갑에만 밤하늘처럼 성긴 운모와 별가루가 보인다.
    plate = smooth(1.16, 1.51, z)*smooth(1.24, .77, p)
    mica = smooth(.648, .964, noise((x+y)*84., (z+y*.38)*86.)+cloud*.139)*plate*enamel
    shade = np.clip(b*1.46+.047*peen+.101*cloud+.036*scratch, .08, .94)
    mix(color, enamel, np.array([.032,.046,.072])+shade[:,None]*np.array([.183,.252,.583]))
    mix(rough, enamel, .312+.067*cloud+.073*scratch)
    mix(metal, enamel, .13)
    # 장화와 장갑, 견갑의 끝은 은청색 금속으로 분리하고 허벅지와 위팔의 가죽은 빛을 흩뜨린다.
    boot = smooth(.348,.307,z+.148*(p-.361))
    hand = smooth(1.037,1.103,p)
    tips = smooth(.35,.478,p)*smooth(2.45,2.625,z)*smooth(.926,.772,p)
    steel = np.maximum(boot,np.maximum(hand,tips))*enamel
    mix(color, steel, np.array([.491,.618,.706])*(shade+.359-.184*hand-.079*boot)[:,None])
    mix(rough, steel, .33+.066*scratch)
    mix(metal, steel, .89)
    edge = z-.478*abs(p-.221)-.214*abs(y)
    thigh = smooth(.666,.697,edge)*smooth(1.085,.965,edge)
    leather = np.maximum(thigh,smooth(.623,.711,p)*smooth(.809,.72,p))*enamel
    mix(color, leather, np.array([.129,.146,.199])*(shade+.57)[:,None])
    mix(rough, leather, .601+.08*peen)
    mix(metal, leather, .012)
    trim = smooth(.011,.004,abs(edge-.652))*enamel
    mix(color, trim, np.array([.872,.669,.379]))
    mix(rough, trim, .351+.054*peen)
    mix(metal, trim, .91)
    joint = smooth(.299, .127, b)*smooth(.331,.129,r)
    mix(metal, joint, .052)
    mix(rough, joint, .55+.048*peen)
    mix(color, silver, np.array([.824,.874,.911])*(.617+.561*r+.048*scratch)[:,None])
    mix(rough, silver, .316+.082*scratch)
    mix(metal, silver, .946)
    mix(color, mica, np.array([.788,.768,.598]))
    mix(rough, mica, .294)
    mix(metal, mica, .816)
    mix(color, gilt, np.array([1.,.786,.431])*np.clip(.307+.834*r+.071*peen,.38,1.)[:,None])
    mix(rough, gilt, .278+.046*cloud+.059*peen)
    mix(metal, gilt, .975)
    # 흉갑의 방위반과 눈썹 위의 작은 마름모에 같은 빛깔의 원석을 끼운다.
    chest = smooth(.048, .031, abs(x-.016)+abs(z-2.165))*smooth(-.246, -.303, y)
    brow = smooth(.033, .019, abs(x)+.7*abs(z-2.701))*smooth(-.101, -.12, y)
    gem = np.maximum(crystal, np.maximum(chest, brow)*smooth(.35,.075,r))
    mix(color, gem, np.array([.235,.963,1.])*(.906+.071*cloud+.054*peen)[:,None])
    mix(rough, gem, .16)
    mix(metal, gem, .023)
    return .14*trim+.087*gilt*peen+.19*gem+.085*mica+.051*scratch*enamel+.044*peen+.085*silver


def megalith(x, y, z, color, rough, metal):
    r, g, b = color.T.copy()
    # 원래 이끼와 심장석의 경계를 보존한다. 자세가 바뀌어도 무늬는 돌 조각에 붙어 있다.
    crystal = smooth(.045, .164, np.minimum(g,b)-r)
    moss = smooth(.031, .118, np.minimum(g,r)-b)*smooth(-.024, .006, g-r)
    stone = (1.-crystal)*(1.-moss)
    u = x+.63*y+.24*z
    v = z-.42*x+.56*y
    drift = noise(u*7.,v*6.)
    flake = noise((x-.87*y)*111.,(z+.72*y)*93.)
    grains = noise(u*213.,v*172.)
    curl = noise(u*38.+drift,v*36.)
    # 석재 결은 굵은 층리와 그 틈의 가는 방해석, 황철석을 따로 계산한다.
    fold = noise((u+.052*drift)*6.,(v+.066*drift+.006*curl)*14.)
    calcite = smooth(.196,.026,abs(fold+.096*curl))*stone
    pyrite = calcite*smooth(.04,.68,curl+.22*grains)*smooth(.471,.941,z)
    vein = smooth(.117,.016,abs(fold-.424))*smooth(.22,.76,drift)*stone
    light = smooth(.18,.535,r*.62+g*.38)
    chips = smooth(.62,.97,grains+.28*curl)
    size = .657+.39*light+.091*drift+.052*flake+.038*grains
    tone = np.stack([r*.926, g*.991, (b*.63+.52*r)],axis=1)
    mix(color, stone, tone*size[:,None]+.098*calcite[:,None]+.057*chips[:,None])
    mix(rough, stone, .76-.205*light+.09*grains+.062*curl)
    mix(metal, stone, .013)
    # 실처럼 뻗은 지의류 위에 노란 포자와 짙은 잎밑을 함께 둔다.
    bloom = smooth(.03,.57,drift+.32*curl+.25*grains)
    stem = noise((x-.62*y+.011*curl)*163., (z+.16*y)*26.)
    lichen = np.column_stack([r*.644, g*.805, g*.591])*(.86+.204*stem+.124*grains)[:,None]
    mix(color, moss, lichen+bloom[:,None]*np.array([.239,.134,.0]))
    mix(rough, moss, .812+.068*grains+.033*stem)
    alloy = np.maximum(vein,pyrite)
    mix(color, alloy, np.array([.912,.699,.319])*(.905+.092*grains)[:,None])
    mix(metal, alloy, .939)
    mix(rough, alloy, .346+.08*grains+.075*drift)
    # 마력 충전 시 게임 재질이 청록 영역만 읽어 빛낸다. 눈과 가슴의 원석을 같은 톤으로 유지한다.
    dx, dz = (x-.004)/.106, (z-1.232)/.136
    radius = abs(dx)+np.where(dz<0.,-.838*dz,dz)
    heart = crystal*smooth(1.13,.97,radius)*smooth(-.315,-.38,y)
    plane = dx*.57+dz+.05
    facet = smooth(-.023,.031,plane)*smooth(.974,.531,radius)
    rim = smooth(.746,.835,radius)*smooth(1.,.95,radius)
    line = np.maximum(smooth(.048,.007,abs(plane)),smooth(.065,.004,abs(abs(dx)-.41*abs(dz))))
    core = np.clip(.22+.63*g+.079*curl+.067*drift+.22*facet+.173*rim+.163*line,.404,1.)
    mix(color, crystal, np.array([.133,.879,.979])*core[:,None])
    mix(rough, crystal, .126+.044*curl)
    mix(metal, crystal, .035)
    mix(metal, heart, .738-.34*facet-.227*line)
    mix(rough, heart, .101+.071*rim)
    return (.104*calcite+.084*alloy+.092*flake+.087*grains+.102*chips)*stone+(.23*stem+.106*curl+.131*grains)*moss+.21*line*heart


def crawler(x, y, z, color, rough, metal):
    # 앞쪽은 높은 큰턱, 뒤쪽은 낮게 기울어진 두 장의 딱지날개다.
    r, g, b = color.T.copy()
    p = abs(x)
    jaw = smooth(.688, .834, z)*smooth(-.18, -.345, y)
    wing = smooth(-.082, .03, y)*smooth(.346, .241, p)*smooth(.343, .48, z+.46*y)
    iron = noise(y*11.+x*3., z*17.-x*9.)
    pore = noise(x*139.+y*76., z*123.-y*130.)
    vein = noise(x*43.+z*29., y*22.-z*12.)
    fleck = noise(x*97.-z*52., y*64.+z*56.)
    ridge = p+.043*(y-.135)**2+.132*y*y-.004*vein
    furrow = np.cos(ridge*148.)
    spine = smooth(.022, .005, p)
    flute = smooth(.41, .98, furrow)
    pit = smooth(.29, .84, pore+.28*iron)*flute
    # 구리 광맥은 원본의 붉은 석질 무늬를 따라가며, 녹은 금속의 가장자리에만 남긴다.
    exposed = np.maximum(smooth(.053, .195, r-g), smooth(.13, .61, metal))
    streak = np.maximum(exposed, smooth(.63,.94,iron+.47*vein)*wing)
    oxide = smooth(.02, .32, streak)*smooth(.92, .35, streak)*smooth(-.52,.34, vein+.4*fleck)
    facet = smooth(.344,.59,ridge+.38*y)*wing
    cap = smooth(-.513,-.8,y)*jaw
    scratch = smooth(.29,.9,noise((p+y*.4)*178.,(y-z)*22.))
    chitin = (1.-streak)*(.5+.5*wing)
    tint = np.array([.022,.094,.123],dtype='f')
    color += chitin[:,None]*(tint+.052*iron[:,None])
    color *= (1.+.117*fleck+.072*pore+wing*(.224*furrow-.51*pit-.52*spine))[:,None]
    mix(rough, chitin, .308+.09*vein+.16*pit+.041*pore)
    mix(metal, chitin, .042)
    value = .751+.177*iron+.16*vein+.093*pore
    mix(color, .8*streak, value[:,None]*np.array([.88,.434,.204],dtype='f'))
    mix(rough, streak, .31+.079*vein+.073*pore)
    mix(metal, streak, .886-.174*fleck)
    mix(color, oxide, np.array([.166,.554,.507],dtype='f'))
    mix(rough, oxide, .69+.08*pore)
    mix(metal, oxide, .023)
    # 큰턱 끝과 안쪽 톱니의 긁힌 단면을 살린다.
    bite = jaw*smooth(.246,.113,p-.09*vein)*smooth(-.26,-.45,y)
    wear = np.maximum(.89*cap, .76*bite)*(.71+.29*scratch)
    mix(color, wear, np.array([.923,.716,.449],dtype='f'))
    mix(rough, wear, .245+.128*scratch)
    mix(metal, wear, .793)
    return (.322*furrow-.374*pit-.334*spine+.081*facet)*wing+.149*streak+.12*oxide+.063*fleck+.052*pore-.104*scratch*jaw


def reef(x, y, z, color, rough, metal):
    # 모래빛 등껍질의 푸른 돌기는 그대로 두고, 다리 관절과 집게의 각질을 나눈다.
    r, g, b = color.T.copy()
    p = abs(x)
    blue = smooth(.033, .139, b-r)*smooth(.275, .497, b)
    scale = noise((p+.85*z)*12., y*15.-x*4.)
    fleck = noise((x-z*.7)*52., (y+z*.86)*57.)
    grit = noise((x+y)*144., z*178.-y*116.)
    wet = smooth(.74, .09, z+.089*scale+.032*fleck)
    claw = smooth(1.015, 1.28, z)*smooth(-.38,-.56,y)*smooth(.035,.138,p)
    leg = smooth(.47,.77,p)*smooth(1.21,.83,z)
    shell = smooth(.52,.92,z)*smooth(.675,.443,p)*(1.-claw)
    vermilion = smooth(.113,.278,r-g)*(1.-blue)
    # 붉은 조각마다 바탕의 채도와 반점 간격을 달리한다.
    u = p*14.+y*6.+z*11.+.16*scale
    v = y*17.-x*5.+z*9.+.21*scale
    cell = noise(u,v)+.124*fleck+.127*grit
    spots = smooth(.334,.596,cell)
    rim = smooth(.15, .021, abs(cell-.363))
    chalk = spots*(.656*claw+.39*leg+.173*shell)*(1.-blue)
    glaze = smooth(.08,.4,r)*(.274+.585*vermilion)
    color *= (1.+.112*scale+.081*fleck+.058*grit-.18*rim)[:,None]
    color += glaze[:,None]*np.array([.188,.037,.018],dtype='f')
    mix(color, .85*chalk, np.array([1.,.875,.646],dtype='f'))
    # 치켜든 집게 안쪽의 어두운 끝과 바로 아래 밝은 띠를 잡는다.
    # 오른쪽 집게 끝은 왼쪽보다 약 29cm 더 벌어져 있고 집게 자체도 짧다.
    width = np.where(x < 0., p-.188, p+.064)
    edge = width+.36*(y+.63)-.191*(z-1.31)+.034*scale+.022*fleck
    tip = smooth(.474,.375,edge)*claw
    stripe = smooth(.059,.018,abs(edge-.511))*claw
    mix(color,.49*stripe,np.array([.983,.741,.434],dtype='f'))
    mix(color,.842*tip,np.array([.109,.114,.135],dtype='f')*(.96+.249*scale[:,None]))
    # 굵은 돌기 주변 염분과 자잘한 껍데기 결에만 마른 거칠기를 남긴다.
    salt = smooth(.43,.81,scale-.23*fleck+.349*grit)*shell*(1.-blue)
    color += salt[:,None]*np.array([.168,.154,.129],dtype='f')
    mix(rough,.83*claw,.283+.064*fleck+.034*grit+.059*spots)
    mix(rough, .75*wet, .236+.049*scale+.051*grit)
    mix(rough,salt,.816)
    mix(metal,leg,.012)
    mix(color,blue,np.array([.072,.407,.526],dtype='f')*(1.+.23*scale[:,None]))
    mix(rough,blue,.211)
    mix(rough,tip,.191+.047*fleck)
    return .226*salt+.156*chalk-.141*rim+.16*scale+.169*fleck+.122*grit+.18*blue


def brocade(x, y, z):
    # 서로 엇갈리는 네 잎 무늬와 가운데 금사를 한 벌의 반복 폭에 맞춘다.
    row = z * 9.5 + .21 * np.sin(18. * x) + y
    u = ((x * 12. + y * 3. + .5 * np.floor(row) + .5) % 1.) - .5
    v = (row % 1.) - .5
    radius = np.hypot(u, v)
    bud = abs(radius - .289 - .069 * np.cos(4. * np.arctan2(v, u)))
    return smooth(.062, .014, bud) + smooth(.109, .049, radius)


def prior(x, y, z, color, rough, metal):
    r, g, b = color.T.copy()
    p = abs(x)
    tarnish = noise(12.*x + 6.*y, 13.*z - 8.*y)
    hammer = noise(68.*x - 39.*y, 61.*z + 37.*y)
    file = noise(24.*x + 17.*z, 229.*(z + .39*p - .71*y))
    plate = smooth(.167, .349, g)*smooth(.26, .42, r)*smooth(.41, .675, g/(r+.001))
    # 어깨와 투구의 금테를 가슴판의 빗살 모양 금박과 잇는다.
    wing = smooth(1.33, 1.54, z)*smooth(.211, .27, p)
    crown = smooth(1.705, 1.774, z)*smooth(.179, .093, p)
    crest = smooth(.02, .008, abs(p - .023))*crown
    chest = smooth(.23, .16, p)*smooth(1.108, 1.203, z)*smooth(1.657, 1.57, z)
    axis = z - .82*p
    braid = np.minimum(abs(axis - 1.403), abs(axis - 1.365))
    ridge = smooth(.014, .003, braid)*chest + smooth(.014,.006,abs(p-.016))*chest
    edge = abs(p + .41*(z - 1.5) - .384)
    trim = smooth(.016,.006,edge)*wing*smooth(1.404,1.491,z)
    gild = np.maximum(np.maximum(ridge, crest), trim)
    wear = smooth(.068, .234, r - b)*smooth(.21, .135, b)
    flake = smooth(.41,.75,tarnish + .28*hammer + .17*file)
    shine = (.945 + .11*tarnish + .061*hammer + .048*file)
    steel = np.column_stack((r*.884, g*.997+.036, b*.887+.218))
    mix(color, plate, steel*shine[:,None])
    mix(metal, plate, .777 - .396*flake)
    mix(rough, plate, .375 + .088*tarnish + .059*hammer + .127*flake)
    gold = plate*np.maximum(gild*(1.-.5*flake), wear*.66)
    mix(color, gold, np.array([.932,.659,.276],dtype='f')*shine[:,None])
    mix(metal, gold, .951)
    mix(rough, gold, .25+.085*hammer)
    # 견갑의 장미는 속이 어둡고 외곽에만 햇빛을 받는 꽃잎 결을 넣는다.
    red = smooth(.141,.251,r-g)*smooth(.44,.165,g)
    bloom = red*smooth(1.154,1.305,z)*smooth(.19,.244,p)*smooth(.282,.464,r)
    curl = noise(39.*p+19.*z,42.*z-.6*tarnish-49.*y)
    lip = smooth(.245,.038,abs(curl-.416+.132*hammer))*bloom
    color *= (1.+bloom*(.098 + .436*curl-.115*hammer))[:,None]
    mix(color, .67*lip, np.array([.956,.274,.301],dtype='f'))
    mix(rough, bloom, .657 + .056*file)
    mix(metal, bloom, .012)
    cloth = smooth(.12,.235,r-g)*smooth(1.124,1.03,z)*smooth(.199,.129,p)
    thread = brocade(x,y,z)*cloth
    color *= 1.+cloth[:,None]*np.array([.237,-.192,-.037],dtype='f')
    mix(color,.57*thread,np.array([.82,.466,.126],dtype='f')*shine[:,None])
    mix(rough,cloth,.746-.341*thread+.093*file)
    mix(metal,cloth,.035+.643*thread)
    return .305*gold+.104*hammer+.076*file-.139*flake*plate+.228*curl*bloom+.311*lip+.241*thread


def widow(x, y, z, color, rough, metal):
    r, g, b = color.T.copy()
    p = abs(x)
    stain = noise(27.*x - 14.*y, 21.*z + 16.*y)
    grain = noise(137.*(x - .55*y), 182.*(z + .61*y))
    weft = noise(57.*x+33.*y, 212.*(z+.47*p)+.51*stain)
    hair = smooth(1.772,1.827,z)
    bone = smooth(.317,.551,g)*smooth(.364,.566,r)*(1.-hair)*smooth(1.02,1.176,z)
    # 이마와 갈비뼈 안쪽에는 묵은 얼룩과 가는 균열이 남아 있다.
    warp = noise(53.*x+24.*y, 66.*z-39.*y)
    seam = noise(13.*x+12.*y+.13*warp,18.*z-7.*y+.29*stain)
    crack = smooth(.112,.021,abs(seam-.313))*bone*smooth(-.46,.279,stain)
    color *= (1.+bone*(.058+.127*stain+.069*warp+.068*grain)-.381*crack)[:,None]
    mix(rough, bone, .633+.084*stain+.068*grain)
    mix(metal, bone, .011)
    mix(rough, hair, .59+.092*weft)
    mix(metal, hair, .029)
    # 목의 검은 깃은 남기고 견갑의 푸른 반사와 진홍색 꽃장식을 분리한다.
    pauldron = smooth(1.318,1.411,z)*smooth(1.616,1.505,z)*smooth(.13,.196,p)*smooth(.113,.038,r-g)
    crown = smooth(1.71,1.79,z)*smooth(.337,.181,g)*smooth(.012,.076,p)
    color += pauldron[:,None]*np.array([.012,.078,.153],dtype='f')
    mix(metal, pauldron, .794)
    mix(rough, pauldron, .319+.073*stain+.068*grain)
    braid = smooth(.013,.004,abs(z + .55*p - 1.579))*pauldron
    mix(color, braid, np.array([.842,.544,.256],dtype='f'))
    color += crown[:,None]*np.array([.269,.012,.056],dtype='f')*(1.+.461*warp[:,None])
    velvet = smooth(.051,.151,r-g)*smooth(.024,.076,b)*(1.-bone)*(1.-pauldron)*(1.-hair)
    # 양손을 편 각도가 달라 등 중심에서 손가락 끝까지의 거리가 약 5cm 다르다.
    cuff = p - .32*(z-1.) - np.where(x > 0., .491, .439)
    band = smooth(.016,.005,abs(cuff))*smooth(.37,.437,p)*velvet
    petals = brocade(x,y,z)*velvet*smooth(.016,.131,p)*smooth(.017,-.03,cuff)
    nap = .18*stain+.058*weft+.122*warp
    color *= 1.+velvet[:,None]*(np.array([.245,.026,.181],dtype='f')+nap[:,None])
    mix(color, .397*petals+.72*band,np.array([.772,.351,.188],dtype='f')*(1.+nap[:,None]))
    mix(rough, velvet, .739-.359*petals-.37*band+.092*weft)
    mix(metal, velvet, .012+.394*petals+.621*band)
    return .097*grain+.153*weft*(hair+velvet)-.344*crack+.231*braid+.186*petals+.231*band+.127*warp*crown


def corsair(x, y, z, color, rough, metal):
    r, g, b = color.T.copy()
    p = abs(x)
    tide = noise(18.*x+11.*y, 14.*z-7.*y)
    bloom = noise(39.*x-16.*y, 51.*z+29.*y)
    dot = noise(151.*(x+.68*y), 156.*(z-.45*y))
    weave = noise(201.*(x+.63*y-.24*z), 53.*z-34.*y)
    skin = smooth(.009,.061,g-r)*smooth(.011,.049,g-b)
    navy = smooth(.022,.086,b-r)*smooth(.014,.049,b-g)
    shell = smooth(-.157,-.21,x)*smooth(1.37,1.437,z)*smooth(.02,.082,r-g)
    hat = smooth(1.712,1.764,z)
    piping = smooth(.052,.134,g-b)*smooth(.29,.472,r)*smooth(.014,.078,r-g)
    fitting = smooth(.062,.125,g-b)*smooth(.31,.487,r)*smooth(.041,.119,r-g)
    brass = np.maximum(piping*hat, fitting*(1.-hat))
    # 어깨에 남은 녹청은 구리빛 견갑과 황동 버클 부분에만 돋는다.
    stain = smooth(.336,.721,.74*tide+.654*bloom+.578*dot)
    oxide = stain*np.maximum(shell,.861*brass*(1.-.74*hat))
    mix(color, .747*shell, np.array([.654,.306,.151],dtype='f')*(.941+.162*tide[:,None]))
    mix(color, .672*brass, np.array([.946,.693,.287],dtype='f')*(.954+.146*bloom[:,None]))
    mix(rough, np.maximum(shell,brass), .278+.072*tide+.091*dot)
    mix(metal, np.maximum(shell,brass), .868+.082*bloom)
    mix(color, oxide, np.array([.139,.452,.396],dtype='f'))
    mix(metal, oxide, .034)
    mix(rough, oxide, .735)
    # 물을 먹은 부츠와 팔에 남은 흔적, 옷의 빛바랜 색을 나눈다.
    water = z+.052*tide+.017*bloom
    wet = smooth(.248,.178,water)
    salt = smooth(.046,.004,abs(water-.245))*smooth(-.323,.465,bloom+.61*dot)
    mix(rough, wet, .211+.043*dot)
    color *= (1.-.19*wet+.158*navy*weave+.067*bloom+.045*dot)[:,None]
    color += navy[:,None]*np.array([-.026,.036,.069],dtype='f')
    mix(rough, navy, .726+.093*weave)
    spot = smooth(.18,.61,tide+.38*bloom+.231*dot)*skin
    color += skin[:,None]*np.array([-.033,.074,.068],dtype='f')
    mix(color, .63*spot, np.array([.067,.214,.165],dtype='f'))
    mix(rough, skin, .349+.11*tide+.085*dot)
    salt += navy*smooth(.493,.87,.71*bloom+.51*dot+.352*tide)
    mix(color, .47*salt, np.array([.901,.897,.72],dtype='f'))
    mix(rough, salt, .794)
    return .221*salt+.19*oxide+.117*weave*navy+.083*dot+.129*bloom-.23*spot


def yeti(x, y, z, color, rough, metal):
    r, g, b = color.T.copy()
    p = abs(x)
    blue = smooth(.075,.187,b-r)*smooth(.022,.123,g-r)
    horn = smooth(2.341,2.479,z)*smooth(.043,.007,b-r)*smooth(.11,.239,p)
    iron = smooth(.23,.7,metal)*(1.-blue)*(1.-horn)
    mass = noise((x+.56*y)*7., (z-.78*y)*9.)
    granule = noise(41.*(x+z*.49), 59.*(y-.52*z))
    pore = noise(142.*(x-y), 159.*(z+.61*y))
    # 얼음 안쪽의 짙은 색과 기포로 희어진 깨진 결이 한 방향으로 흐른다.
    field = noise(9.*p+3.*z-8.*y+.27*mass, 10.*z+4.*y+.13*granule)
    line = abs(field-.243+.036*pore)
    rift = smooth(.137,.029,line)*smooth(-.51,.284,mass)*blue
    crack = smooth(.034,.006,line)*rift
    frost = smooth(.079,.503,mass+.533*granule+.265*pore)
    beard = smooth(.343,.522,r)*smooth(1.71,1.94,z)*smooth(.489,.214,p)*blue
    # 수염 끝이 아래로 갈라지고 뿔은 바깥으로 굽는 방향을 따른다.
    shard = noise(133.*(x+.43*y+.215*p*z), 16.*z)
    band = noise(74.*(p+.54*y+.51*z), 17.*(z-.64*p))
    color *= (1.+blue*(.18*mass+.113*granule+.047*pore)-.324*crack)[:,None]
    color += blue[:,None]*np.array([-.02,.035,.054],dtype='f')
    # 면이 좁은 미간과 눈은 어두운 빙색을 남겨 수염과 구분한다.
    brow = smooth(2.254,2.379,z)*smooth(.239,.158,p)*smooth(-.16,-.242,y)
    ice = np.maximum(.476*rift, frost*blue*.26)*(1.-.971*brow)
    color *= (1.-.334*brow*blue)[:,None]
    mix(color, ice, np.array([.686,.917,1.],dtype='f'))
    mix(rough, blue, .255+.07*granule+.207*ice+.026*pore)
    mix(metal, blue, .008)
    color *= (1.+.22*beard*shard+.327*horn*band)[:,None]
    mix(rough, beard, .449+.14*shard)
    mix(rough, horn, .501+.075*band)
    mix(metal, horn, .019)
    # 견갑 윗면에 하얗게 낀 서리 아래로 단조 흔적을 남긴다.
    crest = smooth(2.11,2.412,z+.127*field)*smooth(.374,.562,p)
    snow = smooth(.21,.793,.61*mass+.596*granule+.379*pore)*iron*crest
    color *= 1.+iron[:,None]*np.array([.034,.181,.262],dtype='f')
    mix(rough, iron, .314+.107*granule+.071*pore)
    mix(metal, iron, .867)
    mix(color, snow, np.array([.76,.867,.951],dtype='f'))
    mix(rough, snow, .81)
    mix(metal, snow, .016)
    return .415*ice-.383*crack+.257*shard*beard+.237*band*horn+.086*granule+.101*pore+.297*snow


def oracle(x, y, z, color, rough, metal):
    r, g, b = color.T.copy()
    p = abs(x)
    swirl = noise(17.*x-11.*y, 19.*z+14.*y)
    wart = noise(66.*x+45.*y, 61.*z-31.*y)
    pore = noise(181.*x-78.*y, 194.*z+71.*y)
    skin = smooth(.051,.149,b-g)*smooth(.008,.067,r-g)
    jade = smooth(.045,.156,g-r)*smooth(.013,.088,g-b)*smooth(.242,.304,p)
    bone = smooth(.19,.493,g)*smooth(.054,.163,g-b)*smooth(.308,.348,p)
    # 눈과 어깨의 옥 장식이 비슷한 색이라 눈두덩 안에서만 동공을 그린다.
    eye = smooth(.073,.207,g-b)*smooth(.238,.191,p)*smooth(-.373,-.408,y)
    u = (p-np.where(x>0.,.149,.137))*.82+(y+np.where(x>0.,.441,.479))*.56
    v = z-np.where(x>0.,1.588,1.596)
    iris = np.hypot(u,v)
    pupil = smooth(1.12,.721, np.hypot(u/.034,v/.012))
    rays = np.cos(31.*np.arctan2(v,u)+3.*wart)
    limbus = smooth(.032,.051,iris)
    color *= (1.+skin*(.211*swirl+.114*wart+.052*pore))[:,None]
    fleck = smooth(.233,.663,swirl+.52*wart+.146*pore)*skin
    ridge = smooth(.551,.793,wart+.169*pore)*skin
    mix(color, .69*fleck, np.array([.131,.063,.212],dtype='f'))
    mix(color, .444*ridge, np.array([.734,.397,.533],dtype='f'))
    mix(rough, skin, .427+.093*swirl+.048*pore+.052*ridge)
    # 어깨 고리의 옥색 바탕에 밝은 맥과 금박을 넣고 뼈는 무광으로 둔다.
    vein = smooth(.165,.016,abs(swirl-.22+.17*wart))*jade
    gilt = smooth(.04,.013,abs(swirl-.22+.17*wart))*jade
    color += jade[:,None]*np.array([-.031,.051,.125],dtype='f')
    mix(color, .493*vein, np.array([.756,.956,.802],dtype='f'))
    mix(color, gilt, np.array([.936,.708,.247],dtype='f'))
    mix(metal, jade, .021+.855*gilt)
    mix(rough, jade, .238+.03*wart)
    color *= (1.+bone*(.158*swirl+.123*wart-.052))[:,None]
    mix(rough, bone, .673+.132*wart+.065*pore)
    mix(color, eye, np.array([.761,.958,.247],dtype='f')*(.924+.139*rays-.692*limbus)[:,None])
    mix(color, eye*pupil, np.array([.028,.051,.026],dtype='f'))
    mix(rough, eye, .153)
    return (1.-eye)*(.083*pore+.151*wart*skin+.245*ridge+.093*vein+.097*swirl)


def drake(x, y, z, color, rough, metal):
    r, g, b = color.T.copy()
    p = abs(x)
    flake = noise(x*23.+z*17., y*21.-z*18.)
    grain = noise(x*128.-y*61., z*115.+y*51.)
    hue = noise((x-z*.741)*10.,y*8.+4.*z)
    dorsal = smooth(.027,.104,b-g)*smooth(.016,.081,b-r)
    belly = smooth(.016,.091,g-b)
    spine = smooth(.654,.826,z)*smooth(.15,.037,p)
    # 등지느러미 뿌리에서 올라오는 어두운 결. 꼬리의 띠는 끝으로 갈수록 좁아진다.
    shaft = noise((z-.73*y+.43*p)*62., 7.*y+3.*z)
    band = np.cos(y*26.+y*y*7.+1.56*hue+.51*flake)
    tail = smooth(.326,.589,y)
    throat = smooth(-.46,-.98,y)*belly
    # 비늘 가장자리에 짙은 망을 넣고 등과 넓적다리의 큰 점은 민트색으로 이어 준다.
    cell = noise(26.*(p-.67*z)+hue*.23, 26.*y+14.*z+.113*flake)
    rim = smooth(.151,.046,abs(cell-.361))
    spot = smooth(.399,.641,cell+.087*grain)*smooth(.471,.174,hue)
    blue = dorsal*smooth(.153,.311,z+.55*p)*smooth(-1.273,-1.034,y)*(1.-spine)
    color *= (1.+.113*flake+.072*grain+blue*(.196*hue-.343*rim)+tail*band*.323)[:,None]
    color += blue[:,None]*np.array([-.082,.022,.092],dtype='f')
    mix(color, spot*blue*.882, np.array([.186,.783,.717],dtype='f'))
    color += throat[:,None]*np.array([.106,.119,.011],dtype='f')
    color *= (1.+spine*(.292*shaft+.089))[:,None]
    crown = smooth(.933,1.109,z+.027*flake)*spine
    mix(color, crown*.846, np.array([.14,.591,.569],dtype='f'))
    mix(rough, dorsal, .294+.09*hue+.068*grain+.141*rim)
    mix(rough, throat, .463+.139*flake)
    mix(rough, spine, .459+.138*shaft)
    # 기존 주황 홍채의 테두리는 두고 색을 살린다.
    eye = smooth(.038,.118,g-b)*smooth(.04,.081,r-g)*smooth(.026,.009,abs(z-.621))
    eye *= smooth(.063,.024,abs(y+1.089))*smooth(.049,.023,abs(p-.098))
    mix(color, eye, np.array([.982,.676,.119],dtype='f'))
    mix(rough, eye, .121)
    return .088*grain+.111*flake+(.224*spot-.273*rim+.166*cell)*blue+.241*shaft*spine


finishes = {fn.__name__: fn for fn in (stag, bison, wolf, hound, jackal, scarab, forge, mastiff,
                                        bandit, ranger, breaker, warden, megalith, oracle, drake, corsair, yeti, prior, widow, reef, crawler)}
finishes.update({fn.__name__: fn for fn in bestiary.finishes})
coats = {name: finishes[config["coat"]] for name, config in models.items() if "coat" in config}
# 별도 무기와 함께 내보낸 기존 몬스터는 지역 목록에 속하지 않는다. 이름을 명시한 경우에만 굽는다.
classic = json.loads((here.parents[2] / "cast/tripo/finishes.json").read_text())


def bake(name, raw, dest):
    obj = body(name)
    settings = models.get(name, {})
    points = surface(obj.data, settings.get("height", obj.dimensions.z))
    j, i = np.where(points[:, :, 2] >= 0.)
    maps = []
    labels = ("BaseColor", "Normal", "ORM")
    for label in labels:
        image = bpy.data.images.load(str(raw / name / (label + ".png")))
        image.colorspace_settings.name = "Non-Color"
        if tuple(image.size) != (SIZE, SIZE):
            raise ValueError(f"Unexpected texture size: {name} {label}")
        maps.append(pixels(image).reshape(SIZE, SIZE, 4))
    color, normal, orm = [m[j, i, :3] for m in maps]
    if len(j) < SIZE * SIZE * .2 or orm[:, 0].std() < .013:
        raise ValueError(f"Missing covered surface or baked AO: {name}")
    rise = np.zeros((SIZE, SIZE), dtype='f')
    paint = finishes[classic[name]] if name in classic else coats[name]
    result = paint(*points[j, i].T, color, orm[:, 1], orm[:, 2])
    mask = stripes = None
    if paint in (bestiary.cyclops,bestiary.flycap):
        detail, mask, stripes = result
    elif settings.get("ember"):
        detail, mask = result
    else:
        detail = result
    rise[j, i] = detail
    # 초기 몬스터는 원본 골격에 맞춰 내보낸 크기가 제각각이다. 표면 거리로 UV 경계를
    # 거르는 단계만 긴 축 2m 이내로 표준화한다. 재질 구분과 털의 위치는 원본 좌표를 쓴다.
    scale = min(1., 2. / max(obj.dimensions)) if paint in bestiary.finishes else 1.
    metric = points if scale == 1. else points * scale
    changed = relief(metric, j, i, rise, normal, np.ones_like(i, dtype=bool))
    fill(points, j, i, maps, (color, normal, orm), mask=mask, stripes=stripes)
    if changed < .06 * len(i):
        raise ValueError(f"Missing detail normals: {name} {changed}/{len(i)}")
    out = dest / name
    out.mkdir(exist_ok=True, parents=True)
    for label, data in zip(labels, maps):
        temp = out / (label + ".tmp.png")
        packed = (label == "ORM" and mask is not None) or (label == "BaseColor" and stripes is not None)
        target = bpy.data.images.new("Coat", width=SIZE, height=SIZE, alpha=packed, is_data=True)
        target.file_format = "PNG"
        if packed:
            target.alpha_mode = "CHANNEL_PACKED"
        target.pixels.foreach_set(data.ravel())
        target.save(filepath=str(temp))
        check = bpy.data.images.load(str(temp))
        check.colorspace_settings.name = "Non-Color"
        if packed:
            check.alpha_mode = "CHANNEL_PACKED"
        channels = 4 if packed else 3
        diff = abs(data[:, :, :channels] - pixels(check).reshape(data.shape)[:, :, :channels])
        if not np.isfinite(diff).all() or diff.max() > .0021 or (label == "ORM" and diff[:, :, 0].max() > .0001):
            raise ValueError(f"Texture round trip failed: {name} {label}")
        temp.replace(out / (label + ".png"))
        bpy.data.images.remove(target)
        bpy.data.images.remove(check)
    print(f"[coat] {name} pixels={len(i)} changedNormals={changed}", flush=True)


if __name__ == "__main__":
    raw, destination, *names = sys.argv[sys.argv.index("--") + 1:]
    if not set(names).issubset(set(coats) | set(classic)) or Path(raw).resolve() == Path(destination).resolve():
        raise ValueError("Expected original and separate output directories, followed by optional character keys")
    for role in names or coats:
        bake(role, Path(raw).resolve(), Path(destination).resolve())
