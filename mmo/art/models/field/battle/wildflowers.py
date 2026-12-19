"""줄눈이나 흙에서 자라는 야생화. 꽃받침을 줄기와 공유해 바람에도 꽃이 흩어지지 않는다."""
from math import cos, sin, tau
from random import Random


def grow(sites, verts, faces, colors, attrs, tint, anchors, seed):
    rng = Random(seed)
    rand = rng.uniform

    def point(x,z,h,side,t,dye,light):
        i = len(verts)
        verts.append((z,-x,h))
        colors.append(tint(dye, light))
        attrs.append((2.5+.253*side,t))
        anchors[i] = (cx,cz,0.)
        return i

    def leaf(a,reach,rise,width,dye):
        dx,dz = cos(a),sin(a)
        row = []
        sway = rand(-.25,.25)*reach
        for side,t in ((0,0.),(-1,.36),(0,.48),(1,.36),(-1,.77),(1,.77),(0,1.)):
            y = rise*t*(1.86-1.08*t)+(.018 if not side and 0.<t<1. else 0.)
            span = width*side*(1. if t<.5 else .69)+sway*t*t
            x = cx+dx*reach*t+dz*span
            z = cz+dz*reach*t-dx*span
            row.append(point(x,z,y-.012,side,.36*t,dye,.18+.71*t))
        b,l,m,r,u,v,e = row
        faces.extend([(b,l,m),(b,m,r),(l,u,m),(m,v,r),(m,u,e),(m,e,v)])

    def bloom(head,theta,radius,dye):
        # 줄기 반대편에 밝은 꽃잎이 살짝 기울어지도록 꽃술과 같은 평면을 쓴다.
        px,pz,py = head
        bend = rand(.17,.49)
        center = point(px,pz,py,0,1.,'ffc24e',1.08)
        stamen = []
        for j in range(5):
            a = theta+tau*j/5
            scale = radius*rand(.85,1.14)
            def tip(angle,distance,lift,side,shade):
                u,v = cos(a+angle)*distance,sin(a+angle)*distance
                y = lift+bend*(u*cos(theta)+v*sin(theta))
                return point(px+scale*u,pz+scale*v,py+scale*y,side,1.,dye,shade)
            left = tip(-.65,.696,.311,-1,.67)
            right = tip(.65,.696,.326,1,.74)
            crown = tip(0.,.667,.164,0,1.11)
            end_l = tip(-.25,.941,rand(.25,.42),-.45,1.07)
            end_r = tip(.25,.947,rand(.26,.44),.45,1.)
            faces.extend([(center,left,crown),(center,crown,right),(left,end_l,crown),
                          (end_l,end_r,crown),(end_r,right,crown)])
            stamen.append(point(px+.258*radius*cos(a),pz+.258*radius*sin(a),py+.011,0,1.,'ffcb59',.91))
        pollen = point(px,pz,py+.019,0,1.,'ffef9f',1.)
        for j in range(len(stamen)):
            faces.append((stamen[j-1],stamen[j],pollen))
            faces.append((stamen[j],stamen[j-1],center))
        return center

    def stem(theta,height,dye):
        dx,dz = cos(theta),sin(theta)
        length = height*rand(.18,.48)
        radius = rand(.048,.089)*size
        # 두 마디 줄기의 끝점에 꽃받침을 맞춘다.
        curl = rand(-.041,.041)*size
        rings = []
        for t in (0.,.48,1.):
            side = curl*4*t*(1.-t)
            px = cx+dx*length*t+dz*side
            pz = cz+dz*length*t-dx*side
            y = -.014+t*(height+.014)
            row = []
            for i in range(3):
                a = theta+tau*i/3
                w = (.009-.003*t)*size
                row.append(point(px+cos(a)*w,pz+sin(a)*w,y,0,t,'839c50',.31+.52*t))
            if rings:
                for i in range(3):
                    faces.append((rings[i-1],rings[i],row[i],row[i-1]))
            rings = row
        join = bloom((px,pz,y),theta,radius,dye)
        for i in range(3):
            faces.append((rings[i-1],rings[i],join))

    for cx,cz,size,color in sites:
        phase = rand(0.,tau)
        for j in range(5):
            leaf(phase+tau*j/5+rand(-.34,.34),size*rand(.11,.232),size*rand(.071,.228),
                 size*rand(.022,.047),rng.choice(('304e3c','70834a','4a724a','637a4d')))
        stem(phase,size*rand(.183,.397),color)
        if rng.random()<.47:
            stem(phase+rand(2.28,4.14),size*rand(.179,.286),color)

