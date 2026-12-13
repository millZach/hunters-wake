"""Across the sound. The shell settlement is part of the distant coastline."""
from geometry import *
from headland import fir

SLATE=(4,'404845')
LIMB=(16,'756a54')
BRONZE=(6,'926943')
SHADE=(22,'171613')
EMBER=(7,'e79946')
CLADDING=(16,'4c4e48')


def spine(points, radius, mat=LIMB):
    for j in range(1,len(points)):
        tube(mat,points[j-1],points[j],radius,7,caps=False)


def canopy(x,y,z,r):
    # A fan roof with a recurved lip and radiating external ribs.
    pts=[];faces=[]
    for i in range(29):
        a=tau*i/28
        rib=[]
        for j in range(9):
            t=.008+.992*j/8
            f=r*t*(1+.12*cos(3*a))
            e=y+r*(.69-.74*t+.21*t**4+.065*sin(6*a)*t**2)
            p=V((x+f*cos(a),e,z+f*1.24*sin(a)))
            pts.append(p);rib.append(p)
            if j and i:
                k=len(pts)-1
                faces.append((k-10,k-9,k,k-1))
        if i%2==0:spine(rib[1:],.029*r)
    geom(CLADDING,pts,faces,True)
    spine(pts[8::9],.053*r)
    tube(SHADE,(x,y-r*.54,z),(x,y+r*.24,z),r*.64,15,.54*r)
    for i in range(-2,3):
        a=i*.41
        p=V((x+.65*cos(a)*r,y-.45*r,z+.65*sin(a)*r))
        tube(LIMB,p,p+V((0,.77*r,0)),.055*r,9,.031*r)
        tube(EMBER,p+V((.016*r,.48*r,0)),p+V((.016*r,.61*r,0)),.067*r,8,.047*r)


def causeway():
    set_group('ROOST')
    # All habitation remains beyond the playable quay.
    center=6.6
    for i in range(23):
        z=center+(i-11)*1.69
        scale=1.6+5.8*(.5+.5*sin(.42*i))+.82*cos(2*i)
        if abs(z-center)<7:scale=2.55
        ellipsoid(SLATE,(-46+rnd(-2,1),-.82,z),(7.3,scale+2.9,4.2),13,8,.19)
        if abs(z-center)>7 and i%2==1:
            canopy(-41.9,scale+1.34,z,1.72+rnd(-.28,.62))
        # Tall columns and wind-torn vegetation back the inhabited shelves.
        edge=min(1.,abs(z-center)/10)
        summit=17.3+2.61*cos(.74*i)+rnd(-2.4,2.3)
        x=-57.4+rnd(-1,1)
        ellipsoid((4,'39473d'),(x,-1.3,z),(8.2,summit+1.9,6.4),16,12,.127)
        for _ in range(4):
            fir(x+rnd(-2.6,1.6),summit-rnd(1.1,3.1),z+rnd(-1,1),rnd(3.4,8.23),True)
        if edge>.65:
            for _ in range(3):
                fir(-46+rnd(-1,1),scale+1.3,z+rnd(-.9,.9),rnd(2.5,5.7),True)
    # The nested entrance shells separate towards the ground.
    for side in (-1,1):
        rows=[]
        for i in range(21):
            t=i/20
            row=[]
            for j in range(15):
                u=j/14
                h=4.02+15.6*t+.39*sin(7.8*t)*u
                gap=(3.31-.03*t+.35*sin(t*5))*(1-t**2.16)+.29*t
                flare=(4.6+1.12*sin(3*pi*t))*(1-t**2.87)
                z=center+side*(gap+u*flare)
                x=-40.2+.7*sin(t*5.4)-(u**1.42)*4.1+1.6*sin(pi*u)*(1-t**2)
                x+=.28*sin(6*pi*u+.72*pi*t)*(1.-.92*t)
                row.append(V((x,h,z)))
            rows.append(row)
        panels=[];faces=[]
        for i,row in enumerate(rows):
            for j,p in enumerate(row):
                panels.append(p)
                if i and j:
                    k=len(panels)-1
                    faces.append((k-16,k-15,k,k-1))
        geom(CLADDING,panels,faces,True)
        # Carry the entrance into the cliff as a vaulted passage.
        wall=[];quads=[]
        for i,row in enumerate(rows):
            for j in range(12):
                t=j/11
                pt=row[0]+V((-t*13.9,0,-side*(.44*t+.075*sin(t*8*pi))))
                wall.append(pt)
                if j and i:
                    k=len(wall)-1
                    quads.append((k-13,k-12,k,k-1))
        geom((22,'231d1b'),wall,quads,True)
        for j in (1,3,5,7,9):
            spine(wall[j::12],.098,(6,'4f4034'))
        for j in range(14):
            p=rows[j][14]
            ellipsoid((4,'3c443e'),p+V((-5,-1.2,side*1.69)),(5.5,3.4,3.3),12,7,.17)
        for j in range(5):
            x=-43.4-1.29*j
            p=V((x,4.45,center+side*(2.76-.12*j)))
            tube(EMBER,p,p+V((-.62,3.86,0)),.064,7,.014)
        for j in (0,1,4,8,12,14):
            spine([row[j] for row in rows],.17 if j==0 else .084,BRONZE if j<2 else LIMB)
        for i in range(1,20,2):
            curve=[]
            for j in range(15):
                t=j/14
                point=rows[i][j].lerp(rows[min(i+2,20)][j],t)
                curve.append(point+V((.061,.09,0)))
            spine(curve,.10 if i<14 else .058,LIMB)
        for i in range(3):
            x=-41.5-i*1.55
            tube(BRONZE,(x,4.54,center+side*2.22),(x,8.7,center+side*1.88),.151,8,.068)
            tube(EMBER,(x,4.72,center+side*2.22),(x,5.42,center+side*2.17),.12,8,.085)
        support=V((-40.2,4.02,center+3.51*side))
        tube(SLATE,support,support+V((2.61,-6,side*1.73)),.59,14,1.43)
    box(SHADE,(-50.8,8.8,center),(.41,13.2,5.73))
    box(SLATE,(-47,3.87,center),(10.9,.69,6.78))
    for j in range(65):
        s=rng.choice([-1,1])
        z=center+s*rnd(3.4,19.5)
        x=-40.08+rnd(-1.15,2.15)
        size=rnd(.48,2.22)
        ellipsoid((4,'4c5044'),(x,.22,z),(size,2.14*size,.86*size),9,7,.2)
        if j%4==1:canopy(x-.3,2.31*size+.68,z,rnd(.77,1.58))
    for j in range(47):
        s=rng.choice([-1,1])
        z=center+s*rnd(3.2,19.3)
        x=-40.2+rnd(-1,1.4)
        for k in range(4):
            p=V((x+rnd(-.3,.4),rnd(2.6,5.21),z+rnd(-.3,.4)))
            tube((9,'657035'),p,p+V((.56,rnd(-2.6,-1.35),.037)),rnd(.027,.1),5,.012)
    # The span has fallen away nearest to the flooded complex.
    last={}
    for i in range(28):
        t=i/27
        x=-42+16*t
        y=4.25-2.82*t+.24*sin(pi*t)
        z=center+1.65*sin(pi*t)
        box(SLATE,(x,y,z),(.639,.35,3.33),-.18*cos(pi*t))
        for side in (-1,1):
            p=V((x,y+.21,z+side*1.69))
            if i:
                beam(LIMB,last[side],p,.21,.26)
            if i%3==0:
                tube(BRONZE,p,p+V((.1,.79,side*.04)),.083,8,.041)
                if i%9==0:ellipsoid(EMBER,p+V((.1,.81,side*.04)),(.066,.17,.066))
            if i%9==3:
                tube(SLATE,p,p+V((-1,-y-2,side*.69)),.24,11,.76)
            last[side]=p
    for j in range(4):
        t=j/3
        ellipsoid(SLATE,(-28.+2.76*t,-.83,center+1.65*t),(1.63,2.44-t,1.94),9,6,.19)
