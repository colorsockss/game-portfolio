"""공용 부조를 먼저 조각한다. 각 격자점에는 색소와 거칠기, 금속성, 발광 세기를 기록한다."""
import math
import struct
import zlib
from pathlib import Path

import bpy
import numpy as np

ROOT = Path(__file__).resolve().parent
SIZE = 241
TILE = 256
ATLAS = 8 * TILE
NAMES = """
limestone basalt marble masonry ashlar paving brick plaster
walnut oak cedar boards door lattice endgrain birch
iron bronze gold silver slate tile copper verdigris
wine linen canvas pennant leather hay sack rope
granite gneiss shale moss ore rust coal ice
oakleaf beech pine goldleaf bush fern ivy thorns
grass rush wheat poppy daisy lavender herb foxglove
light fire water glass heraldry frieze sky night
""".split()
Y, X = np.mgrid[0:1:complex(SIZE), 0:1:complex(SIZE)].astype('f')
TAU = math.tau
sin, cos, clip = np.sin, np.cos, np.clip


def noise(rng, width, height=None):
    height = height or width
    knots = rng.normal(size=(height + 1, width + 1)).astype('f')
    def indices(n, grid):
        f = grid * n
        a = np.minimum(f.astype(int), n - 1)
        t = f - a
        return a, t * t * (3 - 2 * t)
    i, u = indices(width, X)
    j, v = indices(height, Y)
    return ((1-u)*knots[j,i]+u*knots[j,i+1])*(1-v)+((1-u)*knots[j+1,i]+u*knots[j+1,i+1])*v


def color(code):
    return np.array(list(bytes.fromhex(code)), dtype='f') / 255


def foliage(k, rng, fine):
    # 여러 잎과 꽃을 굽은 줄기에 얹는다. 겹친 자리에는 가장 높은 표면만 남긴다.
    h = np.zeros_like(X)
    rgb = np.zeros((*X.shape,3),'f')
    def leaf(x,y,angle,length,width,tone,z,blade=False):
        reach = length + width
        sl = np.s_[max(0,int((y-reach)*240)):max(0,int((y+reach)*240)+2), max(0,int((x-reach)*240)):max(0,int((x+reach)*240)+2)]
        a,b = X[sl]-x,Y[sl]-y
        u = (a*cos(angle)+b*sin(angle))/length
        v = (b*cos(angle)-a*sin(angle))/width
        v += (.24 if blade else .09)*sin(u*5)
        shape = np.maximum(sin(clip(u,0,1)*math.pi),0)**(.71 if blade else .62)
        if not blade:
            shape *= 1+.089*sin(26*u)+.071*cos(39*u)
        vein = np.exp(-abs(v)*16)+.24*cos((u-abs(v)*.137)*48)
        d = z + .9*shape - .62*abs(v)+.19*vein
        mask=(u>=0)&(u<=1)&(abs(v)<shape)&(d>h[sl])
        h[sl][mask] = d[mask]
        rgb[sl][mask] = color(tone) * (clip(.70+.34*u+.16*v+.19*vein+fine[sl]*.09,.4,1.4)[mask,None])
    tones = [
        ['54602c','7f893c','a4a046'],['617049','8eab5a','b0b965'],['203b32','39604a','5a8058'],
        ['ae5422','d39335','d6ab44'],['304c2b','597a38','719542'],['407542','739d58','96a336'],
        ['264532','517144','7c9747'],['573c2a','8c6940','70572f'],
    ]
    if k<48:
        palette=tones[k-40]
        pine=k==42
        leaf(.5,-.04,math.pi/2,.99,.016,'674327',1,True)
        for side in (-1,1):
            for j in range(6):
                x,y=.50,.061+j*.135+rng.uniform(-.03,.03)
                angle=.41+j*.068+rng.uniform(-.16,.15)
                if side<0:angle=math.pi-angle
                length=(.45-.030*j)*rng.uniform(.86,1.04)
                leaf(x,y,angle,length,.009,'77613b',1.25,True)
                for n in range(22 if pine else 10):
                    t=.15+.83*rng.random()
                    tilt=angle+(-1 if n%2 else 1)*rng.uniform(.25,1.38)
                    scale=rng.uniform(.062,.16) * (1-.045*j)
                    leaf(x+t*length*cos(angle),y+t*length*sin(angle),tilt,scale,
                         scale*(.065 if pine else .17 if k in (45,47) else .34),rng.choice(palette),1.6+rng.random()*1.8,True if pine else False)
        leaf(.5,.77,1.56,.225,.034,palette[-1],2)
    else:
        for i in range(23 if k<51 else 10):
            x=.5+rng.uniform(-.19,.19)
            angle=1.57+(x-.5)*2.95+rng.uniform(-.29,.29)
            angle=math.pi-angle
            length=rng.uniform(.45,.98)
            if k>=51: length*=.71
            leaf(x,-.055,angle,length,rng.uniform(.016,.049),rng.choice(['616d2f','a9a45d','7f903f','405c31'] if k!=50 else ['b28b35','d8b04e','99843f']),1+rng.random(),True)
        if k>=50:
            flower=['e3ba57','d24529','fff4ca','bd90e1','bddb72','ec88af'][k-50]
            for j in range(5):
                a=1.57+(j-2)*.18
                length=rng.uniform(.62,.86)
                leaf(.5,-.036,a,length+.019,.012,'849240',1.4,True)
                x,y=.5+length*cos(a),length*sin(a)-.035
                if k in (50,53,55):
                    for i in range(12):
                        leaf(x,y+.012*i,a+(-.65 if i%2 else .65),.067,.018,flower,2+i*.13)
                else:
                    for i in range(8):
                        leaf(x,y,i*TAU/8,.075,.031,flower,2.1)
                    leaf(x,y-.025,1.57,.05,.026,'ffb82e',4)
    return h, rgb, h>0


def sculpt(k):
    rng=np.random.default_rng(2710+k)
    a,b,c,d=(noise(rng,i) for i in (4,14,53,160))
    shade=1+.084*a+.061*b+.065*c+.05*d
    height=.52*a+.36*b+.25*c+.135*d
    rough,metal,glow,alpha=.78,0.,0.,1.
    x,y=X-.5,Y-.5
    edge=np.minimum(.5-abs(x),.5-abs(y))
    bevel=clip(edge*42,0,1)
    h=height.copy()
    rgb=None
    if k<8 or 32<=k<40:
        tone=['968d7e','52535e','acafa7','837969','77736d','676462','964c39','beac8a',
              '776e65','5e605e','585559','6a7042','76717a','ae622f','413c3e','6796a1'][k if k<8 else k-24]
        vein=abs(sin(13*x+5*y+a*.88+b*.16+c*.051))
        cuts=clip((.08-vein)*16,0,1)*clip(b+.45,0,1)
        h+=.29*c+.17*d-1.62*cuts
        shade+=.032*c+.049*d-.34*cuts
        if k==2 or k>=32:
            strata=sin(Y*57+X*11+2*a+.39*b+.09*c)
            split=clip((strata-.67)*4,0,1)*clip(b+.25,0,1)
            h+=.67*np.floor(a+b*.31)+.36*abs(b)-split*1.52
            shade+=.031*strata-.27*split+.073*a
            shade+=.073*abs(b)-.22*clip((.05-vein)*26,0,1)
            if k==2: rough=.47
        if k in (3,4,5,6):
            rows=[7,5,3,11][k-3]
            sy=Y*rows+.033*b+.012*c
            sx=X*(round(rows*.62) if k!=5 else 3)+np.floor(sy)*.5+.03*a+.015*c
            j=np.minimum(.5-abs((sy%1)-.5),.5-abs((sx%1)-.5))
            # 깨진 모서리와 줄눈 주변에 낮은 모따기를 남긴다.
            worn=clip(d*.25+c*.29,0,1)*clip(.12-j,0,1)*.39
            gap=clip((.074+worn-j)*19,0,1)
            shade+=.13*clip(1-abs(j-.093)*25,0,1)
            idc=sin(13*np.floor(sy)+7*np.floor(sx))
            shade+=idc*.113-gap*.46
            h+=.78*idc-2.7*gap
            rough=.72+.22*gap+.054*idc
        if k in (32,33,34,35):
            moss=clip(a*.63+.31*b+.13*d+(.26 if k==35 else -.55),0,1)
            rgb=color(tone)*(1-moss[...,None])+color('424d2b')*moss[...,None]
        if k in (36,37,39):
            metal=.57
            rough=.33
    elif k<16:
        tone=['55301c','915931','633e2a','825332','65351c','e9a854','ab7950','c6ba99'][k-8]
        grain=noise(rng,87,4)
        knot=np.hypot(4*(X-.38),1.56*(Y-.6))
        winding=X+.012*a+.006*b+.002*c+.066*np.exp(-knot*3)*sin(knot*8)
        radius=np.hypot((x+.15)*1.7,y+.08)
        if k==14:winding=radius
        if k==15:winding=Y+.013*b
        grooves=sin(165*winding+grain*1.36)
        shade+=.077*grooves+.082*grain
        if k in (8,10,15):
            bark=clip((.085-abs((winding*15)%1-.5))*12,0,1)*clip(.61+b*.5,0,1)
            h-=bark*1.31
            shade-=.27*bark
        h+=.52*grooves+.41*grain
        if k in (11,12):
            seam=clip((.05-abs((X*7+.004*c+.5)%1-.5))*25,0,1)
            h-=seam*3.6
            shade-=seam*.49
        if k==12:
            iron=((abs(abs(y)-.32)<.03)|(abs(abs(y)-.37)<.009)) & (abs(x)>.13)
            h+=iron*3
            metal=iron*.73
            rgb=np.where(iron[...,None],color('594b3f'),color(tone))
        if k==13:
            grid=(abs(((X+Y)*5)%1-.5)<.075)|(abs(((X-Y)*5)%1-.5)<.075)|(edge<.052)
            rgb=np.where(grid[...,None],color('382b26'),color('ffb14e'))
            glow=(~grid)*clip(.40+.16*a+.12*sin(Y*8),.14,.71)
            rough=np.where(grid,.51,.23)
            h+=grid*3.8
        if k==15:
            shade-=.57*clip(noise(rng,5,68)-1.13,0,1)
    elif k<24:
        tone=['494441','af7836','dbab52','a9b0b8','334458','9e4b38','966037','36726c'][k-16]
        rough,metal=.38,.79
        if k>=20:
            sx,sy=X*10,Y*10
            u=(sx+.5*np.floor(sy))%1
            if k in (20,21):
                sy+=.114*(1-4*(u-.5)**2)
            flap=sy%1
            sep=clip((.05-np.minimum(u,1-u))*23,0,1)
            seam=clip((.081-flap)*15,0,1)
            h+=3.3*(1-flap)-2.6*sep-1.6*seam
            shade+=.11*sin(np.floor(sy)*11+np.floor(sx+.5*np.floor(sy))*23)-.27*sep-.45*seam+.14*cos(6*u)
            # 유약의 마모와 가장자리의 색 변화.
            lip=clip(1.-abs(flap-.112)*13,0,1)
            aged=clip(a*.32+b*.18+.26*d-.13,0,1)
            shade+=.16*lip-.23*aged+.067*b
            if k in (20,21):rough,metal=.54+.25*aged+.09*sep,0.
            if k==23:rough,metal=.65,.44
        else:
            h*=.48
            studs=clip((.052-np.hypot(abs(x)-.414,abs(y)-.414))*39,0,1)
            h+=studs*3
            patina=clip(.54*a+.29*c-.22,0,1)
            rough=.27+.34*patina
            shade+=studs*.28-.24*patina+.14*clip(1-edge*20,0,1)
    elif k<32:
        tone=['84212a','d4b681','245651','962734','532c21','ad8034','ac8860','b28146'][k-24]
        if k in (29,31):
            grain=noise(rng,120,6)
            h+=grain*.8
            shade+=grain*.16+.16*sin(237*X+13*Y)
        elif k==28:
            h+=c*.7
        else:
            h+=1.36*cos(28*X+1.3*a)+.17*cos(Y*410)
            shade+=.09*cos(X*28+1.3*a)+.05*cos(469*X)+.05*sin(Y*410)
        if k in (24,25,26):
            hem=abs(y)>.446
            thread=.038*sin(X*680)+.046*sin(Y*662)
            shade+=thread
            h+=hem*.8+thread
            if k!=25:rgb=np.where(hem[...,None],color('bc924d'),color(tone))
        if k==27:
            star=((abs(x)+.19*abs(y)<.056)&(abs(y)<.32))|((abs(y)+.22*abs(x)<.054)&(abs(x)<.24))
            gold=star|(abs(abs(x)+abs(y)*.75-.227)<.011)|(abs(edge-.044)<.017)|(edge<.014)
            rgb=np.where(gold[...,None],color('edbd58'),color(tone))
            h+=gold*1.5
            metal=gold*.37
    elif k<56:
        h,rgb,alpha=foliage(k,rng,d)
        shade=.99+.065*d+.104*a+.085*b
        rough=.66
    else:
        tone=['ffba51','ff7a20','346163','4e7b90','b88644','b9aa89','8294a0','324152'][k-56]
        if k in (56,57):
            glow=.94
        if k in (58,59):
            rough,metal=.2,.35
        if k in (60,61):
            ornament=(abs(y)<.31+.057*sin(TAU*X*5))&(abs(sin(TAU*X*5)+cos(TAU*Y*2))<.34)
            h+=ornament*3.+2.6*(abs(y)>.405)
            shade+=ornament*.29-.12
            if k==60: metal,rough=.59,.4
        if k>=62:
            glow=.55
            shade=1.3-.62*Y
            h[:]=0
            blend=clip(Y*2.13-.47,0,1)**.86
            rgb=color('d8ae82')+(color('436390')-color('d8ae82'))*blend[...,None]
            shade=1+.036*sin(81*Y+1.4*cos(2*TAU*X))
    if rgb is None:rgb=color(tone)
    if not 40<=k<56 and k<62:
        h+=2.25*(bevel-1.)
        shade*=.76+.24*bevel
    if k in (0,1,2,7):shade=.64+.36*shade
    # 줄눈과 큰 요철은 유지하되 표면 잔결의 경사는 재질별로 제한한다.
    if not 40<=k<56:
        h*=.26 if k in (0,1,2,7,58,59) else .54 if k in (32,33,34,35) else .49
    else:
        h*=.38
    attrs=np.ones((*X.shape,8),'f')
    attrs[:,:,:3]=rgb*shade[...,None]
    attrs[:,:,3]=alpha
    attrs[:,:,4]=rough+.048*b+.048*c+.039*d
    attrs[:,:,5]=metal
    attrs[:,:,6]=glow
    return h.astype('f'),clip(attrs,0,1)


def mesh_grid(name, verts, faces):
    data=bpy.data.meshes.new(name)
    data.vertices.add(len(verts))
    data.vertices.foreach_set('co',np.asarray(verts,dtype='f').ravel())
    data.loops.add(faces.size)
    data.loops.foreach_set('vertex_index',np.asarray(faces,dtype='i').ravel())
    data.polygons.add(len(faces))
    data.polygons.foreach_set('loop_start',np.arange(0,faces.size,4,dtype='i'))
    data.update()
    obj=bpy.data.objects.new(name,data)
    bpy.context.collection.objects.link(obj)
    return obj


def masters():
    """높이장과 정점 재질을 가진 실제 고밀도 메시. 색, 속성은 각각 두 정점 레이어에 둔다."""
    ids=np.arange(X.size,dtype='i').reshape(X.shape)[:-1,:-1].ravel()
    quads=ids[:,None]+np.array([0,1,SIZE+1,SIZE],dtype='i')
    for k,name in enumerate(NAMES):
        height,attrs=sculpt(k)
        coords=np.dstack((X,Y,height/240)).reshape(-1,3)
        obj=mesh_grid(name,coords,quads)
        obj.location=(k%8*1.08,k//8*1.08,0)
        for i,key in enumerate(['Pigment','PBR']):
            layer=obj.data.color_attributes.new(name=key,type='FLOAT_COLOR',domain='POINT')
            layer.data.foreach_set('color',attrs[:,:,i*4:i*4+4].copy().ravel())
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'Reliefs.blend'),compress=True)


def png(path,array):
    """수치 베이크 결과를 PNG로 쓴다. 첫 행이 UV의 아래쪽이다."""
    def block(tag,data):
        return struct.pack('>I',len(data))+tag+data+struct.pack('>I',zlib.crc32(tag+data))
    size=len(array)
    hdr=struct.pack('>2I5B',size,size,8,6 if array.shape[-1]==4 else 2,0,0,0)
    body=b''.join(b'\0'+r.tobytes() for r in array[::-1])
    path.write_bytes(b'\x89PNG\r\n\x1a\n'+block(b'IHDR',hdr)+block(b'IDAT',zlib.compress(body,6))+block(b'IEND',b''))


def bake(out):
    """규칙 격자의 직교 투영. 대응점의 실제 접선으로 노멀, 주변 3개 반경의 가림으로 AO를 굽는다."""
    out.mkdir(parents=True,exist_ok=True)
    pages=[np.zeros((ATLAS,ATLAS,d),'uint8') for d in (4,3,4)]
    for k,name in enumerate(NAMES):
        mesh=bpy.data.objects[name].data
        def read(seq,key,n):
            a=np.empty((SIZE,SIZE,n),'f')
            seq.foreach_get(key,a.ravel())
            return a
        xyz=read(mesh.vertices,'co',3)
        rgb=read(mesh.color_attributes['Pigment'].data,'color',4)
        props=read(mesh.color_attributes['PBR'].data,'color',4)
        bitangent,tangent=np.gradient(xyz,axis=(0,1))
        normal=np.cross(tangent,bitangent)
        normal/=np.maximum(1e-12,np.linalg.norm(normal,axis=2,keepdims=True))
        height=xyz[:,:,2]*240
        ao=np.zeros_like(height)
        for radius in [2,6,13]:
            for axis in (0,1):
                for sign in (-1,1):
                    ao+=clip((np.roll(height,sign*radius,axis)-height)/radius,0,1)
        occ=clip(1.-ao*.137,.31,1.)
        rgb[:,:,:3]*=.65+.35*occ[...,None]
        packed=np.dstack((occ,props[:,:,:3]))
        # 투명 영역에 인접 색을 밀어 넣어 밉에서 가장자리가 검어지지 않게 한다.
        if 40<=k<56:
            valid=rgb[:,:,3]>.5
            for _ in range(5):
                for axis in (0,1):
                    for sign in (-1,1):
                        copy=np.roll(valid,sign,axis)&~valid
                        rgb[copy,:3]=np.roll(rgb,sign,axis)[copy,:3]
                        valid|=copy
        for page,pixels in zip(pages,(rgb,normal*.5+.5,packed)):
            i,j=k//8*TILE,k%8*TILE
            page[i:i+TILE,j:j+TILE]=np.pad((clip(pixels,0,1)*255+.5).astype('uint8'),((7,8),(7,8),(0,0)),mode='edge')
    for page,name in zip(pages,('BaseColor','Normal','ORME')):
        png(out/f'T_Frontier_{name}.png',page)


if __name__=='__main__':
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.preferences.filepaths.save_version=0
    masters()
