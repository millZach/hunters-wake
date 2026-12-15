"""Portable shelter grown along the same open apron as the canvas camp.

All points are engine metres. The amber seed shares the camp light socket.
The rear partition and three footholds match the common camp footprint.
"""
from math import cos, sin, pi, tau, exp
from random import Random
from mathutils import Vector as V
import geometry as g

SHELL=(29,'40484a')
RIB=(29,'665e50')
EDGE=(30,'c6aa83')
VEIN=(30,'8a7759')
ONYX=(29,'252728')
TISSUE=(31,'8e4525')
FILM=(31,'cc803b')
SEED=(7,'ffb652')
CREAM=(7,'ffe19a')
CORD=(29,'39332c')
PEARL=(30,'bdd1b9')
UP=V((0,1,0))


def mesh(mat,fn,n,m,flip=False):
    verts=[fn(i/n,j/m) for j in range(m+1) for i in range(n+1)]
    faces=[]
    for j in range(m):
        for i in range(n):
            a=j*(n+1)+i
            q=(a,a+1,a+n+2,a+n+1)
            faces.append(q[::-1] if flip else q)
    g.geom(mat,verts,faces,True)


def line(mat,fn,r,steps=24,sides=7):
    ts=[i/steps for i in range(steps+1)]
    g.strand(mat,[fn(t) for t in ts],[r(t) for t in ts] if callable(r) else r,sides)


def roof(u,v):
    # The hinge is tucked down into the partition. Each iridescent
    # valve opens towards the path with a slightly different free rim.
    a=(u-.5)*2.
    x=a*(2.06+.28*v+.062*sin(pi*v))
    angle=pi*(9*u+.08*v)
    scute=sin(angle)**2
    seam=.052*scute+.006*sin(11*angle+.81*v)
    y=1.53+.98*v+.601*sin(v*pi*.83)+(.077+.165*v)*cos(2.71*a+.34)
    y-=.089*cos(5.87*a-.875*v)*v+.046*a
    y+=seam*(.45+.55*v)
    z=1.42*(1.-v)-v*(1.46+.299*(1.-a*a)+.123*cos(a*6.)+.11*scute)
    z+=.11*(1.-a*a)*sin(v*pi)
    return V((x,y,z))


def canopy(rng):
    mesh(SHELL,roof,126,26)
    mesh(RIB,lambda u,v:roof(u,v)-UP*.049,99,20,True)
    for v in (0.,1.):
        mesh(EDGE,lambda u,t:roof(u,v)-UP*(.053*t),126,2,v==0.)
        line(EDGE,lambda u:roof(u,v)-UP*.021,.046,130,9)
    for u in (0.,1.):
        line(EDGE,lambda t:roof(u,t)-UP*.021,.045,39,8)
    for i in range(10):
        u=i/9
        line(RIB,lambda t:roof(u,t)+UP*.014,lambda t:.063-.037*t,43,8)
        line(VEIN,lambda t:roof(u,t)+UP*(.071-.029*t),.008,36,5)
        line(ONYX,lambda t:roof(u,t)-UP*.051,lambda t:.068-.029*t,32)
        line(EDGE,lambda t:roof(u,t)-UP*(.111-.033*t),.009,33,5)
        p=roof(u,1.)
        g.ellipsoid(VEIN,p,(.068,.055,.070),15,8)
        for side in (-1,1):
            for k in range(3):
                start=.14+.234*k
                def growth(t):
                    v=start+t*.26
                    return roof(max(0.,min(1.,u+side*t*t*.049)),v)-UP*.05
                line(VEIN,growth,lambda t:.018*(1.05-.93*t),10,5)
    for _ in range(45):
        u=rng.uniform(.012,.994)
        p=roof(u,1.)-UP*.053
        w=rng.uniform(.005,.021)
        g.ellipsoid(ONYX,p,(w,w*.49,w*.88),7,4)


def rear(u,v):
    x=(2*u-1)*(2.11-.10*v)
    flute=sin(10*pi*u+.47*v)
    depth=.87+.082*flute**2+.19*v*v+.183*v+.054*cos(3*pi*u)
    return V((x,-.078+v*(1.864-.16*abs(x/2.1)),depth))


def wall():
    mesh(ONYX,rear,81,21,True)
    mesh(SHELL,lambda u,v:rear(u,v)+V((0,0,.136)),81,21)
    for i in range(11):
        line(RIB,lambda t:rear(i/10,t),lambda t:.103+.027*cos(7*t+i),24)
    # Translucent panels have a scalloped opening, a central flesh rib
    # and the same fan construction as the distant cliff settlement.
    for index,mid in enumerate((-1.206,.863)):
        def screen(u,t):
            a=2*u-1.
            width=.80 if not index else 1.08
            y=.208+t*(1.572-.27*a*a)
            x=mid+a*width*(.419+.581*t)
            return V((x,y,.776+.225*t*t+.124*a*a-.081*sin(pi*t)+.014*sin(u*52.)))
        mesh(TISSUE,screen,46,17,True)
        for j in range(8):
            start=j/7
            line(RIB,lambda t:screen(start,t),lambda t:.026+.058*(1.-t)**2,18,7)
            line(VEIN,lambda t:screen(start,t)+V((0,0,-.029)),.007,16,5)
        for t in (0.,1.):
            line(RIB,lambda u:screen(u,t),.051,29,8)
    for j in range(10):
        u=(j+.45)/10
        base=rear(u,.0);tip=rear(u,.40+.068*sin(j))
        line(ONYX,lambda t:base.lerp(tip,t),lambda t:.206*(1.-t**2*.46),8,9)
        line(RIB,lambda t:base.lerp(tip,t)+V((0,0,-.176*(1.-t**2*.46))),.039,9)


def anchor(x,z,h,u):
    # Branch from a single salt-worn root into the canopy ribs.
    pt=V((x,-.106,z))
    top=roof(u,(1.41-z)/(1.49+1.43))
    for j in range(6):
        a=tau*j/6
        start=pt+V((.121*cos(a),-.07,.116*sin(a)))
        joint=V((x+.075*cos(a),h*.74,z+.055*sin(a)))
        finish=roof(max(0.,min(1.,u+.058*cos(a))),min(.982,max(.01,(1.41-z)/2.96+.102*sin(a))))
        curve=[start,start.lerp(joint,.182)+V((.016*cos(a),0,.021*sin(a))),
               joint.lerp(start,.5),joint,joint.lerp(finish,.48)-UP*.065,finish]
        g.strand(ONYX if j%2 else RIB,curve,[.097,.065,.062,.061,.06,.037],9)
        g.strand(VEIN,[p+V((.055*cos(a),0,.064*sin(a))) for p in curve],
                 [.023,.015,.008,.011,.012,.006],6)
    g.tube(SHELL,pt,top,.118,12,.078)
    for k in range(6):
        a=k*2.4
        base=pt+UP*(.56+.073*cos(a))
        d=V((cos(a),0,sin(a)))
        g.strand(RIB,[base,base-UP*.19+d*.11,pt+UP*.137+d*.21,pt+d*.434],
                 [.04,.062,.064,.007],8)
    for k in range(3):
        y=1.02+k*.041
        line(EDGE,lambda t:V((x+.142*cos(t*tau),y+.009*sin(t*tau*3),z+.14*sin(t*tau))),
             .012,19,5)


def lantern():
    c=V((-1.36,1.32,-.28))
    line(ONYX,lambda t:roof(.193,.541).lerp(c+UP*.32,t),.024,12)
    g.ellipsoid(SEED,c,(.141,.274,.153),22,16)
    for j in range(8):
        a0=tau*j/8
        def position(t):
            rad=.014+.156*max(0,sin(pi*t))**.76
            a=a0+.644*(t-.5)
            return c+V((rad*cos(a),-.398+.757*t,rad*sin(a)))
        line(RIB,position,lambda t:.019+.048*(1.-sin(t*pi)),18)
        if j%2==0:
            g.ellipsoid(CREAM,position(.275),(.022,.052,.022),12,7)
    for offset in (-.431,-.499,-.558):
        g.ellipsoid(VEIN,c+UP*offset,(.028,.053,.028),11,8)
    line(ONYX,lambda t:c.lerp(V((-1.36,-.14,-.28)),t),.041,17)
    g.ellipsoid(SHELL,(-1.36,0.,-.28),(.154,.177,.139),13,8)


def nest():
    # Low, layered sleeping hollow and a cache of small pearl vessels.
    p=V((.93,.019,-.465))
    g.ellipsoid(ONYX,p,(.668,.083,.922),32,12)
    for j in range(8):
        a=j*pi*.25
        def coil(t):
            ph=a+t*.912
            return p+V((.609*cos(ph),.048+.126*t+.032*sin(5*ph),.827*sin(ph)))
        line(RIB,coil,lambda t:.071+.031*sin(pi*t),16,7)
        line(VEIN,lambda t:coil(t)+UP*.079,.013,16,5)
    for j in range(16):
        width=.444*(1.-((j-7.5)/8.9)**2)**.5
        line(FILM if j%5==0 else CORD,lambda t:p+V(((2*t-1)*width,.083+.061*(2*t-1)**2,
             (j-7.5)*.087-.08*sin(t*pi))),.051,16,6)
    for i,(x,z,s) in enumerate(((-.906,.244,.77),(-.66,.424,.56),(-1.202,.285,.92))):
        v=V((x,0.,z))
        g.ellipsoid(SHELL,v+UP*(.254*s),(.168*s,.308*s,.174*s),14,10)
        for j in range(6):
            a=tau*j/6
            def flute(t):
                rad=(.054+.127*sin(pi*t))*s
                return v+V((rad*cos(a),.59*s*t,rad*sin(a)))
            line(VEIN,flute,.011,13,5)
        g.ellipsoid(PEARL,v+UP*(.58*s),(.052*s,.068*s,.052*s),11,7)
    g.ellipsoid(RIB,(2.15,.056,-1.43),(.083,.201,.081),12,8)
    line(CORD,lambda t:V((2.15,.19,-1.43)).lerp(roof(.979,.954),t)-UP*(.092*sin(pi*t)),.021,18)


def build():
    prev=g.prefix
    rng=Random(64231)
    try:
        g.set_group("BOWER_valves")
        canopy(rng)
        g.set_group("BOWER_partition")
        wall()
        g.set_group("BOWER_spurs")
        for args in ((-2.115,-1.37,2.59,.031),(-2.095,0.,2.46,.033),(2.105,-.42,2.78,.972)):
            anchor(*args)
        g.set_group("BOWER_pod")
        lantern()
        nest()
    finally:
        g.set_group(prev)
