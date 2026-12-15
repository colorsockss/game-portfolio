"""시트와 직교 카메라 전신 렌더에서 회색 배경을 제외하고 같은 축척으로 외곽을 비교한다."""
import json
import sys
from pathlib import Path

import bpy
import numpy as np


def pixels(file):
    image=bpy.data.images.load(str(file),check_existing=False)
    image.colorspace_settings.name='Non-Color'
    w,h=image.size
    data=np.empty(w*h*4,'f')
    image.pixels.foreach_get(data)
    bpy.data.images.remove(image)
    return data.reshape(h,w,4)[::-1,:,:3]


def mask(rgb):
    # 행마다 양끝에서 배경색을 추정한다. 금속 반사 등 작은 내부 구멍은 채운다.
    linear=np.linspace(0,1,rgb.shape[1])[None,:,None]
    bg=(1-linear)*np.median(rgb[:,:15],axis=1)[:,None]+linear*np.median(rgb[:,-15:],axis=1)[:,None]
    m=np.max(abs(rgb-bg),axis=2)>.093
    for n in (1,2,3):
        m[:,n:-n]|=m[:,:-2*n]&m[:,2*n:]
        m[n:-n]|=m[:-2*n]&m[2*n:]
    return m


def compare(root,source):
    raw=pixels(source)
    result={}
    for name,cx in [('Front',305),('Side',756),('Back',1236)]:
        sheet=mask(raw[:,cx-218:cx+218])
        color=pixels(root/(name+'.png'))
        h,w=color.shape[:2]
        # 카메라의 세로 범위는 시트 좌표 1067, 중심은 510이다.
        row=((np.arange(1024)+.5-510)*h/1067+h/2).astype(int)
        col=((np.arange(-218,218)+.5)*h/1067+w/2).astype(int)
        render=mask(color)[row[:,None],col]
        scores={}
        for part,a,b in [('full',0,1024),('head',0,158),('upper',158,408),('coat',408,769),('lower',769,1024)]:
            x,y=sheet[a:b],render[a:b]
            scores[part]=round(float((x&y).sum()/(x|y).sum())*100,2)
        result[name]=scores
    return result


if __name__=='__main__':
    root=Path(sys.argv[sys.argv.index('--')+1]).resolve()
    source=Path(__file__).resolve().with_name('Turnaround.png')
    score=compare(root,source)
    print("Outlines",score)
    if (root/'Merchant_High.blend').exists():
        bpy.ops.wm.open_mainfile(filepath=str(root/'Merchant_High.blend'),load_ui=False)
        obs=[o for o in bpy.context.scene.objects if o.type=='MESH']
        assert sum(len(o.data.loop_triangles) for o in obs)==json.loads((root/'report.json').read_text())['high']
        assert not any('가방' in o.name or '새들백' in o.name for o in obs)
        assert sum(o.name.startswith('귓바퀴') for o in obs)==2
        assert {'왼손','오른손'} <= {o.name for o in obs}
        for o in obs:
            assert '원색' in o.data.color_attributes and '거칠기' in o.data.attributes and '금속' in o.data.attributes
            vertices=np.empty(3*len(o.data.vertices),'f')
            o.data.vertices.foreach_get('co',vertices)
            assert np.isfinite(vertices).all() and abs(vertices).max()<2.0,o.name
        print("Verified",len(obs))
    tmp=root/'outlines.tmp'
    tmp.write_text(json.dumps(score,indent=2)+'\n')
    tmp.replace(root/'outlines.json')
