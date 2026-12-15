"""Coastal evergreens with permanent boughs and two layers of fine growth."""
import math
from math import pi, tau, sin, cos
from pathlib import Path
from random import Random
import bpy
from mathutils import Vector as V, Matrix
import geometry as g
from geometry import geom, tube, strand, set_group


def sprig(a,b,width,shade,turn):
    u,v=(.014,.232) if turn else (.232,.014)
    geom((32,shade),[a-width,a+width,b+width*.59,b-width*.59],[(0,1,2,3)],
         uv=[(u,.445),(v,.445),(v,.031),(u,.031)])


def bough(a,b,width,shade,turn):
    # Full bough from the lower-right of the atlas. The smaller sprays
    # still use individual scanned tips from the upper-left.
    lo,hi=(.53125,.96875) if turn else (.96875,.53125)
    geom((32,shade),[a-width,a+width,b+width*.64,b-width*.64],[(0,1,2,3)],
         uv=[(.296875,lo),(.296875,hi),(.96875,hi),(.96875,lo)])


def old_growth(bark,axis,width,radius,height,rings,species,level):
    """A buttressed bole with flutes continuous to the large surface roots."""
    up=V((0,1,0))
    rng=Random(471811+species*221)
    count=(6,8,5,4)[species]
    phase=rng.uniform(0,tau)
    lobes=[]
    for j in range(count):
        a=phase+tau*(j+rng.uniform(-.26,.26))/count
        lobes.append((a,rng.uniform(.43,1.02),rng.uniform(.17,.32),
                      rng.uniform(-.71,.71),rng.uniform(.69,1.39)))
    pts=[];faces=[]
    # Keep the same flutes and angular samples on each reduction.
    turns=(36,12,6)[level]
    for layer,t in enumerate(rings):
        y=max(0.,height*t)
        foot=math.exp(-y*1.9)
        for j in range(turns):
            a=tau*j/turns
            d=V((cos(a),0,sin(a)))
            ripple=.03*sin(7*a+.63*y)+.022*cos(12*a+.23*y)+.047*cos(3*a+.53*t)
            relief=0.
            for angle,strength,spread,drift,rise in lobes:
                da=a-angle-.117*drift*min(y,3.)
                fold=math.exp((cos(da)-1.)/(spread*spread))
                relief+=strength*fold*math.exp(-y/(.38*rise))
            r=width(t)*(1.+ripple-.183*foot+.42*relief)
            pts.append(axis(t)+d*r)
            if layer:
                b=(layer-1)*turns+j
                c=(layer-1)*turns+(j+1)%turns
                faces.append((b,b+turns,c+turns,c))
    geom(bark,pts,faces,True)
    if level==2:return

    # The ridge comes out of a flute in the trunk, bends around a stone
    # and divides into thinner laterals before it disappears underground.
    for a,strength,spread,drift,rise in lobes:
        d=V((cos(a),0,sin(a)));s=V((-d.z,0,d.x))
        length=radius*rng.uniform(3.2,6.16)*(.63+.47*strength)
        breadth=radius*strength
        bend=rng.uniform(.058,.186)
        base=rng.uniform(-.049,.029)
        def run(u):
            return d*(radius*.68+length*u)+s*(drift*length*u*u+
                bend*(sin(u*7.+drift)-sin(drift))*u)
        cross=((0,.937,.39,.64),(.04,.624,.55,.72),(.106,.37,.66,.71),
               (.16,.244,.682,.74),(.28,.098,.571,.72),(.41,.05,.459,.562),
               (.53,.047,.39,.499),(.65,.02,.32,.445),(.79,-.022,.276,.319),
               (.91,-.035,.188,.255),(1.,-.116,.131,.194),(1.085,-.26,.047,.069))
        if level:cross=cross[::3]+cross[-1:]
        ridge=[];faces=[];sections=5 if level else 10
        for k,(u,h,w,thick) in enumerate(cross):
            center=run(u)+up*(h*(.63+.47*rise)+base+.024*sin(14*u))
            along=(run(u+.015)-run(u-.015)).normalized()
            side=V((-along.z,0,along.x))
            for j in range(sections):
                theta=tau*j/sections
                scale=breadth*(1.+.12*cos(theta*3.+u*2.34)+.07*sin(theta*5.+u*11.))
                ridge.append(center+scale*(side*cos(theta)*w+up*sin(theta)*thick))
                if k:
                    i=(k-1)*sections+j
                    q=(k-1)*sections+(j+1)%sections
                    faces.append((i,i+sections,q+sections,q))
        geom(bark,ridge,faces,True)
        for j in range(3):
            u=rng.uniform(.32,.69)
            angle=rng.choice((-1,1))*rng.uniform(.45,.96)
            step=length*rng.uniform(.21,.41)
            tangent=d*cos(angle)+s*sin(angle)
            fork=run(u)
            path=[fork+up*.031,fork+tangent*step*.36+up*.044,
                  fork+tangent*step*.61+d*.064-up*.01,
                  fork+tangent*step*.78+d*.143-up*.042,
                  fork+tangent*step*.91+d*.18-up*.129]
            if not level:strand(bark,path,[breadth*r for r in (.244,.185,.143,.078,.019)],6)


def evergreen(species,level):
    seq=('FIR','CEDAR','PINE','SNAG')[species]
    up=V((0,1,0))
    cedar=species==1
    snag=species==3
    bark=(5,('4a3c34','46392c','574834','706660')[species])
    colors=(('2e4938','2b4132','3d5236'),('3a4929','475b31','344529'),('263e38','1f382b','364635'))[species%3]
    height=(21.6,24.9,22.1,12.1)[species]
    radius=(.292,.369,.292,.25)[species]
    spread=(3.4,4.1,3.63,1.81)[species]
    base=(.214,.227,.348,.194)[species]
    rng=Random(22107+species*617)
    lean=rng.uniform(-1.12,1.29)
    def axis(t):
        return V((lean*t*t+.19*sin(6*t)*t,height*t,.34*t+.23*t*sin(3.6*t)))
    def width(t):
        return radius*(1-.939*max(t,0)**1.3+.636*math.exp(-abs(t)*31))
    set_group(f'{seq}{level}B')
    knots=((-1.5,-.11,.14,.36,.65,1.,1.5,2.,3.,4.,6.,9.),(-1.5,.14,.65,2.,4.,9.),(-1.5,.65,9.))[level]
    rings=[y/height for y in knots if y<height*.8]+([.822,1.] if level==2 else [.822,.948,1.])
    old_growth(bark,axis,width,radius,height,rings,species,level)
    if level<2:
        sub=Random(417+41*species)
        for j in range(16):
            t=sub.uniform(.076,.319)
            a=j*2.441
            p=axis(t);d=V((sin(a),sub.uniform(-.51,.76),cos(a)))
            end=p+d*sub.uniform(.229,.791)
            tube(bark,p,end,sub.uniform(.022,.056),3 if level else 6,.008,caps=not level)
    if not level:
        for j in range(35):
            a=tau*j/35
            d=V((sin(a),0,cos(a)))
            t0=sub.uniform(.009,.249)
            line=[axis(t)+d*width(t)*.979 for t in (t0,t0+.043,t0+.085,t0+.135,t0+.161)]
            strand((5,'473c30'),line,[.013,.018,.015,.013,.003],4)
    n=(15,16,12,7)[species]
    # Re-use the same random draws at all three levels of detail.
    for layer in range(n):
        h=layer/(n-1)
        at=base+(.984-base)*h
        arms=6 if not snag else 3
        for j in range(arms):
            a=(j+rng.uniform(-.18,.18))*tau/arms+layer*2.38
            if rng.random()<( .09 if layer>2 else .23):continue
            d=V((cos(a),0,sin(a)));s=V((-d.z,0,d.x))
            length=spread*(1.-.916*h**(1.49 if species==2 else .923))*rng.uniform(.63,1.17)
            if cedar:length*=.868+.348*cos(a-1.47)
            if snag:length*=.8
            begin=axis(at+rng.uniform(-.011,.011))
            sag=rng.uniform(-.37,-.136)+h*.35
            mid=begin+length*(d*.51+up*(sag*.62-.092)+s*rng.uniform(-.082,.102))
            tip=begin+length*(d+up*sag)
            end=tip+length*(.194*d+up*(.158+.103*h))
            tint=colors[rng.randrange(3)]
            if level<2 or snag:
                set_group(f'{seq}{level}B')
                r=(.029 if not snag else .047)*(.38+.62*(1-h))
                if level==0 or (level==1 and layer<5):
                    strand(bark,[begin,mid,tip],[r*1.22,r*.72,.0056],3 if level else 5)
                elif snag:
                    tube(bark,begin,tip,r,3,.004,caps=False)
            if snag:continue
            set_group(f'{seq}{level}N')
            # The N meshes are additive. Every branch has a permanent fan
            # in 2N. It carries the skyline, the main shadow and the gaps.
            # 1N adds lateral sprays, 0N the finer tips on the same stems.
            if level==2:
                droop=.342 if cedar else .291
                width=(up*droop+s*(.249*sin(a*3)+.088))*(length+.51)
                bough(begin,end,width,tint,j&1)
                continue
            if level==1:
                # Three lateral growths catch the sky when the main
                # bough is edge on. Keep the gaps between them.
                side=1 if (j+layer)%2 else -1
                twig=Random(901*layer+5151*j+species*97)
                for hand in (-1,1):
                    for k,t in enumerate((.28,.676)):
                        if k and hand==side:continue
                        root=begin.lerp(mid,t*2) if t<.5 else mid.lerp(tip,t*2-1)
                        run=length*(.727-.322*t)*twig.uniform(.85,1.16)
                        v=d*.717+hand*s*twig.uniform(.46,.734)
                        slope=sag*.571-twig.uniform(.033,.37 if cedar else .19)
                        reach=root+run*(v+up*slope)
                        span=(up*.232+hand*s*(.243-.464*k))*(run+.197)
                        sprig(root,reach,span,tint,(j+k)%2)
                continue
            if cedar and layer<8 and (layer+j)%3==1:
                # Hanging lichen belongs to the fine foliage. Its fringes
                # taper with the other sprays instead of arriving with bark.
                lich=Random(214+213*layer+1144*j)
                for k in range(7):
                    root=mid.lerp(tip,.11+.041*k)
                    amount=lich.uniform(.23,1.45)*(1.-.21*h)
                    bend=root+amount*(s*(.04+.057*sin(k))-.53*up+d*.018)
                    end=root+amount*(s*(.12+.061*cos(k))-up-d*.021)
                    shade=lich.choice(('8d9b41','717832','696a2e'))
                    span=.051*(d*cos(2.4*k)+s*sin(2.4*k))
                    sprig(root,bend,span,shade,k&1)
                    sprig(bend,end,.77*span,shade,k&1)
                    if k%2==0:
                        sprig(bend,bend+.12*s-.39*up,.032*d,'899050',k%4==0)
            local=Random(20091*layer+67*j+species*208)
            for b in (-1,1):
                for branch,t in enumerate((.19,.366,.532,.692,.808,.96)):
                    start=begin.lerp(mid,t*2) if t<.5 else mid.lerp(tip,t*2-1)
                    run=(.552-.291*t)*length*local.uniform(.67,1.39)
                    hanging=local.uniform(.12,.48) if cedar else local.uniform(-.24,.196)
                    q=start+run*(d*local.uniform(.628,1.)+s*b*local.uniform(.53,.884)+up*(sag*.61-hanging))
                    span=(up*local.uniform(.12,.229)+s*b*.146)*(run+.195)
                    sprig(start,q,span,tint,branch%2)
                    if branch%2==1:
                        sprig(start,q+up*run*.17,(s*b*.176+up*.093)*(run+.245),colors[1],b>0)
                        if layer<8 and length>1.51:
                            set_group(f'{seq}{level}B')
                            tube(bark,start,q,.011,3,.0021,caps=False)
                            set_group(f'{seq}{level}N')
    if not snag and level==2:
        set_group(f'{seq}{level}N')
        for j in range(3):
            a=j*1.045
            sprig(axis(.841),axis(1.024),V((cos(a),0,sin(a)))*.812,colors[2],j==1)


def meadow():
    rng=Random(71660)
    set_group("TUFT")
    up=V((0,1,0))
    # Tufts are several overlapping rosettes. Each blade stays planted at
    # the pale sheath, twists in the wind and curls down under its own weight.
    for clump in range(7):
        center=rng.uniform(-pi,pi)
        crown=V((cos(center),0,sin(center)))*rng.uniform(.03,.58)
        size=rng.uniform(.18,.49)
        tint=rng.choice(('727732','777844','4c693e','406138','687438','948245'))
        for leaf in range(11):
            a=leaf*2.4+center+rng.uniform(-.33,.33)
            d=V((cos(a),0,sin(a)));s=V((-d.z,0,d.x))
            curl=(leaf+rng.random())/11
            start=crown+d*(.018+.096*curl)-up*.064
            h=size*rng.uniform(.54,1.09)
            length=h*(.216+curl*.97)
            lean=rng.uniform(-.31,.32)
            width=rng.uniform(.004,.014)
            points=[];uv=[]
            for t,w in ((0.,.64),(.384,1.),(.76,.465),(1.,.0)):
                p=start+d*length*t**1.64+s*lean*h*t*t+up*(.054+h*(1.88*t-(.60+.81*curl)*t*t))
                if w:
                    side=(s+.34*t*d+(.13+lean)*t*up)*width*w
                    points.extend((p-side,p+side))
                    uv.extend(((0.,t),(1.,t)))
                else:
                    points.append(p)
                    uv.append((.5,1.))
            geom((12,tint),points,[(0,1,3,2),(2,3,5,4),(4,5,6)],True,uv)
    rng=Random(55109)
    set_group("LITTER")
    for i in range(16):
        a=rng.uniform(-pi,pi);p=V((sin(a),0,cos(a)))*rng.uniform(0.,.51)
        h=rng.uniform(.013,.063)
        g.ellipsoid((4,rng.choice(('514840','373833','706759'))),p,(h*1.31,h*.62,h),7,4,noise=.13)


    # Small twigs, fallen bark and flattened late-season leaves.
    # Only drawn at close range. Vary the direction inside each patch.
    for i in range(28):
        a=rng.uniform(-pi,pi)
        b=rng.uniform(-pi,pi)
        d=V((cos(a),0,sin(a)));s=V((-d.z,0,d.x));up=V((0,1,0))
        p=V((sin(b),.013,cos(b)))*rng.uniform(.18,1.123)
        l=rng.uniform(.058,.21);w=l*rng.uniform(.16,.39)
        shade=(15,rng.choice(('9a7540','89643a','684536','624b26','848443','746535')))
        geom(shade,[p-d*l*.72,p+s*w+up*.013,p+up*.021,p-s*w+up*.002,p+d*l+up*.026],
             [(0,1,2),(0,2,3),(1,4,2),(2,4,3)])
    for i in range(3):
        a=1.76*i+.872
        q=V((cos(a),-.048,sin(a)))
        p=q*.25
        strand((5,'4d3726'),[p,q*.535+V((.03,.092,0)),q*1.04],[.016,.011,.006],4)


def sword_fern(i):
    """Fold a glistening blade along both sides of a curved central rib.
    Each chart uses one complete frond on the fern_02 scan."""
    set_group(f'BRACKEN{i}_fronds')
    rng=Random(734171+237*i)
    up=V((0,1,0))
    for j in range(17):
        a=j*2.4+rng.uniform(-.32,.32)
        d=V((cos(a),0,sin(a)));s=V((-d.z,0,d.x))
        layer=(j+rng.random())/17
        width=rng.uniform(.076,.137)*(.8+.38*layer)
        true_length=rng.uniform(.75,1.36)*(.47+.67*layer)
        height=rng.uniform(.46,.82)
        twist=rng.uniform(-.6,.6)
        shade=rng.choice(('395431','526835','3a5739','485835'))
        u,l,r,base,end=(.166,.081,.248,.957,.097) if j%2 else (.39,.309,.47,.785,.017)
        points=[];uv=[];faces=[]
        for k in range(9):
            t=k/8.
            p=(.047+true_length*t**1.28)*d+s*twist*.156*sin(4.*t)*t
            p.y=height*(1.84*t-(.7+layer*.94)*t*t)-.045
            mid=len(points)+1
            across=width*(s+up*(twist*t+.057*sin(a+6.*t)))
            valley=up*width*(.13+.117*sin(a+2.1*t))
            points.extend((p-across+valley,p,p+across+valley))
            v=base+(end-base)*t
            uv.extend(((l,v),(u,v),(r,v)))
            if k:
                faces.extend(((mid-4,mid-1,mid,mid-3),(mid-3,mid,mid+1,mid-2)))
        geom((44,shade),points,faces,True,uv)


def undergrowth():
    src=Path(__file__).resolve().parent/'parts'/'tidelands.glb'
    bpy.ops.import_scene.gltf(filepath=str(src),merge_vertices=True)
    library={}
    for ob in list(bpy.context.selected_objects):
        code=(43,'838883') if ob.name=='coast_rocks_05' else (
            (44,'536d38') if ob.name.startswith('fern') else (45,'66713d'))
        ob.data.materials.clear()
        ob.data.materials.append(g.material(code))
        library[ob.name]=ob.data
        bpy.data.objects.remove(ob,do_unlink=True)
    def add(pre,key,p,scale,yaw,roll=0):
        ob=bpy.data.objects.new(pre,library[key])
        bpy.context.collection.objects.link(ob)
        ob.matrix_world=(Matrix.Translation(g.blender(p)) @ Matrix.Rotation(yaw,4,'Z') @
                         Matrix.Rotation(roll,4,'X') @ Matrix.Diagonal((*scale,1.)))
    for i in range(2):
        sword_fern(i)
        add(f'BRACKEN{i}_a','fern_02_'+('b','c')[i],(0,-.09,0),(2.21,2.36,2.55),i*2.41)
        for j in range(3):
            a=2.4*j+i*.76
            add(f'BRACKEN{i}_b','fern_02_'+('a','d')[i],(.35*sin(a),-.099,.41*cos(a)),(1.54,1.55,1.67),a,.08)
        for j in range(7):
            a=2.4*j+i*.76
            add(f'BRUSH{i}_a','shrub_03_'+'abcd'[(j+i)%4],(.24*sin(a),-.104,.24*cos(a)),
                (3.43,3.46,3.82-.115*j),a+.013*j,.047+.077*j)
    add('SHIST_a','coast_rocks_05',(0,-.041,0),(.687,.712,1.06),.07)
    set_group('SHISTF')
    from coast import basalt
    basalt((0,.18,0),(1.096,1.11,.98),3463,True)


def build():
    undergrowth()
    meadow()
    for i in range(4):
        for level in range(3):evergreen(i,level)
