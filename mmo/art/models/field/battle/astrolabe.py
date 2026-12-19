"""성좌궁의 청석 판재와 황동 천문판. 장식이 공격 예고처럼 빛나지 않게 금속과 별빛을 나눈다."""
from math import tau

import numpy as np


def ease(a, b, x):
    k = np.clip((x-a)/(b-a), 0., 1.)
    return k*k*(3.-2.*k)


def tiles(x, z, r, a, lumps, grain, detail, grid):
    # 안쪽은 원을 따라 다듬은 쐐기돌, 성벽 쪽은 대각으로 놓인 장방형 블록이다.
    rng = np.random.default_rng(39381)
    u, v = (x-z)*.7071, (x+z)*.7071
    row = np.floor(v/1.27)
    cross = u + .72*row
    seam = np.minimum(grid(cross,2.06),grid(v,1.27))
    tone = rng.uniform(-1,1,(57,71)).astype('f')[row.astype(int)%57,np.floor(cross/2.06).astype(int)%71]
    breaks = (0.,1.12,2.42,3.76,5.16,6.57,7.67,8.28,9.59,11.11,12.51,13.46,14.48,15.94)
    for i, (inner, outer) in enumerate(zip(breaks,breaks[1:])):
        m = (r>=inner) & (r<outer)
        radius = r[m]
        count = (1,8,12,16,20,24,32,32,36,40,48,48,48)[i]
        angle = a[m]*(count/tau)+.5*(i%2)
        segment = np.floor(angle)
        radial = np.minimum(radius-inner,outer-radius)
        divider = abs(angle-segment-.5)
        if not i:
            seam[m] = outer-radius
        else:
            seam[m] = np.minimum(radial, (.5-divider)*radius*(tau/count))
        tone[m] = rng.uniform(-1,1,count)[segment.astype(int)%count]
    chip = ease(.24,.65,lumps*.59+grain+.066*detail)
    edge = seam + grain*.024 + detail*.007 - .083*chip
    cut = ease(.05,.007,edge)
    bevel = ease(.044,.009,abs(edge-.061))*(.67+.49*lumps)
    return tone, cut, bevel


def face(r, a, grid, stripe):
    """중앙의 나침반과 12개 방위의 창끝, 안쪽과 바깥쪽의 분할 눈금을 만든다."""
    # 긴 바늘과 짧은 바늘 사이에 인디고 바탕을 보이게 한다.
    direction = np.remainder(a+tau/24,tau/12)-tau/24
    u, v = np.sin(direction)*r, np.cos(direction)*r
    axis = abs(u)
    length = np.where(np.cos(a*6)>0,5.04,3.62).astype('f')
    half = np.maximum(0., (length-v)*.166)
    panel = ease(.055,-.029,axis-half)*ease(.92,1.34,v)*ease(length+.031,length-.024,v)
    line = stripe(axis-half,.039)*ease(1.,1.32,v)*ease(length+.01,length-.004,v)
    mid = stripe(axis,.025)*panel
    chevron = stripe(v-1.77+axis*.82,.036)*ease(.73,.46,axis)
    dial = np.maximum.reduce((line,mid,chevron,stripe(r-1.02,.055)))
    gold = np.maximum(dial,stripe(r-.84,.029))
    lapis = panel*(.38+.43*ease(-.014,.014,u))
    white = panel*ease(.5,1.,v)*ease(.018,-.012,u)*.61
    # 메달 안의 별과 유리 보석을 중심으로 금속 테두리를 짠다.
    crystal = ease(.428,.353,r)
    stars = stripe(r-.566,.027)
    brass = np.zeros_like(r)
    for radius, count, phase in ((5.87,12,0.), (13.98,24,.5)):
        m = abs(r-radius) < 1.34
        angle = a[m]+tau/count*phase
        step = tau/count
        slot = np.remainder(angle+step*.5,step)-step*.5
        side = abs(slot)*radius
        dy = r[m]-radius
        edge = abs(dy)
        # 방사형 포인터 사이에 작고 짧은 등분선을 판다.
        spoke = grid(side,step*radius/14.)
        ticks = stripe(spoke,.022,.033)*ease(.202,.144,abs(edge-.408))
        ticks *= ease(.38,.68,side)
        rim = np.maximum(stripe(edge-.574,.057),stripe(edge-.45,.022))
        rim = np.maximum(rim,stripe(edge-.773,.027)*ease(.31,.64,side))
        pointer = stripe(side+.46*edge-.427,.044,.045)*ease(.926,.82,edge)
        angles = np.arctan2(side,dy)
        dot = np.hypot(side,dy)
        rose = .248+.073*np.cos(angles*8.)
        points = stripe(dot-rose,.031)*ease(.37,.31,dot)
        bead = ease(.151,.111,dot)
        arrow = ease(.46,.307,side+.46*edge)
        fin = stripe(edge-.077-.26*side,.034)*ease(.417,.65,side)*ease(1.18,.99,side)
        row = np.maximum.reduce([rim,ticks,pointer,points,fin])
        gold[m] = np.maximum(gold[m],row)
        brass[m] = ease(.564,.433,edge)*(.53+.29*ease(.338,.448,edge))*(1.-arrow)
        lapis[m] = np.maximum(lapis[m],arrow)
        crystal[m] = np.maximum(crystal[m],bead)
        stars[m] = np.maximum(stars[m],points*.42+ticks*.133)
    # 기둥과 이어지는 안착 띠는 황동 테만 남긴다.
    gold = np.maximum(gold,stripe(abs(r-8.)-.205,.044))
    brass = np.maximum(brass,.66*ease(.229,.161,abs(r-8.)))
    return gold, brass, lapis, white, crystal, stars


def paving(x,z,r,a,detail,clouds,lumps,grain,mix,rgb,grid,stripe):
    tone, cut, bevel = tiles(x,z,r,a,lumps,grain,detail,grid)
    gold, brass, lapis, white, crystal, glints = face(r,a,grid,stripe)
    # 천연 청석의 맥은 줄눈에서 끊긴다. 천문판 밖으로 갈수록 거친 원석이 넓어진다.
    edge = ease(14.4,21.7,r)
    # 돌마다 경사를 다르게 하고, 큰 광맥이 갈라지는 지점에서만 가느다란 백색 결을 보인다.
    direction = tone*2.46+.71
    layer = x*np.cos(direction) + z*np.sin(direction) + 2.26*clouds + .372*lumps
    vein = ease(.118,.006,abs(np.sin(layer*1.79+grain*.141+detail*.032)))
    branch = ease(.084,.005,abs(np.sin(layer*1.79+1.42*lumps-.12*grain)))
    vein = np.maximum(vein,branch*.59)*ease(-.276,.349,lumps+.167*clouds)
    dust = ease(.25,.72,lumps+.31*grain)
    ink = .563+.211*tone+.38*clouds+.147*lumps-.173*edge
    col = mix(rgb("0e1535"),"384279",ink)
    col = mix(col,"93a0b3",vein*(.27+.24*dust))
    col = mix(col,"868092",.202*edge*dust)
    col = mix(col,"095b77",lapis)
    col = mix(col,"909ebb",white)
    # 인접한 석판 모서리와 녹슨 부분에는 작은 금박 손실이 생긴다.
    pitted = ease(.164,.67,grain+.39*lumps+.12*detail)
    worn = .43*pitted+.31*cut
    gold *= 1.-worn
    brass *= 1.-worn
    col = mix(col,"704327",brass)
    col = mix(col,"e3ad5a",gold)
    col = mix(col,"53bad5",crystal)
    metal = np.maximum(.961*gold,.957*brass)
    rough = .489+.052*tone+.077*grain+.044*detail+.18*edge+.176*cut-.193*metal-.128*crystal
    height = (.016*detail+.024*grain+.041*bevel-.156*cut+.021*tone-.017*vein)
    height += .039*gold-.052*brass+.083*crystal-.022*pitted
    shade = .998+.063*tone+.06*clouds+.035*grain+.025*detail
    shade *= 1.-.38*cut+.139*bevel
    # 작은 별은 휘도 차를 줄이고 큰 별과 시침 끝에서만 회전광을 드러낸다.
    sky = ease(.011,.367,clouds+.28*lumps+.21*grain)
    fleck = ease(.522,.589,grain+.16*detail)*(.138+.553*sky)*(1.-gold)
    col = mix(col,"b4dffc",fleck)
    glow = .032*gold+.87*crystal+.32*glints+.58*fleck
    return col,height,shade,np.clip(rough,.228,.96),metal,np.clip(glow,0.,1.)

