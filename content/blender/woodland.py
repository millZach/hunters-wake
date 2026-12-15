"""Coastal evergreen stands. Each reduction keeps the same crown and wind bend."""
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


def evergreen(species,level):
    seq=('FIR','CEDAR','PINE','SNAG')[species]
    up=V((0,1,0))
    cedar=species==1
    snag=species==3
    bark=(5,('4a3c34','46392c','574834','706660')[species])
    colors=(('2e4938','2b4132','3d5236'),('3a4929','475b31','344529'),('263e38','1f382b','364635'))[species%3]
    height=(16.3,19.6,16.7,9.6)[species]
    radius=(.292,.369,.292,.25)[species]
    spread=(3.4,4.1,3.63,1.81)[species]
    base=(.236,.271,.401,.23)[species]
    rng=Random(22107+species*617)
    lean=rng.uniform(-1.12,1.29)
    def axis(t):
        return V((lean*t*t+.19*sin(6*t)*t,height*t,.34*t+.23*t*sin(3.6*t)))
    def width(t):
        return radius*(1-.939*max(t,0)**1.3+.636*math.exp(-abs(t)*31))
    set_group(f'{seq}{level}B')
    knots=((-1.5,-.11,.14,.36,.65,1.,1.5,2.,3.,4.,6.,9.),(-1.41,.6,3.,7.),(-1.53,5.))[level]
    rings=[y/height for y in knots if y<height*.85]+[.822,.948,1.]
    strand(bark,[axis(t) for t in rings],[width(t) for t in rings],(13,7,4)[level])
    if level==0:
        # Live root flares and the torn stubs of older branches. Moss
        # follows the high side of each large root into the soil.
        sub=Random(417+41*species)
        for j in range(9):
            a=j*2.4+sub.uniform(-.3,.3)
            d=V((sin(a),0,cos(a)))
            s=V((-d.z,0,d.x))
            z=radius*sub.uniform(2.7,5.3)
            points=[axis(.019),d*radius*.76+up*.31,
                    d*radius*1.54+s*.073+up*.133,d*z*.68+up*.013+s*.077,
                    d*z+s*.113-up*.208,d*z*1.16-up*.562]
            strand(bark,points,[radius*k for k in (.81,.599,.53,.311,.217,.066)],8)
            strand((15,'575936'),[p+up*radius*k for p,k in zip(points[1:5],(.45,.473,.285,.17))],
                   [radius*t for t in (.135,.159,.158,.055)],6)
        for j in range(26):
            t=sub.uniform(.034,.319)
            a=j*2.441
            p=axis(t);d=V((sin(a),sub.uniform(-.51,.76),cos(a)))
            tube(bark,p,p+d*sub.uniform(.229,.791),sub.uniform(.022,.056),6,.008)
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
            if level==2 and ((layer+j)%2):continue
            if level==0 or (level==1 and layer%2==0) or snag:
                set_group(f'{seq}{level}B')
                r=(.029 if not snag else .047)*(.38+.62*(1-h))
                if level==0:
                    strand(bark,[begin,mid,tip],[r*1.22,r*.72,.0056],5)
                else:tube(bark,begin,tip,r,3,.004,caps=False)
            if snag:continue
            set_group(f'{seq}{level}N')
            width=(up*(.296 if not cedar else .341)+s*(.24*sin(a*3)+.06))*(length+.62)
            if level:
                # Distant trees merge the bough into two projections. Only
                # use compact branchlets at eye level in the close model.
                sprig(begin,end,width*(1.74 if level==2 else 1.08),tint,j&1)
                if level==1 or (layer+j)%4==0:
                    sprig(begin,tip+d*length*.27,(s*.467+up*.069)*(length+.45),tint,layer%2)
                continue
            if cedar and layer<8 and (layer+j)%3==1:
                # Strands of old man's beard hang from the lower, shadier
                # boughs. Small forked tips keep the fringe irregular.
                lich=Random(214+213*layer+1144*j)
                set_group(f'{seq}{level}B')
                for k in range(7):
                    root=mid.lerp(tip,.11+.041*k)
                    amount=lich.uniform(.23,1.45)*(1.-.21*h)
                    strand_points=[root+amount*(up*(-v)+s*(.033*sin(v*13.7+k)+.113*v)+d*.025*sin(6*v)) for v in (0,.23,.52,.77,1.)]
                    strand((15,lich.choice(('8d9b41','717832','696a2e'))),strand_points,[.015,.019,.014,.009,.002],4)
                    if k%2==0:
                        a=strand_points[1]+s*.003
                        strand((15,'899050'),[a,a+.12*s-.237*up,a+.123*s-.45*up],[.013,.011,.002],4)
                set_group(f'{seq}{level}N')
            if h>.34:
                sprig(begin,end,width*.73,tint,j&1)
            else:
                for k,(p,q) in enumerate(((begin,mid),(mid,tip),(tip,end))):
                    sprig(p,q,width*(.415-.089*k),tint,k%2)
                    sprig(p,q,(s*.228+up*.065)*(q-p).length,tint,(k+layer)%2)
            local=Random(20091*layer+67*j+species*208)
            for b in (-1,1):
                for branch,t in enumerate((.19,.366,.532,.692,.808,.96)):
                    start=begin.lerp(mid,t*2) if t<.5 else mid.lerp(tip,t*2-1)
                    run=(.552-.291*t)*length*local.uniform(.67,1.39)
                    hanging=local.uniform(.12,.48) if cedar else local.uniform(-.24,.196)
                    q=start+run*(d*local.uniform(.628,1.)+s*b*local.uniform(.53,.884)+up*(sag*.61-hanging))
                    span=(up*local.uniform(.16,.291)+s*b*.185)*(run+.279)
                    sprig(start,q,span,tint,branch%2)
                    if branch%2==1:
                        sprig(start,q+up*run*.17,(s*b*.27+up*.117)*(run+.57),colors[1],b>0)
                        if layer<8 and length>1.51:
                            set_group(f'{seq}{level}B')
                            tube(bark,start,q,.011,3,.0021,caps=False)
                            set_group(f'{seq}{level}N')
    if not snag:
        set_group(f'{seq}{level}N')
        for j in range(3):
            a=j*1.045
            sprig(axis(.841),axis(1.024),V((cos(a),0,sin(a)))*.812,colors[2],j==1)


def meadow():
    rng=Random(71660)
    set_group("TUFT")
    for i in range(74):
        a=rng.uniform(-pi,pi)
        d=V((cos(a),0,sin(a)))
        start=d*rng.uniform(.01,.66)
        start.y=-.118
        wind=rng.uniform(.098,.34);height=rng.uniform(.24,.491)
        q=start+d*wind*.37+V((0,height*.72+.082,0))
        tip=start+d*wind+V((.041,height+.074,0))
        side=V((-d.z,0,d.x))*rng.uniform(.007,.025)
        geom((15,rng.choice(('83823e','697641','627234','99814b'))),
             [start-side,start+side,q+side*.69,q-side*.69,tip],[(0,1,2,3),(3,2,4)])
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
