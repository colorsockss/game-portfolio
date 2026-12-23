from PIL import Image
PAL=dict(o="0f0e24",w="f4f1e6",s="b9c3d6",S="75829f",g="f6c84c",G="c0802e",r="e2514a",R="9a2c40",b="58a6e2",B="2f5f9f",t="5fd3b4",T="28857f",n="b0703f",N="6e4035",p="a970e2",P="633a9a",e="8ccb4e",E="4b8a3e",f="f0883a",k="e000a0")
def rgb(h): return tuple(int(h[i:i+2],16) for i in(0,2,4))
import os
R={}; k=None
FILES={}
for f in("rough.txt","rough2.txt","rough3.txt","rough4.txt"):
    FILES[f]=[]
    for l in open(os.path.join(os.path.dirname(os.path.abspath(__file__)),f)).read().split("\n"):
        if "_" in l: k=f+":"+l; R[k]=[]; FILES[f].append(k)
        elif l: R[k].append(l)
def size(n): return 8 if n.endswith("_s") else 10 if ":effect" in n else 12
for n,v in R.items():
    z=size(n)
    for i,l in enumerate(v): assert len(l)==z,(n,i,l,len(l))
    assert len(v)==z,(n,len(v))
big,small=([n for n in FILES["rough.txt"] if (size(n)==8)==q] for q in(False,True)); big2,small2=([n for n in FILES["rough2.txt"] if (size(n)==8)==q] for q in(False,True))
SHEETS={"a":big[:12],"b":big[12:24],"c":big[24:],"s":small,"e":big2,"i":small2,"v":FILES["rough3.txt"],"w":FILES["rough4.txt"]}
def cells(k): return (6,4,10) if k in "si" else (4,3,14)
W,H=64,42; C=24
def at(k,i):
    c,r,p=cells(k); n=SHEETS[k][i]; z=size(n); x0=(W-c*p)//2; y0=(H-r*p)//2; return x0+i%c*p+(p-z)//2,y0+i//c*p+(p-z)//2,z
if __name__=="__main__":
    print({k:len(v) for k,v in SHEETS.items()})
    for k,v in SHEETS.items():
        o=Image.new("RGB",(W,H),rgb(PAL["k"]))
        for i,n in enumerate(v):
            x,y,z=at(k,i)
            for b,l in enumerate(R[n]):
                for a,ch in enumerate(l):
                    if ch!=".": o.putpixel((x+a,y+b),rgb(PAL[ch]))
        c=Image.new("RGB",(1536,1024),rgb(PAL["k"])); c.paste(o.resize((W*C,H*C),0),(0,8)); c.save(f"guides/{k}.png")
