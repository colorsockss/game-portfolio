"""지역 무기의 여섯 UV 띠에 날, 결합부, 보석, 가죽, 빛과 자루를 굽는다."""
import numpy as np

BLADES = {"MillBandit", "MossRanger", "DrownedCorsair", "JackalGuard", "ZenithWarden"}


def dye(label):
    return np.frombuffer(bytes.fromhex(label), dtype=np.uint8).astype('f')/255.


def smooth(low, high, x):
    t = np.clip((x-low)/(high-low), 0., 1.)
    return t*t*(3.-2.*t)


def mix(old, new, weight):
    return old+(new-old)*weight[..., None]


def paint(key, spec, size=512):
    # gear.equip의 UV 여백에 맞춘다. 가로는 둘레, 세로는 자루 또는 날의 길이다.
    y, x = (np.mgrid[:size, :size].astype('f')+.5)/size
    band = (y*6).astype(int)
    u = (x-.04)/.92
    v = (6.*y-band-.09)/.82
    d = np.abs(v-.5)
    tau = np.float32(np.pi*2.)
    a = tau*u
    grain = np.random.default_rng(8547).normal(0.,1.,u.shape).astype('f')
    pit = .5+.5*np.sin(19.*a+2.1*np.sin(tau*v*4.1))*np.cos(v*38.+3.*np.sin(14.*a))
    chip = smooth(.16,.025,abs(np.sin(23.*a+v*6.+1.8*np.sin(15.*a))))*smooth(.4,.8,pit)
    patina = .56+.37*np.cos(7.*a+4.6*np.sin(v*8.))+.17*pit
    glaze = .64+.24*patina+.18*pit+.046*grain-.33*chip
    metal, bronze, gem = [dye(spec[label]) for label in ("metal","trim","gem")]
    rgb = np.zeros((size,size,3),dtype='f')
    orm = np.zeros_like(rgb)
    relief = np.zeros_like(v)

    def finish(n, color, rough, metallic, height, shade):
        m = band == n
        rgb[m] = color[m]
        orm[m] = np.stack(np.broadcast_arrays(shade,rough,metallic),axis=-1)[m]
        relief[m] = height[m]

    # 단조 망치의 원형 타격면에는 마모된 청회색 모서리와 여덟 이의 낙인을 남긴다.
    if key == "CinderGolem":
        radial = np.hypot(u-.5,v-.5)
        phase = np.arctan2(v-.5,u-.5)
        teeth = .179+.036*smooth(-.13,.23,np.cos(8.*phase))
        circle = smooth(.019,.002,abs(radial-teeth))
        stamp = smooth(.027,.006,abs(abs(v-.5)+1.61*abs(u-.5)-.115))
        carved = np.maximum(circle,stamp)
        rim = smooth(.28,.333,radial)
        lip = smooth(.345,.428,d)
        strong = np.maximum(lip*.58,rim*.46)
        steel = mix(dye('3c485a'),dye('a2a5a4'),strong+.17*pit)
        steel = mix(steel,bronze,carved)
        finish(0,steel*glaze[...,None],.397+.154*pit-.082*strong,.871,
               .32*lip-.61*carved+.085*pit-.39*chip,1.-.28*carved-.18*chip)

    elif key in BLADES:
        # 6각 칼날의 +Y가 날끝이다. 둘레의 1/2은 칼등, 양 옆면은 세공이 들어간다.
        outside = abs(np.sin(.5*a))
        front = smooth(.487,.276,outside)
        back = smooth(.922,.983,outside)
        tip = smooth(.817,.996,v)
        edge = np.maximum.reduce([front,.46*back,.72*tip])
        channel = abs(np.cos(a))
        spine = smooth(.118,.038,abs(channel-.358))*smooth(.91,.76,v)*smooth(.112,.251,v)
        cold = .57+.194*patina+.056*pit
        ground = metal*cold[...,None]*glaze[...,None]
        sharp = mix(.89*metal,dye('ebf1ed'),front*.72)
        steel = mix(ground,sharp,edge)
        inset = abs(np.sin(tau*v*4.))*.32+.092
        if key == 'MillBandit':
            engraving = smooth(.124,.041,abs(channel-.167)) * smooth(.45,.18,v)
        elif key == 'DrownedCorsair':
            # 조수에 잠긴 강철은 물결 골을 따라 녹청이 끼어 있다.
            wave = np.sin(tau*v*3.+.87*np.sin(v*7.))*.205
            engraving = smooth(.12,.032,abs(np.cos(a)-wave))
            steel = mix(steel,dye('306863'),patina*.57*(1.-edge))
        elif key == 'MossRanger':
            engraving = smooth(.098,.028,abs(channel-inset))*smooth(.917,.41,v)
            steel = mix(steel,dye('264a2f'),.74*(1.-edge))
        else:
            # 태양과 별 문장은 동일한 칼 홈에 서로 다른 보석을 끼운다.
            diamond = abs(channel+.47*abs(np.sin(2.*tau*v))-.43)
            engraving = smooth(.146,.036,diamond)*smooth(.96,.8,v)
            if key == 'JackalGuard':
                steel = mix(steel,dye('904412'),(.42+.17*patina)*(1.-front))
            else:
                steel = mix(steel,dye('263379'),.82*(1.-edge))
        rune = gem if key in {'ZenithWarden','JackalGuard'} else bronze
        spine *= 1.-edge
        steel = mix(steel,dye('1c2935'),spine*.73)
        steel = mix(steel,rune,engraving*(1.-edge))
        finish(0,steel*(1.-.46*chip)[...,None],.38+.189*pit-.21*edge,.857,
               .173*edge-.34*spine+.18*engraving+.064*grain-.51*chip,1.-.29*spine-.13*chip)
    elif key == 'VeinBreaker':
        edge = smooth(.248,.417,d)
        flutes = smooth(.217,.053,abs(np.cos(4.*a)))*smooth(.399,.234,d)
        core = mix(dye("374655"),metal,edge)
        finish(0,mix(core,bronze,flutes)*glaze[...,None],.513-.195*edge,.862,
               .091*pit-.48*chip-.19*flutes,.933+.038*edge-.19*chip)
    else:
        border = smooth(.248,.491,d)
        ice = mix(.41*metal,metal,border)
        finish(0,ice*glaze[...,None],.314+.09*pit,.643,
               .14*patina-.16*chip+.09*grain,.81+.18*border)

    # 금속 소켓의 홈 안에는 검은 산화막이 남고 놋쇠 모서리만 드러난다.
    ridge = smooth(.332,.422,d)
    groove = smooth(.031,.008,abs(d-.287))
    knot = np.abs(np.sin(4.*a))
    chevron = smooth(.039,.009,abs(d-.216*knot))
    stud = smooth(.096,.022,np.hypot(.42*np.sin(4.*a), v-.5))
    inlay = np.maximum.reduce([ridge,chevron,stud])
    plate = mix(dye('3b261d'),bronze,.077+.87*inlay)
    plate = mix(plate,dye('edd083'),.69*stud)
    if key == "CinderGolem":
        plate = mix(plate,dye("485060"),(1.-inlay)*.83)
        plate *= (1.-.5*smooth(.04,.018,abs(d-.423)))[:, :, None]
    finish(1,plate*(glaze-.45*groove)[...,None],.451-.16*inlay+.062*pit,.853,
           inlay*.49+.8*stud+.11*patina-.33*groove-.33*chip,.88+.12*inlay-.4*groove)
    facet = .5+.5*np.cos(6.*a-.46*np.sin(v*tau))
    shine = np.cos(18.*v+2.*np.sin(9.*a))
    glass = gem*(.72+.37*facet+.095*shine)[...,None]
    glass = mix(glass,dye('ffebc1'),.32*facet*smooth(.33,.02,d))
    if key == "CinderGolem":
        crown = smooth(.207,.348,d)
        glass = mix(glass,dye("2a1d22"),.88*crown)
    elif key in ("MireOracle","PetalWidow","ThornPrior","GlacierYeti"):
        # 결정 중앙은 어둡고 양옆과 끝에서 백색 내포물이 반사된다.
        shard = .5+.5*np.sin(10.*a+1.54*np.sin(v*tau))
        speck = smooth(1.84,2.31,grain)*smooth(.843,.98,pit)
        seam = smooth(.17,.012,abs(np.cos(7.*a+v*6.+.66*pit)))
        core = .28+.49*smooth(.062,.502,d)+.26*shard+.081*pit
        glass = gem*core[...,None]
        glass = mix(glass,dye('d9fbff'),.13*seam+.48*speck+.21*facet*shard)
        if key == "GlacierYeti":
            glass = mix(glass,dye('25446b'),smooth(.42,.12,v)*.87)
            glass = mix(glass,dye('e8ffff'),smooth(.69,.95,v)*.81)
        if key == "PetalWidow":
            ribbon = smooth(.142,.059,abs(np.sin(3.*a+tau*v)))
            glass = mix(glass,bronze,ribbon*smooth(.62,.21,v))
    finish(2,glass,.193+.083*pit,.21,.31*facet+.1*shine,.83+.16*facet)

    seam = abs(np.sin(np.pi*(v*8.+u)))
    spiral = smooth(.39,.032,seam)
    crease = smooth(.68,.93,seam)
    stitch = smooth(.58,.092,np.abs(np.sin(18.*a)))*smooth(.177,.022,abs(seam-.59))
    hide = mix(dye('331c17'),dye('8d5033'),.445+.26*crease-.5*spiral+.1*grain)
    hide = mix(hide,dye('dbaf71'),stitch*.62)
    finish(3,hide,.684+.082*pit-.091*crease,.022,.16*crease-.57*spiral+.18*stitch+.11*grain,.99-.53*spiral)
    finish(4,mix(metal,dye('e0faff'),facet),.233+.075*pit,.79,.14*facet+.05*shine,1.-.12*pit)
    wood = .5+.5*np.sin(52.*a+.87*np.sin(8.2*v)+.79*patina)
    vein = smooth(.132,.045,abs(np.sin(a*4.+np.sin(8.*v))))
    shaft = mix(dye('382021'),dye('804330'),wood*.55+.16*pit)
    shaft = mix(shaft,bronze,.85*vein)
    if key in ("MireOracle","PetalWidow","ThornPrior","GlacierYeti"):
        # 같은 나무 자루라도 늪의 덩굴과 흑단, 얼음 매듭은 서로 다른 표면이다.
        wood_tone, seam_tone = {
            "MireOracle": ("183327","a0b556"),
            "PetalWidow": ("482039","efac84"),
            "ThornPrior": ("241914","b36649"),
            "GlacierYeti": ("19314a","a4e1ff"),
        }[key]
        branch = smooth(.21,.067,abs(np.sin(3.*a+9.6*v+.72*pit)))
        vein = np.maximum(vein*.41,branch)
        shaft = dye(wood_tone)*(1.+.41*wood+.125*grain)[...,None]
        shaft = mix(shaft,dye(seam_tone),vein)
        if key == "MireOracle":
            shaft = mix(shaft,dye('556e32'),smooth(.174,.005,abs(np.cos(8.*a+12.*v)))*.69)
        if key == "GlacierYeti":
            shaft = mix(shaft,gem,smooth(.697,.84,v)*.51)
    finish(5,shaft*glaze[...,None],.57-.27*vein,.14+.61*vein,.13*wood-.22*vein+.03*grain,.9+.1*wood)
    # 띠 사이의 패딩에는 이웃 재질의 높이 차가 들어가도 실제 UV에는 닿지 않는다.
    dy, dx = np.gradient(relief)
    normal = np.stack([-dx*1.6,-dy*.82,np.ones_like(dx)],axis=-1)
    # 2배로 그린 뒤 게임 거리에서 실제 쓰이는 256에 맞춘다. 반사 방향은 평균을 다시 정규화한다.
    def average(data):
        return data.reshape(size//2,2,size//2,2,3).mean(axis=(1,3))

    normal = average(normal)
    normal /= np.linalg.norm(normal,axis=-1,keepdims=True)
    color = np.sqrt(average(rgb.clip(0.,1.)**2))
    return color, .5+.5*normal, average(orm)


if __name__ == "__main__":
    import json
    from pathlib import Path
    import sys

    sys.dont_write_bytecode = True
    here = Path(__file__).resolve().parent
    sys.path.insert(0, str(here.parents[2]/"cast/tripo"))
    import gear

    specs = json.loads((here/"weapons.json").read_text())
    root, *requested = sys.argv[sys.argv.index("--")+1:]
    for role in requested or specs:
        target = Path(root)/role
        target.mkdir(exist_ok=True, parents=True)
        spec = specs[role]
        gear.pigment(target, spec["name"], layers=paint(role, spec))

