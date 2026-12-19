"""고밀도 조형을 먼저 만들고 부위별 고리와 윤곽을 따라 게임 메시를 추출한다."""
from math import tau
import numpy as np
from mathutils.bvhtree import BVHTree
from mathutils import Vector

# 색상은 sRGB다. 조형에 사용하는 좌표는 앞이 -Y, 위가 Z다.
pigments = dict(zip(
    "ink boot hide skin beard linen wine teal navy plum rust iron steel brass gold gem moss jade bone amber stone dark ash snow ginger clay cap slime smoke fog feather black hair silver garnet".split(),
    "181925 39241c 734228 b9876d 603b27 d6c6a9 6d1927 224644 1d263d 492958 873d22 384355 8897aa 94602b dfa95b 25e3ff 626034 737845 c6b394 fdb934 5c6163 372b24 696f76 d6c9b4 b76732 986a4c 91281e 69732d 172f39 579899 664534 111114 201d20 c8c0b2 952527".split()))
metal={"iron","steel","brass","gold"}
cloth={"wine","teal","navy","plum","rust","linen","smoke","fog"}
fur={"hair","beard","silver","dark","ash","snow","ginger","feather"}
def unit(a):
    return np.clip(a,0,1)

def norm(a):
    return a/np.maximum(np.linalg.norm(a,axis=-1,keepdims=True),1e-12)

def frame(g):
    tangent=norm(np.roll(g,-1,1)-np.roll(g,1,1))
    normal=norm(np.cross(tangent,np.gradient(g,axis=0)))
    return tangent,norm(np.cross(normal,tangent)),normal

def sheets(folder):
    import bpy
    pages={}
    for file in folder.glob("*.png"):
        image=bpy.data.images.load(str(file),check_existing=False)
        image.colorspace_settings.name="Non-Color"
        w,h=image.size
        pixels=np.empty(w*h*4,np.float32)
        image.pixels.foreach_get(pixels)
        pages[file.stem]=pixels.reshape(h,w,4)[::-1,:,:3].copy()
        bpy.data.images.remove(image)
    return pages

def read(page,x,y):
    x=np.clip(x,0,page.shape[1]-1.01)
    y=np.clip(y,0,page.shape[0]-1.01)
    i,j=y.astype(int),x.astype(int)
    a,b=(x-j)[...,None],(y-i)[...,None]
    return (page[i,j]*(1-a)+page[i,j+1]*a)*(1-b)+(page[i+1,j]*(1-a)+page[i+1,j+1]*a)*b

def project(pages,region,u,v):
    # 부위마다 정면과 등판의 중심선, 외곽과 높이가 다르다. 사선에서는 두 시점의 색을 섞는다.
    page,front,back=region
    def view(box,s):
        a,b,x,y,w,z=box
        return read(pages[page],(a+(b-a)*v)+s*np.sin(u)*(w+(z-w)*v),x+(y-x)*v)
    blend=unit(.5+2.3*np.cos(u))[...,None]
    return view(front,1)*blend+view(back,-1)*(1-blend)

def sculpt(part,pages,index):
    # 독립된 해상도의 연속 곡면에서 근육, 천의 장력, 세공과 재질의 요철을 함께 계산한다.
    rows,cols=part.resolution
    u,v=np.meshgrid(np.arange(cols)*tau/cols,np.linspace(0,1,rows))
    g=part.shape(u,v)
    mat=part.mat
    phase=index*.716
    color=np.array(list(bytes.fromhex(pigments[mat])))/255
    rgb=np.broadcast_to(color,g.shape).copy()
    n=frame(g)[2]
    size=min(np.linalg.norm(np.ptp(g,axis=1),axis=1).max()*.35,np.linalg.norm(g[-1]-g[0],axis=1).mean()*.58)
    edge=np.minimum(v,1-v)
    fine=np.sin(49*u+v*123)*np.cos(35*u-v*86+phase)
    noise=sum(np.sin(k*u+v*(k*.73)+phase)*np.cos((k+2)*u-v*k*1.5+phase*.35)/d for k,d in [(4,1),(11,1.8),(23,2.6),(39,4)])
    relief=.002*noise
    strength=1+.052*noise+.03*fine
    shine=np.zeros_like(v)
    rough=.64+.043*noise
    if mat in metal:
        rim=np.exp(-((edge-.082)/.037)**2)
        groove=np.exp(-((edge-.15)/.021)**2)
        relief+=.033*rim-.01*groove+.003*fine
        shine+=.79
        rough=.365+.043*noise+.03*fine
        strength+=.17*rim-.29*groove+.076*noise
    elif mat in cloth or mat in {"boot","hide","ink"}:
        fold=np.cos(11*u+np.sin(4*v+u*3)+.38*np.cos(7*u-6*v))
        puckers=np.cos(22*u+.9*np.sin(5*u+v*6))*np.exp(-edge*8)
        relief+=.012*fold+.014*puckers+.002*fine
        strength+=.12*fold+.083*puckers
        if mat in {"boot","hide"}:
            rough-=.17
            strength+=.13*noise
    elif mat in fur:
        strands=u*33+2.6*np.sin(4*u+v*6+phase)+.6*np.sin(9*u+v*8)
        locks=np.sin(strands)+.55*np.cos(2*strands+v*4)
        relief+=.017*locks+.011*noise
        strength+=.2*locks+.087*noise
        if mat=="ginger": strength-=.44*unit(2.1*np.sin(23*v+2*np.sin(4*u)))
    elif mat=="stone":
        fissure=np.exp(-np.abs(np.sin(5*u+v*7+noise*.51))*9)
        relief+=.066*noise-.079*fissure
        strength+=.19*noise-.6*fissure
        rgb+=unit((noise-.55)*2)[...,None]*[.039,.06,-.082]
    elif mat in {"gem","amber","slime","garnet"}:
        rough=.21+.035*noise
        relief+=.008*noise
        strength+=.137*noise
    elif mat=="cap":
        spots=unit(6*(fine+.7*noise-.99))
        strength+=.16*noise+.23*spots
        relief+=.026*noise+.025*spots
    elif mat in {"moss","jade","clay","bone"}:
        strength+=.134*noise
        relief+=.011*noise+.005*fine
    if part.region:
        dye=project(pages,part.region,u,v)
        # 부위에 대응하는 원화의 색, 금실, 가죽 경계를 접선 공간에 반영한다.
        bright=dye.mean(axis=2)
        contrast=bright-sum(np.roll(bright,d,axis=a) for d in (-2,2) for a in (0,1))*.25
        relief+=.03*contrast
        intensity=.92 if mat in {"skin","jade","clay","bone"} else .86
        rgb=(1-intensity)*rgb+intensity*dye*1.17
        strength=1+(strength-1)*.58
        if mat in cloth:
            wire=unit((dye[:,:,0]-dye[:,:,2]-.042)*7)*unit((bright-.22)*6)
            shine+=.62*wire
            rough-=.24*wire
            relief+=.012*wire
    if part.trim:
        # 이중 금선과 덩굴 자수는 각각 높이를 다르게 새긴다.
        d=v if part.trim=="hem" else edge
        waves=np.sin(16*u)
        thread=np.exp(-((d-.043)/.012)**2)+.9*np.exp(-((d-.108)/.009)**2)
        vine=np.exp(-((d-.076-.023*waves)/.009)**2)
        trim=unit(thread+.81*vine)
        relief+=.031*trim
        rgb=rgb*(1-trim[...,None])+trim[...,None]*[.78,.547,.257]
        shine=np.maximum(shine,.69*trim)
        rough=rough*(1-trim)+.38*trim
    if mat=="skin" and part.region:
        relief*=.16
        if part.region[0]=="GuildFront":
            rgb*=.81
            rough+=.13
    if mat in {"dark","silver","beard"} and part.region:
        relief*=.36
        rgb*=.72
        rough+=.14
    if part.paint:
        # 몸통의 줄무늬와 털의 결은 조형과 색·거칠기 양쪽에 같은 좌표로 새긴다.
        part.paint(g,u,v,rgb,relief,rough,shine,strength)
    g+=n*(size*relief*np.sin(v*np.pi)**.63)[...,None]
    maps=np.dstack((rgb*strength[...,None],.96+relief*2,rough,shine))
    return g.astype(np.float32),unit(maps).astype(np.float32)
def sample(a,w,h):
    # 가로는 이음매에서 순환한다. 세로 양 끝은 단면의 테두리이다.
    y,x=np.meshgrid(np.linspace(0,len(a)-1,h),np.linspace(0,a.shape[1],w),indexing="ij")
    i,j=y.astype(int),x.astype(int)
    tx,ty=(x-j)[...,None],(y-i)[...,None]
    lo,hi=j%a.shape[1],(j+1)%a.shape[1]
    b=np.minimum(i+1,len(a)-1)
    return (1-ty)*((1-tx)*a[i,lo]+tx*a[i,hi])+ty*((1-tx)*a[b,lo]+tx*a[b,hi])


def faces(rows,cols,start=0):
    grid=np.arange(rows*cols).reshape(rows,cols)+start
    nxt=np.roll(grid,-1,1)
    return np.stack([grid[:-1],nxt[:-1],nxt[1:],grid[1:]],axis=-1).reshape(-1,4)


def pack(patches,size,pad):
    # 작은 버클에도 안쪽 텍셀이 남도록 면적 비례 배분 후 높이순으로 채운다.
    dimensions=[]
    for grid in patches:
        width=np.linalg.norm(np.roll(grid,1,1)-grid,axis=2).sum(1).mean()
        height=np.linalg.norm(np.diff(grid,axis=0),axis=2).sum(0).mean()
        dimensions.append((min(width,height*6),height))
    scale=size*.97/np.sqrt(sum(w*h for w,h in dimensions))
    while scale>0:
        rects=[(max(10,int(w*scale)),max(9,int(h*scale))) for w,h in dimensions]
        result=[None]*len(rects)
        x=y=band=0
        for i in sorted(range(len(rects)),key=lambda j:-rects[j][1]):
            w,h=rects[i]
            if x+w+pad*2>size:
                x,y,band=0,y+band,0
            result[i]=(x+pad,y+pad,w,h)
            band=max(band,h+pad*2)
            x+=w+pad*2
        if y+band<=size and max(w for w,h in rects)+pad*2<=size:
            return result
        scale*=.956
    raise ValueError("No atlas space")


def occlusion(g,tree,distance):
    u,v,n=frame(g)
    ao=np.ones(g.shape[:2])
    for j,i in np.ndindex(ao.shape):
        normal=Vector(n[j,i])
        start=Vector(g[j,i])+normal*(distance*.006)
        for k in range(10):
            a=2.399963*k
            ray=normal*(.33+.211*(k%4))+Vector(u[j,i])*np.cos(a)+Vector(v[j,i])*np.sin(a)
            hit=tree.ray_cast(start,ray.normalized(),distance)[3]
            if hit is not None:
                ao[j,i]-=.075*(1-hit/distance)
    return ao[...,None]


def bake(parts,size,pages,limit):
    high=[sculpt(p,pages,i) for i,p in enumerate(parts)]
    # 입체 조형을 마친 뒤 관절과 의상의 굴곡, 눈매 등에 지정한 고리 수로 재구성한다.
    widths=[p.loops[1] for p in parts]
    def cost():
        return sum(2*w*p.loops[0]-4 for p,w in zip(parts,widths))
    while cost()>limit:
        choices=[(p.weight/(w*w),i) for i,(p,w) in enumerate(zip(parts,widths)) if w>max(4,p.loops[1]*.54)]
        if not choices:
            raise ValueError("Triangle budget exceeded")
        widths[min(choices)[1]]-=1
    low=[]
    polygons=[]
    off=0
    for part,(grid,_),width in zip(parts,high,widths):
        patch=sample(grid,width+1,part.loops[0])[:,:-1].copy()
        low.append(patch)
        polygons.append(faces(*patch.shape[:2],off))
        off+=patch.shape[0]*patch.shape[1]
    vertices=np.concatenate([x.reshape(-1,3) for x in low])
    tree=BVHTree.FromPolygons(vertices.tolist(),np.concatenate(polygons).tolist())
    radius=np.ptp(vertices[:,2])*.106
    pad=5 if size==2048 else 3
    rects=pack(low,size,pad)
    atlas=np.zeros((size,size,9),np.float32)
    atlas[...,3:]=(.5,.5,1,1,.7,0)
    for patch,(g,s),(x,y,w,h) in zip(low,high,rects):
        # 고해상도 미분 법선을 각 텍셀의 저해상도 접선, 종법선, 법선으로 변환한다.
        normal=norm(sample(frame(g)[2],w,h))
        axis=[norm(sample(a,w,h)) for a in frame(patch)]
        dots=np.stack([(normal*a).sum(-1) for a in axis],axis=-1)
        dots[...,2]=np.maximum(.125,dots[...,2])
        maps=sample(s,w,h)
        maps[...,3:4]*=sample(occlusion(patch,tree,radius),w,h)
        data=np.dstack((maps[...,:3],norm(dots)*.5+.5,maps[...,3:]))
        atlas[y-pad:y+h+pad,x-pad:x+w+pad]=np.pad(data,((pad,pad),(pad,pad),(0,0)),mode="edge")
    return high,low,rects,atlas
