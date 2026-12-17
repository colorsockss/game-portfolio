"""블렌더에서 구역별 지피식물, 조각, 불티를 한 메시로 묶는다. 가벼운 장식이라 충돌은 만들지 않는다."""
from math import cos, sin, tau, hypot
from pathlib import Path
import random
import sys
import bpy
import numpy as np

root = Path(__file__).resolve().parent
sys.dont_write_bytecode = True
sys.path.insert(0, str(root))
from layout import zones, ground

out = Path(sys.argv[sys.argv.index('--')+1])
out.mkdir(exist_ok=True, parents=True)
rand = random.uniform
pick = random.choice


def tint(s, k=1.):
    return tuple(min(1., (v/255)**2.2*k) for v in bytes.fromhex(s))+(1.,)


def face(points, col, motion=0., phase=0., base=1.):
    idx = len(verts)
    verts.extend((z, -x, y) for x,z,y in points)
    faces.append(tuple(range(idx, idx+len(points))))
    for j in range(len(points)):
        colors.append(tint(col, base if j < 2 else 1.))
        attrs.append((0 if motion==1 and j<2 else motion, phase))


def stone(x,z,h,w,color,base=-.025,mode=0,phase=0):
    # 사면마다 경사를 다르게 두어 경계를 불규칙하게 만든다.
    a = rand(0,tau)
    slope = rand(.5,1.2)
    ring = [(x+w*cos(a+t*tau/5), z+w*slope*sin(a+t*tau/5), base) for t in range(5)]
    top = [(x+(px-x)*rand(.42,.78), z+(pz-z)*rand(.42,.78), base+h*rand(.75,1.12)) for px,pz,_ in ring]
    for j in range(5):
        face([ring[j-1],ring[j],top[j],top[j-1]],color,mode,phase,.42)
    face(top,color,mode,phase)


def grass(x,z,h,palette,n=10):
    for _ in range(n):
        a = rand(0,tau)
        r = h*rand(.14,.7)
        px,pz = x+r*cos(a),z+r*sin(a)
        lean = rand(.27,.89)*h
        dx,dz = lean*cos(a),lean*sin(a)
        width = rand(.025,.083)*h
        wx,wz = width*sin(a),-width*cos(a)
        y = h*rand(.44,1.15)
        face([(px-wx,pz-wz,-.03),(px+wx,pz+wz,-.03),
              (px+dx*.45+wx,pz+dz*.45+wz,y*.64),(px+dx,pz+dz,y),
              (px+dx*.45-wx*.5,pz+dz*.45-wz*.5,y*.62)],pick(palette),1,0,.23)


def bloom(x,z,h,w,col):
    for i in range(5):
        a=tau*i/5
        p=(x+cos(a)*w,z+sin(a)*w,h+w*rand(-.25,.63))
        q=(x+cos(a+1.23)*w,z+sin(a+1.23)*w,p[2])
        # 꽃잎을 오목하게 접어 머리 위에서 볼 때도 중심과 가장자리가 구별되게 한다.
        tip=(x+cos(a+.615)*w*1.27,z+sin(a+.615)*w*1.27,p[2]+w*.32)
        face([(x,z,h-w*.15),p,tip,q],col,.9,0,.64)


def fleck(x,z,h,w,c,mode):
    a=rand(0,tau)
    d=w*rand(.28,.85)
    face([(x-w,z,h),(x,z+d,h+d),(x+w,z,h),(x,z-d,h-d)],c,mode,a)


def block(x,z,a,w,d,h,col):
    box=[(x+u*cos(a)-v*sin(a),z+v*cos(a)+u*sin(a),-.015) for u,v in [(-w,-d),(w,-d),(w,d),(-w,d)]]
    cap=[(x+(i-x)*.95,z+(j-z)*.95,h) for i,j,_ in box]
    for j in range(4):
        face([box[j-1],box[j],cap[j],cap[j-1]],col,0,0,.5)
    face(cap,col)


def paths(x,z):
    u,v=(x-z)*.7071,(x+z)*.7071
    return u,v,min(abs(u-.6*v+2.5+1.3*sin(v*.46)),abs(u+.8*v-1.2+1.6*cos(v*.32)))


def patch(i,x,z):
    u,v,d=paths(x,z)
    if i==1 and d<1.6 or i==2 and abs(u-2*sin(v*.23))<1.9:
        return
    if i==4 and u+1.55+1.65*sin(v*.37)>-.3:
        return
    if i==6 and abs(u-1.84*sin(v*.42))<2.8:
        return
    if i==5 and min(abs(u),abs(v))<3.4:
        return
    if i in (1,2,5,6):
        palette={1:['65832b','9bab36','ced953','7fb33e'],2:['145037','156044','4c9956','7bba4a'],
                 5:['315244','49724a','831f51'],6:['422148','93266a','9258b0','634099']}[i]
        flower=pick({1:['ff6c30','fffbd8','fff68b'],2:['74eeca','63bbff'],5:['f95187','ffbcca','fff4ed'],6:['ff78dd','b578ff']}[i])
        for j in range(6):
            px,pz=x+rand(-.57,.57),z+rand(-.57,.57)
            h=rand(.2,.48)*(1.34 if i in (2,6) else 1.)
            grass(px,pz,h,palette,8 if i==5 else 10)
            if i==5 or rand(0,1)<.6:
                for _ in range(4 if i==5 else 2):
                    bloom(px+rand(-.15,.15),pz+rand(-.15,.15),h*rand(.67,1.21),rand(.045,.13),flower)
    else:
        palette={3:['9c4822','643e2e','c96228','e68f45'],4:['f3dec2','ecd4b3','947761'],7:['dfedff','cde5ff','b0c9e4'],
                 8:['fac35b','ca8948','f1b561'],9:['241d1c','3a302b','453932'],10:['627196','87734d']}[i]
        if i==3 and abs(x-2)<1.7 or i==9 and abs(abs(u)-6)<1.2:
            return
        for n in range(10):
            w=.03+.23*random.random()**3
            stone(x+rand(-.6,.6),z+rand(-.6,.6),w*rand(.35,.94),w,pick(palette))
        if i==7:
            stone(x,z,.28,.69,'e1efff')
            for _ in range(3):
                stone(x+rand(-.3,.3),z+rand(-.3,.3),rand(.25,.85),rand(.08,.15),'8bcaf9')
        if i in (4,8):
            grass(x,z,.39,['d4a360','c19241','97924a'],16)


def decorate(i):
    random.seed(550+i)
    cx,cz=zones[i]
    for _ in range(440 if i in (1,2,5,6) else 240):
        extent=15 if random.random()<.54 else 27
        x,z=rand(-extent,extent),rand(-extent,extent)
        u,v,_=paths(x,z)
        if hypot(x,z)<3.8 or i in (7,8,9,10) and abs(u)<6.8:
            continue
        if i==10 and hypot(x,z)<12:
            continue
        patch(i,x,z)
    for row in (ground.parents[1]/'shared/data/files/Map.tsv').read_text().splitlines():
        if not row.startswith('object'):
            continue
        k,x,z,yaw=map(int,row.split()[1:])
        x-=cx
        z-=cz
        if max(abs(x),abs(z))>30:
            continue
        if k in (44,45):
            x+=.5
            z+=.5
            if k==44:
                for _ in range(12):
                    fleck(x+rand(-.19,.19),z+rand(-.19,.19),rand(.77,1.06),rand(.05,.16),'ff8112',5)
            for _ in range(8):
                fleck(x+rand(-.5,.5),z+rand(-.5,.5),rand(.65,2.4),rand(.014,.052),'ccff29' if k==45 else 'ffbb40',4)
        if k==46:
            stone(x+1,z+1,.22,.14,'6cceff',6.45,6)
    if i==3:
        for j in range(155):
            side = pick([-1,1])
            x,z = 2+side*rand(.77,1.38),rand(-27,27)
            for _ in range(4):
                stone(x+rand(-.18,.18),z+rand(-.25,.25),rand(.04,.15),rand(.05,.14),pick(['603622','a55722','57271a','d58b37']))
    if i==9:
        for n in range(-24,25):
            for off in [-6.94,-5.06,5.06,6.94]:
                x,z=(n+off)*.7071,(n-off)*.7071
                block(x,z,tau/8,.48,.15,.16,'3e3330')
                stone(x,z,.08,.043,'bd8252',.158)
    if i==7:
        for side in [-1,1]:
            for n in range(-21,22):
                u=side*(5.5+.58*sin(n*.48))
                x,z=(n+u)*.7071,(n-u)*.7071
                if rand(0,1)<.64:
                    block(x,z,tau/8+rand(-.32,.32),.45,.24,rand(.05,.14),'aac8e5')
                for _ in range(5):
                    stone(x+rand(-.56,.56),z+rand(-.56,.56),rand(.09,.28),rand(.18,.52),'e5efff')
    if i==8:
        for j in range(64):
            a=tau*j/64
            if j%4==0:
                block(10*cos(a),10*sin(a),a,.38,.52,.075,'295597')
                stone(10*cos(a),10*sin(a),.20,.28,'ffc139')
            elif j%4==2:
                for radius in (9.65,10.35):
                    block(radius*cos(a),radius*sin(a),a,.06,.64,.014,'bc8b32')
    if i==10:
        for j in range(48):
            a=tau*j/48
            stone(7.8*cos(a),7.8*sin(a),.056,.075,'fff3ab',.025,6,a)
    tone=['ffea95','fdf48e','ffb956','fff4ce','ff99c3','c6ff45','f9ffff','ffe282','ff7523','9abaff'][i-1]
    for _ in range(260 if i in (5,7,9) else 124):
        x,z=rand(-18,18),rand(-18,18)
        if i==9 and abs(abs((x-z)*.707)-6)>2.8:
            continue
        mode=3 if i in (1,5,7,8) else 4 if i in (3,9) else 2
        fleck(x,z,rand(.2,4.8),rand(.023,.088 if i==5 else .054),tone,mode)


for i in range(1,11):
    verts,faces,colors,attrs=[],[],[],[]
    decorate(i)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    name=f'SM_Detail{i:02}'
    mesh=bpy.data.meshes.new(name)
    mesh.from_pydata(verts,[],faces)
    mesh.update()
    color=mesh.color_attributes.new(name='Pigment',type='BYTE_COLOR',domain='POINT')
    color.data.foreach_set('color',np.asarray(colors,dtype='f').ravel())
    uv=mesh.uv_layers.new(name='Wind')
    uv.data.foreach_set('uv',np.asarray(attrs,dtype='f').ravel())
    obj=bpy.data.objects.new(name,mesh)
    bpy.context.collection.objects.link(obj)
    bpy.context.view_layer.objects.active=obj
    obj.select_set(True)
    bpy.ops.export_scene.fbx(filepath=str(out/(name+'.fbx')),use_selection=True,object_types={'MESH'},
                             apply_scale_options='FBX_SCALE_NONE',mesh_smooth_type='FACE',colors_type='LINEAR',bake_anim=False)
    print(name,len(mesh.loop_triangles),flush=True)
