"""Walkable continuation of the flooded shell bridge on Wild Island."""
from math import cos, sin, pi, tau
from random import Random
from geometry import V, set_group, strand, tube, box, ellipsoid
from vaults import PEARL, THROAT, LIP, SEAL
from causeway import paver, HONEY

def build():
    set_group("HALLSTEPS")
    r=Random(715111)
    for outer in (True,False):
        start=-19.4 if outer else -46.035
        step=.52 if outer else .368
        width=1.86 if outer else 1.706
        for j in range(10 if outer else 5):
            x=start-step*(j+.5)
            y=-.14+(j+.5)*.158 if outer else 4.468-(j+.5)*.1736
            cuts=[-width,-width*.45+r.uniform(-.22,.19),r.uniform(-.29,.26),width*.55+r.uniform(-.2,.26),width]
            for a,b in zip(cuts,cuts[1:]):
                paver(V((x,y,(a+b)*.5+6.6)),step+.032,b-a+.016,.46,0.,r)
            if not outer:continue
            box(SEAL,(x,(y-1.9)*.5,6.6),(step+.008,y+1.25,3.748))
            for s in (-1,1):
                q=V((x,y+.301+.063*sin(j*1.83),6.6+s*1.907))
                paver(q,step+.032,.415,.86,.0,r,True)
                if j in (0,4,8):
                    root=q+V((0,-.08,.052*s))
                    tube(PEARL,root-V((0,.32,0)),root+V((0,.49,0)),.167,13,.083)
                    # Split wing around an amber opal.
                    for side in (-1,1):
                        curve=[]
                        for n in range(12):
                            u=n/11
                            curve.append(root+V((side*.188*sin(u*pi)-u*.085,.28+.716*u,.04*s+u*.084*s)))
                        strand(LIP,curve,[.078-.067*n/11 for n in range(12)],7)
                    core=root+V((-.04,.601,.078*s))
                    ellipsoid(HONEY,core,(.119,.184,.102),14,9)
                    for v in (-1,0,1):
                        strand(THROAT,[core+V((.124*cos(n*pi/10),v*.081,.105*sin(n*pi/10))) for n in range(21)],.012,5)
    # The pool is a shared workshop. Keep the central depression at the
    # waterline and grow a hollow, glowing rim around the single deposit.
    p=V((-50.38,3.595,6.6))
    up=V((0,1,0))
    for j in range(3):
        for k in range(6):
            def point(t):
                a=(k+.025+.95*t)*tau/6
                radius=.636+j*.156+.022*cos(18*a)
                return p+V((radius*cos(a),.023+(.059-.018*j)*sin(pi*t),radius*sin(a)))
            curve=[point(i/18) for i in range(19)]
            strand(THROAT,curve,.051,8)
            strand(LIP if j!=1 else HONEY,[q+up*.046 for q in curve],.012,6)
    for i in range(12):
        a=i*tau/12
        d=V((cos(a),0,sin(a)))
        at=p+d*.94
        tube(PEARL,at,at+up*.123,.121,8,.069)
        ellipsoid(HONEY,at+up*.117,(.052,.039,.052),10,7)
    # Link the find to the relief in the carapace at the rear of the pool.
    for i in range(19):
        t=i/18
        a=(t-.5)*pi*.962
        d=V((-cos(a),0,sin(a)))
        at=V((-52.38,3.51,6.6))+d*1.31
        profile=[at+V((-.23*u/11,.12*(u/11),.03*sin(u*.8)))+up*(.38+1.64*cos(a)**4)*(u/11)**1.272+d*.21*sin(pi*u/11) for u in range(12)]
        strand(PEARL if i%2 else THROAT,profile,[.14- .128*k/11 for k in range(12)],9)
        strand(LIP,[q+V((.07,0,0)) for q in profile[1:9]],.024,7)
        if i%2:ellipsoid(HONEY,profile[-2],(.046,.087,.046),10,7)
