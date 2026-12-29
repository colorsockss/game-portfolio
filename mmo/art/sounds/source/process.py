# process.py : Codex가 낸 소리(이 폴더)를 모노로 합치고, 타격음은 앞의 빈 곳을 자르고, 크기를 맞춰 위 폴더에 쓴다.
import array,math,os,wave
HERE=os.path.dirname(os.path.abspath(__file__)); OUT=os.path.dirname(HERE)
def go(n,name,target,trim):
    w=wave.open(os.path.join(HERE,n+'.wav')); r,c=w.getframerate(),w.getnchannels(); a=array.array('h',w.readframes(w.getnframes()))
    m=[sum(a[i:i+c])/c/32768 for i in range(0,len(a),c)]; pk=max(map(abs,m))
    if pk<.05: print('SILENT',n,round(pk,3)); return
    if trim:
        on=next(i for i,v in enumerate(m) if abs(v)>.12*pk); m=m[max(0,on-int(.004*r)):]
        k=int(.003*r); m[:k]=[v*i/k for i,v in enumerate(m[:k])]
    end=max(i for i,v in enumerate(m) if abs(v)>.004*pk); m=m[:min(len(m),end+int(.03*r))]
    k=int(.03*r); m[-k:]=[v*(k-i)/k for i,v in enumerate(m[-k:])]
    W=int(.2*r); s=[0]
    for v in m: s.append(s[-1]+v*v)
    loud=math.sqrt(max((s[min(i+W,len(m))]-s[i])/W for i in range(0,max(1,len(m)-W//2),240)))
    g=min(10**(target/20)/loud, 2.2*.92/pk)
    # 봉우리만 부드럽게 눌러 0.92를 넘지 않게 한다.
    def lim(v): x=abs(v*g); y=x if x<.6 else .6+.32*math.tanh((x-.6)/.32); return math.copysign(y,v)
    out=array.array('h',[int(lim(v)*32767) for v in m]); f=wave.open(os.path.join(OUT,name+'.wav'),'wb'); f.setparams((1,2,r,0,'NONE','')); f.writeframes(out.tobytes()); f.close()
    print(f'{name:14} {len(m)/r:.2f}s gain {20*math.log10(g):+.0f}dB peak {max(map(abs,out))/32768:.2f}')
for i in (101,102,103,104,105,106,201,203,204,205,206,301,302,303,304,305,306): go(f'{i}_cast',f'S_Cast{i}',-18,False)
for i in (102,104,105,201,202,204,205,301,302,305,306): go(f'{i}_hit',f'S_Hit{i}',-14,True)
for i in (202,203,205,206): go(f'{i}_charge',f'S_Charge{i}',-20,False)
for n,t in (('Sword','sword'),('Staff','staff'),('Arrow','arrow')): go('hit_'+t,'S_Hit'+n,-17,True)
for n,t in (('Cut','blade'),('Bite','bite'),('Blunt','blunt'),('Pierce','arrow'),('Magic','magic')): go('mob_'+t,'S_Blow'+n,-19,True)
go('boss_slam','S_BossSlam',-12,True)
for n,name,t in (('critical','S_Critical',-13),('release_bow','S_ReleaseBow',-21),('release_staff','S_ReleaseStaff',-22),('level_up','S_UiLevelUp',-16),('revive','S_Revive',-17),('pick_up','S_UiPickUp',-22),('boss_appear','S_UiBossAppeared',-15),('click','S_UiClick',-26),('window','S_UiWindow',-24),('enchant_success','S_UiEnchantSuccess',-15),('enchant_failure','S_UiEnchantFailure',-15)):
    go(n,name,t,n not in('level_up','revive','boss_appear'))
for n in ('beast','soft','man','bone','stone','shell','spirit'): go('die_'+n,'S_Die'+n.capitalize(),-20,True)
for n,name,t,cut in (('die_player','S_DiePlayer',-16,True),('arrive','S_Arrive',-19,True),('recall','S_Recall',-24,False),('drink','S_Drink',-22,True),('ui_equip','S_UiEquip',-22,True),('ui_quest','S_UiQuest',-17,True),('ui_craft','S_UiCraft',-17,True)):
    if os.path.exists(os.path.join(HERE,n+'.wav')): go(n,name,t,cut)
for n in ('wood','ore','herb','anvil'): go('work_'+n,'S_Work'+n.capitalize(),-23,True)
