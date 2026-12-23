# 배경 밑그림: 153×102칸(10px)에 큰 덩어리의 자리와 색만 잡는다. 144칸마다 되풀이된다.
import math
from PIL import Image,ImageDraw
W,H,T=153,102,144; K="#E000A0"; O="guides/"
PAL={
"meadow":dict(far="3d6580,5b8d9b,8db8a2,d9c98c,6b9a8a,4b7f74,315f5a,264b4b",near="5a8546,759f50,446b3c,8b6a47,8d6546,5d4233,2f5a45,e9d67c,f4f1e6"),
"forest":dict(far="7fae86,5a8f78,3f7266,2f5a56,234646,1a3539",near="4c7440,638d4a,395a39,7a6145,5f4a3a,2a4a3c,1d3834,c9d48a"),
"camp":dict(far="35305a,54416f,8a5478,cf7d68,6a4a6e,4b3a5c,382c4a",near="76564a,8b6a57,5f443f,8f5a48,5c3b3c,b0573f,3c2a38,f2a945,e2703a,ffe79a"),
"fortress":dict(far="202c49,2c4061,415b80,5c779a,394663,2b3550,1f273f",near="565d74,69718a,454b61,4c566f,363e56,262c42,8c3b45,f2a945,e2703a,ffe79a,6e2a38,e8d3a6"),
"snow":dict(far="5f8dba,83abce,b3cde2,527aa6,527aa6,3b5d86,2c476b,eaf4fa",near="93aecb,abc3da,7b97b8,dfeaf3,5b7ca2,3a5a7c,28425f,8fd6ea,e4f6fb,5fa9d0"),
"lava":dict(far="231a33,33233f,4a2c48,6b3448,3b2a44,2a1f36,e2622c,ffb443",near="4d3d50,5e4a5c,3c2f42,33283b,241c2d,6f5866,e2622c,ffb443"),
}
# 로그인 화면 맨 아래에 까는 수풀. 원경은 없다.
FRONT="2f5a45,3f7350,234539,5a8546,e9d67c,f4f1e6"
def P(n,l): return ["#"+c for c in PAL[n][l].split(",")]
def ridge(d,y,a,p,c,k=3,ph=0,step=1):
    for x in range(W):
        h=round((y+a*math.sin(2*math.pi*(k*(x//step*step)/T)+ph)+a*.5*math.sin(2*math.pi*((k*2+1)*(x//step*step)/T)+ph*2)))
        d.line((x,h,x,H),fill=c)
def rep(f,xs):
    for x in xs:
        for o in(-T,0,T): f(x+o)
def pine(d,x,b,h,c):
    for i in range(h):
        w=(i%6)*.55+i*.22+.5; d.line((x-w,b-h+i,x+w,b-h+i),fill=c)
def cloud(d,x,y,w,c): d.rectangle((x,y,x+w,y+2),fill=c); d.rectangle((x+w*.2,y-2,x+w*.7,y),fill=c)
def bands(d,ys,cs):
    for i,y in enumerate(ys): d.rectangle((0,y,W,ys[i+1] if i+1<len(ys) else H),fill=cs[i])
def ground(d,c,lite,dark,y=70):
    d.rectangle((0,y,W,H),fill=c); d.line((0,y,W,y),fill=lite)
    rep(lambda x:d.rectangle((x,y+5,x+16,y+6),fill=lite),(20,84)); rep(lambda x:d.rectangle((x,y+21,x+26,y+23),fill=dark),(4,60,112)); rep(lambda x:d.rectangle((x,y+27,x+18,y+28),fill=dark),(34,90))
def make(n):
    f=Image.new("RGB",(W,H)); d=ImageDraw.Draw(f); c=P(n,"far")
    g=Image.new("RGB",(W,H),K); e=ImageDraw.Draw(g); q=P(n,"near")
    if n=="meadow":
        bands(d,(0,22,38,48),c[:4]); rep(lambda x:cloud(d,x,26,22,c[2]),(12,92)); rep(lambda x:cloud(d,x,14,16,c[1]),(56,120))
        ridge(d,51,3,0,c[4],2); ridge(d,57,2.5,0,c[5],3,1); ridge(d,64,1.5,0,c[6],4,2); rep(lambda x:d.ellipse((x,56,x+12,70),fill=c[6]),(6,16,70,82,118)); ridge(d,69,1,0,c[7],5)
        ground(e,q[0],q[1],q[2]); 
        for x in range(0,W+8,12): e.rectangle((x+2,60,x+4,70),fill=q[4]); e.line((x+4,60,x+4,70),fill=q[5])
        e.rectangle((0,62,W,63),fill=q[4]); e.rectangle((0,66,W,67),fill=q[5]); rep(lambda x:e.ellipse((x,62,x+15,74),fill=q[6]),(26,100)); rep(lambda x:e.rectangle((x,73,x+1,74),fill=q[7]),(12,50,88,132))
    if n=="forest":
        bands(d,(0,30,50),c[:3]); rep(lambda x:d.polygon([(x,0),(x+10,0),(x-8,70),(x-22,70)],fill=c[0]),(40,112))
        for x in(8,36,64,92,124): rep(lambda x:d.rectangle((x,0,x+7,H),fill=c[2]),(x,))
        for x in(20,78,108): rep(lambda x:(d.rectangle((x,0,x+10,H),fill=c[3]),d.polygon([(x-4,H),(x,54),(x+10,54),(x+15,H)],fill=c[3])),(x,))
        rep(lambda x:d.ellipse((x,-14,x+40,20),fill=c[4]),(0,34,72,108)); ridge(d,62,3,0,c[4],5); ridge(d,68,1.5,0,c[5],7)
        ground(e,q[0],q[1],q[2]); rep(lambda x:e.ellipse((x,60,x+20,76),fill=q[5]),(4,62,110)); rep(lambda x:(e.rectangle((x,66,x+6,71),fill=q[3]),e.rectangle((x-1,64,x+7,65),fill=q[7])),(42,)); rep(lambda x:e.polygon([(x,72),(x+5,65),(x+16,65),(x+22,72)],fill=q[4]),(82,))
    if n=="camp":
        bands(d,(0,18,34,46),c[:4]); rep(lambda x:cloud(d,x,24,24,c[2]),(20,96)); ridge(d,50,3,0,c[4],2,1)
        rep(lambda x:d.polygon([(x,H),(x+16,44),(x+32,H)],fill=c[5]),(4,64,104)); 
        for x in range(0,W,6): d.polygon([(x,H),(x,58),(x+2.5,54),(x+5,58),(x+5,H)],fill=c[6])
        ground(e,q[0],q[1],q[2]); rep(lambda x:(e.polygon([(x,71),(x+14,50),(x+28,71)],fill=q[3]),e.polygon([(x+14,50),(x+28,71),(x+18,71)],fill=q[4]),e.polygon([(x+9,71),(x+13,59),(x+17,71)],fill=q[6])),(10,)); rep(lambda x:(e.rectangle((x,48,x+1,71),fill=q[4]),e.polygon([(x+2,49),(x+12,49),(x+10,60),(x+2,62)],fill=q[5])),(58,)); rep(lambda x:(e.rectangle((x,61,x+9,71),fill=q[3]),e.rectangle((x,65,x+9,66),fill=q[4])),(84,)); rep(lambda x:(e.rectangle((x,69,x+12,71),fill=q[4]),e.polygon([(x+2,69),(x+6,58),(x+10,69)],fill=q[7])),(116,))
    if n=="fortress":
        bands(d,(0,20,38,50),c[:4]); rep(lambda x:cloud(d,x,28,26,c[2]),(10,86)); ridge(d,48,2,0,c[2],2)
        for x in(0,72): rep(lambda x:(d.rectangle((x+8,28,x+26,H),fill=c[4]),[d.rectangle((x+7+i*5,24,x+9+i*5,28),fill=c[4]) for i in range(4)]),(x,))
        d.rectangle((0,46,W,H),fill=c[5]); [d.rectangle((x,42,x+4,46),fill=c[5]) for x in range(0,W,8)]
        ground(e,q[0],q[1],q[2]); e.rectangle((0,66,W,69),fill=q[3])
        for x in(4,76): rep(lambda x:(e.rectangle((x,38,x+11,70),fill=q[3]),e.rectangle((x+8,38,x+11,70),fill=q[4]),e.rectangle((x-2,36,x+13,39),fill=q[3]),e.rectangle((x-2,66,x+13,70),fill=q[3])),(x,))
        rep(lambda x:(e.rectangle((x+3,60,x+4,71),fill=q[5]),e.rectangle((x,57,x+7,60),fill=q[5]),e.polygon([(x,57),(x+3.5,48),(x+7,57)],fill=q[7])),(28,100)); rep(lambda x:(e.rectangle((x,38,x+1,71),fill=q[5]),e.polygon([(x+2,40),(x+13,40),(x+13,56),(x+7,60),(x+2,56)],fill=q[6])),(48,124))
    if n=="snow":
        bands(d,(0,20,36),c[:3]); rep(lambda x:cloud(d,x,20,24,c[2]),(8,84))
        rep(lambda x:(d.polygon([(x,H),(x+26,30),(x+52,H)],fill=c[3]),d.polygon([(x+17,46),(x+26,30),(x+35,46),(x+28,42),(x+23,47)],fill=c[2])),(0,52,100)); ridge(d,58,3,0,c[4],3); 
        for x in range(3,144,11): rep(lambda x:pine(d,x,72,18+(x*7)%9,c[5] if x%2 else c[6]),(x,))
        ground(e,q[0],q[1],q[2]); rep(lambda x:(pine(e,x,72,26,q[5]),pine(e,x-1,64,14,q[3])),(18,96)); rep(lambda x:e.ellipse((x,64,x+18,76),fill=q[3]),(34,120)); rep(lambda x:e.polygon([(x,71),(x+4,58),(x+8,66),(x+11,61),(x+14,71)],fill=q[7]),(64,))
    if n=="lava":
        bands(d,(0,24,44),c[:3]); rep(lambda x:d.polygon([(x,0),(x+14,0),(x+7,24)],fill=c[5]),(4,30,66,100,124)); 
        d.rectangle((0,66,W,H),fill=c[5])
        for x,w in((40,18),(94,16)): rep(lambda x:(d.polygon([(x+w/2-2,36),(x+w/2+1,36),(x+w/2+2,58),(x+w/2-3,58)],fill=c[6]),d.line((x+w/2,40,x+w/2,56),fill=c[7]),d.ellipse((x-3,57,x+w+3,69),fill=c[6]),d.ellipse((x+3,60,x+w-3,65),fill=c[7])),(x,))
        for x,w in((6,34),(60,34),(112,30)): rep(lambda x:(d.polygon([(x-3,H),(x+w*.2,42),(x+w*.4,30),(x+w*.65,32),(x+w*.85,46),(x+w+3,H)],fill=c[4]),d.polygon([(x-3,H),(x+w*.2,42),(x+w*.4,30),(x+w*.45,H)],fill=c[5])),(x,))
        ridge(d,67,1.5,0,c[5],6)
        ground(e,q[0],q[1],q[2]); rep(lambda x:e.polygon([(x,72),(x+4,56),(x+9,50),(x+14,60),(x+20,72)],fill=q[3]),(2,86)); rep(lambda x:[e.arc((x+i*9,48,x+18+i*9,84),180,270,fill=q[5],width=2) for i in range(3)],(40,)); rep(lambda x:e.line((x,74,x+10,76,x+18,74),fill=q[6],width=1),(26,120))
    return f,g
def front():
    g=Image.new("RGB",(W,H),K); e=ImageDraw.Draw(g); q=["#"+c for c in FRONT.split(",")]
    e.rectangle((0,84,W,H),fill=q[2])
    rep(lambda x:(e.ellipse((x,62,x+34,100),fill=q[0]),e.ellipse((x+5,64,x+24,78),fill=q[1])),(-12,58)); rep(lambda x:(e.ellipse((x,72,x+30,104),fill=q[0]),e.ellipse((x+5,74,x+20,84),fill=q[1])),(22,92,116))
    rep(lambda x:e.polygon([(x,96),(x+2,74),(x+5,90),(x+9,68),(x+11,90),(x+15,78),(x+16,96)],fill=q[3]),(46,86)); rep(lambda x:(e.rectangle((x-1,72,x+1,74),fill=q[4]),e.rectangle((x+12,79,x+14,81),fill=q[5])),(4,34,72,104,126))
    return g
def canvas(o,p,bg):
    c=Image.new("RGB",(1536,1024),bg); c.paste(o.resize((1530,1020),0),(3,2)); 
    e=c.crop((3,2,1533,1022)); c.paste(e.resize((1536,1024),0)); c.paste(e,(3,2)); c.save(p)
if __name__=="__main__":
    s=Image.new("RGB",(3*480,4*320))
    for i,n in enumerate(PAL):
        f,g=make(n); canvas(f,O+f"{n}-far.png","#000"); canvas(g,O+f"{n}-near.png",K)
        a=f.copy(); m=g.copy(); px=m.load(); ap=a.load()
        for x in range(W):
            for y in range(H):
                if px[x,y]!=(224,0,160): ap[x,y]=px[x,y]
        s.paste(a.resize((474,316),0),(i%3*480,i//3*2*320)); s.paste(g.resize((474,316),0),(i%3*480,(i//3*2+1)*320))
    canvas(front(),O+"login-front.png",K)
    s.save("guides.png")
