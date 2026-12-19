"""늪지 버드나무의 짙은 속잎 위로 늘어지는 네 가지 잎자루를 굽는다."""
from random import Random

import numpy as np
from PIL import Image

from cherry_atlas import pack


def frond(seed, tone):
    rng = Random(seed)
    rand = rng.uniform
    y,x = np.mgrid[0:1024,0:256].astype('f')
    rgba = np.full((1024,256,4), (*tone,0.),dtype='f')
    bump = np.zeros_like(x)
    rough = np.full_like(x,154.)
    ao = np.full_like(x,240.)
    freq = rand(1.3,2.4)
    tilt = rand(-24,24)

    def spine(h):
        return 128.+tilt*(h/1024.)+12.*np.sin(freq*h*.00614)

    def leaf(u,v,side,lift,length,radius):
        # 2차 잎맥은 중앙의 능선에 닿게 한다. 아래로 갈수록 잎이 작고 휘어진다.
        a,b = side*np.sin(lift),np.cos(lift)
        dx,dy = x-u,y-v
        t = np.clip((dx*a+dy*b)/length,0.,1.)
        bend = rand(3.,16.)*np.sin(t*3.14159)*side
        edge = (dx*b-dy*a-bend)/radius
        profile = np.power(np.maximum(0.,np.sin(t*3.14159)),.78)*(1.19-.58*t)
        mask = np.abs(edge)<profile
        ridge = np.exp(-16.*edge*edge)
        veins = np.cos(62.*t-4.1*np.abs(edge))
        form = profile-.47*np.abs(edge)+.097*veins+.13*ridge
        variation = rand(.72,1.09)+rand(-.23,.18)*edge+.23*t+.12*ridge+.042*veins
        color = np.array(tone)+[rand(-16.,25.),rand(-11.,16.),rand(-14.,12.)]
        rgba[mask,:3] = variation[mask,None]*color
        rgba[mask,3] = 255.
        bump[mask] = 1.8+2.4*form[mask]
        rough[mask] = 158.-29.*ridge[mask]+11.*edge[mask]
        ao[mask] = 185.+65.*t[mask]

    branch = np.abs(x-spine(y))
    stem = (branch<(4.6-.0027*y)) & (y<909)
    rgba[stem] = (103,91,44,255)
    bump[stem] = 1.4
    for k in range(27):
        h = 23.+k*32.8+rand(-12.,12.)
        s = 1 if k%2 else -1
        reach = rand(102.,157.)*(1.-.21*k/27.)
        leaf(spine(h),h,s,rand(.19,.59),reach,rand(8.7,15.2))
        if k%5 == seed%4:
            leaf(spine(h),h,-s,rand(.19,.4),reach*1.17,rand(9.,14.))
    return pack(rgba,bump,ao,rough,1.22)


def atlas(base, normal, orm):
    result = [Image.new(mode,(2048,2048)) for mode in ('RGBA','RGB','RGB')]
    color = np.asarray(base,dtype='f')
    leaf = np.clip((color[:,:,1]-color[:,:,2]-17.)*.033,0.,1.)*np.clip((color[:,:,1]-73.)*.032,0.,1.)
    # 원본의 두꺼운 녹색 덩어리는 잎 사이의 어두운 부분으로 쓴다. 등불은 밝기를 남긴다.
    center = leaf*np.clip((195.-color[:,:,1])*.02,0.,1.)
    color *= 1.+center[:,:,None]*[-.45,-.31,.19]
    for dst,src in zip(result,(Image.fromarray(color.astype('uint8')),normal,orm)):
        dst.paste(src.resize((1536,2048),Image.Resampling.LANCZOS))
    for i,tone in enumerate(((95,118,66),(74,102,76),(139,149,78),(99,127,86))):
        for dst,src in zip(result,frond(i+42,tone)):
            dst.paste(src,(1536+(i%2)*256,(i//2)*1024))
    return result

