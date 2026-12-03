#!/usr/bin/env python3
"""The figure's stride, worked out without the game: a line-for-line port of the leg part of
USGFigureComponent::Pose (Source/SGGameplay/Private/SGFigureComponent.cpp), run at a steady speed.
It answers what the constants there are chosen by: steps a second, how long a foot is down, whether
a planted foot slides, how far the legs must stretch, whether the sole dips into the floor, and
where the head goes. Keep it in step with the C++ when either changes; the measured check, from a
real run, is Tools/demo/gait_check.py.

    ~/.venvs/sgart/bin/python Tools/demo/gait_model.py        (needs numpy)

Columns: step and stance in cm; duty is the share of a leg's cycle spent on the ground (under 0.5
means both feet are off the ground between steps); contact in seconds; slip is the furthest a
planted toe moved in world space (the residue is the stand-to-stride blend settling); stretch is
the hip-to-ankle distance over the leg's length; sole is the lowest point of either foot above the
floor; head dz and x are the head's centre against standing height and the capsule's axis.
"""
import numpy as np, sys
GroundZ=-88.; HipZ=2.; HeadZ=68.; NeckZ=54.; HipHalf=10.; TH=43.; SH=43.
SlowSpeed=150.; FastSpeed=680.; SlowCadence=1.9; FastCadence=3.5; MinStep=70.; MaxStep=220.; MaxStance=80.; AnkleH=7.; ToeAhead=19.
MinBob=-0.8; MaxBob=3.; StrideHip=1.8; StrideBob=1.0; MaxLean=13.; MaxHipShift=14.
def smooth(a,b,x):
    if x<a: return 0.
    if x>=b: return 1.
    t=(x-a)/(b-a); return t*t*(3-2*t)
def interp(c,t,dt,sp): 
    d=t-c
    return t if d*d<1e-8 else c+d*min(max(dt*sp,0),1)
def rot(pitch,yaw):  # FRotator(pitch,yaw,0).RotateVector basis: returns function
    p=np.radians(pitch); y=np.radians(yaw)
    fx=np.array([np.cos(p)*np.cos(y), np.cos(p)*np.sin(y), np.sin(p)])
    fy=np.array([-np.sin(y), np.cos(y), 0.])
    fz=np.array([-np.sin(p)*np.cos(y), -np.sin(p)*np.sin(y), np.cos(p)])
    return lambda v: fx*v[0]+fy*v[1]+fz*v[2]
def hermite(p0,p1,m,u):
    return p0*(2*u**3-3*u*u+1)+m*(u**3-2*u*u+u)+p1*(-2*u**3+3*u*u)+m*(u**3-u*u)
def run(speed, travel_deg, dt, secs=6., walk=450., sprint=680., yawrate=0., floor=-90.):
    st=dict(cycle=0., gait=0., move=0., spr=0.)
    legs=[dict(planted=False,spent=False,plant=None,pyaw=0.,rel=np.zeros(2),relheel=0.,relyaw=0.) for _ in range(2)]
    pos=np.zeros(2); yaw=0.; t=0.
    out=dict(slip=0., stretch=1., sole=1e9, clampslip=0., headz=[], headx=[], steps=0, contact=[], frames=[])
    FloorZ=floor     # -90 on a flat floor; a stair leaves it at about -96, and -98 is as far as the legs follow
    tr=np.radians(travel_deg); Travel=np.array([np.cos(tr),np.sin(tr)])
    last=[None,None]; tstart=[None,None]
    while t<secs:
        # move the actor
        wy=np.radians(yaw); R=np.array([[np.cos(wy),-np.sin(wy)],[np.sin(wy),np.cos(wy)]])
        pos=pos+R@Travel*speed*dt; yaw+=yawrate*dt
        wy=np.radians(yaw); R=np.array([[np.cos(wy),-np.sin(wy)],[np.sin(wy),np.cos(wy)]])
        t+=dt
        st['move']=interp(st['move'],min(speed/walk,1),dt,10)
        st['spr']=interp(st['spr'],min(max((speed-walk)/(sprint-walk),0),1),dt,8)
        st['gait']=interp(st['gait'],smooth(30,90,speed),dt,10)
        FootDir=np.array([1.,0.])+Travel*0.8; FootDir/=np.linalg.norm(FootDir)
        d=float(FootDir@Travel); FootYaw=np.degrees(np.arctan2(FootDir[1],FootDir[0]))
        Cadence=SlowCadence+(FastCadence-SlowCadence)*min(max((speed-SlowSpeed)/(FastSpeed-SlowSpeed),0),1)
        Step=min(max(speed/Cadence,MinStep),MaxStep) if speed else MinStep
        Stance=min(MaxStance*(0.62+0.38*max(d,0)),1.2*Step)
        Duty=Stance/(2*Step)
        st['cycle']=(st['cycle']+speed*dt/(2*Step))%1.
        Lean=3+(4+10*st['spr'])*st['move']
        sp=np.clip(-Lean,-MaxLean,MaxLean)
        spine=rot(sp,0); Up=spine([0,0,1])
        HeadFwd=Up[0]*(HeadZ-HipZ-4)+spine([2,0,0])[0]
        HipShift=np.clip(-HeadFwd,-MaxHipShift,MaxHipShift)
        Rest=1.; Gait=st['gait']*Rest
        Hip=[];RA=[]
        for s in range(2):
            sg=-1 if s==0 else 1
            Thigh=Rest*(0.24 if s==0 else -0.06); Bend=0.12+Rest*0.16
            Sp=np.array([0,sg*(2+5*Rest),0.])
            H=np.array([HipShift,sg*HipHalf,HipZ]); Hip.append(H)
            K=H+(np.array([1,0,0])*np.sin(Thigh)-np.array([0,0,1])*np.cos(Thigh))*TH+Sp*0.5
            RA.append(K+(np.array([1,0,0])*np.sin(Thigh-Bend)-np.array([0,0,1])*np.cos(Thigh-Bend))*SH+Sp*0.5)
        low=min(RA[0][2],RA[1][2])
        RestDrop=np.clip((GroundZ+AnkleH)-low,MinBob,MaxBob)
        LegDrop=max(40,HipZ-low)
        StrideDrop=StrideHip-StrideBob*np.cos(2*np.pi*(2*st['cycle']-Duty))
        Drop=np.clip(RestDrop+(StrideDrop-RestDrop)*Gait,MinBob,MaxBob)+(HeadZ-HipZ-4)*(1-Up[2])
        RestStretch=1+((HipZ+Drop-(FloorZ+AnkleH))-LegDrop)/LegDrop
        Front=Stance*0.5+ToeAhead*d-15*max(d,0)
        HeelUpDeg=42*max(0,d)
        SwingH=min(max(4+0.055*speed,6),42)
        frame=[]
        for s in range(2):
            L=legs[s]; c=(st['cycle']+(0 if s==0 else .5))%1.
            HipXY=Hip[s][:2]; stance=c<Duty
            Toe=HipXY.copy(); Along=0.
            if Gait<0.05:
                L['planted']=False; L['spent']=False; L['rel']=HipXY+Travel*(Front-Stance); L['relheel']=HeelUpDeg; L['relyaw']=FootYaw
            elif not stance:
                if L['planted'] and tstart[s] is not None: out['contact'].append(t-tstart[s])
                L['planted']=False; L['spent']=False
            elif not L['planted'] and not L['spent']:
                Landed=HipXY+Travel*(Front-c/Duty*Stance)
                L['plant']=pos+R@Landed; L['pyaw']=yaw+FootYaw; L['planted']=True
                if st['gait']>0.99: out['steps']+=1
                tstart[s]=t; last[s]=None
            if L['planted']:
                Toe=R.T@(L['plant']-pos); Along=float((Toe-HipXY)@Travel); Across=float((Toe-HipXY)[0]*Travel[1]-(Toe-HipXY)[1]*Travel[0])
                if Along<Front-Stance-8 or Along>Front+8 or abs(Across)>14:
                    L['planted']=False; L['spent']=True; out['forced']=out.get('forced',0)+1
            lift=0.
            if L['planted']:
                heel=HeelUpDeg*smooth(8,max(9,Stance-Front),-Along); fy=((L['pyaw']-yaw+180)%360)-180
                L['rel']=Toe.copy(); L['relheel']=heel; L['relyaw']=fy
            else:
                u=0. if stance else (c-Duty)/(1-Duty)
                Landing=HipXY+Travel*Front; GS=Travel*-min(Stance*(1-Duty)/Duty,2.2*Stance)
                Toe=hermite(L['rel'],Landing,GS,u); lift=SwingH*np.sin(np.pi*u)
                heel=L['relheel']*(1-smooth(.1,.7,u))-8*smooth(.55,.85,u)*(1-smooth(.9,1.,u))
                fy=L['relyaw']+(FootYaw-L['relyaw'])*smooth(0,.6,u)
            fr=rot(-heel,fy)
            SA=np.array([Toe[0],Toe[1],FloorZ+lift])-fr([ToeAhead,0,-AnkleH])
            StA=np.array([RA[s][0],RA[s][1],Hip[s][2]+(RA[s][2]-Hip[s][2])*RestStretch+Drop])
            A=StA+(SA-StA)*Gait
            HJ=Hip[s]+np.array([0,0,Drop])
            dist=np.linalg.norm(A-HJ); reach=TH+SH-0.5
            ls=min(max(dist/reach,1),1.18)
            if st['gait']>0.999:
                out['stretch']=max(out['stretch'],dist/reach)
                if dist>reach*1.18: out['clampslip']=max(out['clampslip'],dist-reach*1.18)
                fr2=rot(-heel*Gait,fy*Gait)
                for pt in ([19.5,0,-7],[-7.5,0,-7],[19.5,5,-7],[-7.5,-5,-7]):
                    out['sole']=min(out['sole'],(A+fr2(pt))[2]-FloorZ)
                if L['planted']:
                    w=pos+R@(A+fr2([ToeAhead,0,-AnkleH]))[:2]
                    if last[s] is not None: out['slip']=max(out['slip'],np.linalg.norm(w-last[s]))
                    else: last[s]=w
            frame.append((L['planted'],A.copy(),heel))
        HipC=np.array([HipShift,0,HipZ+4+Drop]); Neck=HipC+Up*(NeckZ-HipZ-4); Head=Neck+Up*(HeadZ-NeckZ)+spine([2,0,0])
        if st['gait']>0.999 or speed==0: out['headz'].append(Head[2]); out['headx'].append(Head[0])
        out['frames'].append(frame)
    out['cadence']=speed/Step; out['step']=Step; out['stance']=Stance; out['duty']=Duty
    return out
stand=run(0,0,1/45.,1.)
hz0=stand['headz'][-1]; hx0=stand['headx'][-1]
print("standing head: x=%.2f z=%.2f"%(hx0,hz0))
print("%-28s %6s %6s %5s %7s %8s %8s %7s %7s %12s %10s"%("case","step","stance","duty","steps/s","contact","slip cm","stretch","sole cm","head dz cm","head x cm"))
for name,sp,deg,dt,yr in [("stroll 150 fwd",150,0,1/45.,0),("aimed walk 270 fwd",270,0,1/45.,0),("walk 450 fwd 45fps",450,0,1/45.,0),("walk 450 fwd 144fps",450,0,1/144.,0),("walk 450 fwd 20fps",450,0,1/20.,0),
    ("sprint 680 fwd",680,0,1/45.,0),("strafe right 450",450,90,1/45.,0),("strafe left 450",450,-90,1/45.,0),("backpedal 450",450,180,1/45.,0),("diag fwd-right 450",450,45,1/45.,0),("diag back-left 450",450,-135,1/45.,0),
    ("walk 450, turning 90 deg/s",450,0,1/45.,90),("sprint, turning 180 deg/s",680,0,1/45.,180),
    ("walk 450 on a stair (-96.4)",450,0,1/45.,-96.4),("sprint, floor at -98",680,0,1/45.,-98.)]:
    o=run(sp,deg,dt,floor=yr) if yr<0 else run(sp,deg,dt,yawrate=yr)
    hz=np.array(o['headz'])-hz0; hx=np.array(o['headx'])
    ct=np.median(o['contact']) if o['contact'] else 0
    print("%-28s %6.1f %6.1f %5.2f %7.2f %8.3f %8.4f %7.3f %7.2f %+5.1f..%+5.1f %4.1f..%4.1f  forced=%d over=%.1f"%(name,o['step'],o['stance'],o['duty'],o['cadence'],ct,o['slip'],o['stretch'],o['sole'],hz.min(),hz.max(),hx.min(),hx.max(),o.get('forced',0),o['clampslip']))
