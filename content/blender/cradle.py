"""Mantle's salvaged shelter. Panels seat inside the existing steel frame."""
from random import Random
from geometry import V, sin, cos, pi, tau, set_group, geom, strand

BONE=(57,'bbac8e')
LIP=(57,'dcc198')
TENDON=(57,'433731')
ENAMEL=(57,'4a736e')
DUSK=(57,'37545b')
SEAM=(38,'fb9f42')


def fan(face,side,tier):
    # The slight overlap along the lower edge leaves the root of the
    # next plate in shade. Anchor the flared tips around the existing
    # vertical steel mullions instead of stretching a panel over them.
    phase=1.42*tier+face*.23+side
    def surface(t,u):
        flare=.5-.5*cos(u*tau)
        rattle=.022*sin(14*u+phase)+.012*sin(31*u-phase)+.006*cos(73*u)
        inner=.296+.029*abs(tier-2)+.074*t
        x=inner+(1.122-inner)*u+.037*sin(pi*u)*sin(phase+2.8*t)
        root=.117+.337*tier+.032*side*sin(tier*pi*.5)
        lip=root+(.081+.022*sin(phase))*flare-.044*u+.136*(1.-u)**4+rattle
        crown=root+.428+.028*sin(phase+u*5.12)+.053*flare
        y=lip+(crown-lip)*t
        # Each ridge is a few millimetres high. The original posts,
        # inspection seals and latch cover share the same depth budget.
        wave=.0036*cos(8*tau*u+2*t+phase)+.0015*cos(63*u+phase-4*t)
        z=.3616+.0064*(1.-t)**2+.0017*flare+wave
        z-=.039*t**5+.018*(1.-u)**8+.013*u**9
        if tier==3:
            y-=.036*t
        return V((x*side,y,min(.3708,z)*face))
    n=43
    layers=(0.,.032,.096,.192,.33,.481,.62,.758,.86,.946,1.)
    rows=[[surface(t,j/n)for j in range(n+1)]for t in layers]
    pts=[q for row in rows for q in row]
    grid=[];uv=[]
    for k,t in enumerate(layers):
        for j in range(n+1):
            uv.append((j/n,t))
            if k and j:
                i=k*(n+1)+j
                f=(i-n-2,i-n-1,i,i-1)
                grid.append(f if side==face else f[::-1])
    geom(DUSK if tier%2==0 else ENAMEL,pts,grid,True,uv)
    # Expose the thickness at the open fluted rim.
    inner=[p-V((0,.013,face*.025))for p in rows[0]]
    geom(BONE,rows[0]+inner,[(k,k+1,k+2+n,k+1+n)for k in range(n)],True)
    strand(BONE,inner,.009,6)
    strand(LIP,rows[0],.0032,6)
    for j in (4,11,17,25,33,40):
        path=[row[j]for row in rows[:-1]]
        strand(BONE,path,[.0037-.00024*k for k in range(len(path))],5)
    # Cracks follow some of the ribs. A shortened spur forks away from
    # the longest ones, and not every layer has the same number.
    local=Random(417*(tier+1)+17*side+3*face)
    r=local.uniform
    for k in range(7):
        if local.random()<.29:continue
        u=.114+k*.124+r(-.029,.019)
        height=r(.084,.271)
        lean=r(-.048,.046)
        def shot(t):
            q=surface(.024+height*t,u+lean*t+.008*sin(t*4.84))
            q.z=face*min(.3694,abs(q.z)+.0033)
            return q
        path=[shot(j/7)for j in range(8)]
        strand(SEAM,path,[.001,.004,.0047,.004,.003,.002,.0016,.0004],6)
        if height>.168:
            sidepath=[path[3]]
            for j in range(1,5):
                q=shot(.429+j*.092)+V((-.0063*side*j,0,0))
                sidepath.append(q)
            strand(SEAM,sidepath,[.002,.0021,.0018,.0009,.0003],5)


def rib(face,side):
    # Opposing ribs join the side fans to the circular lock. Raised
    # channels leave the six travelling catch arms unobstructed.
    for k in range(3):
        path=[];width=[]
        for i in range(23):
            t=i/22
            h=.134+t*1.395
            x=.167+.119*sin(t*2.69)+.072*k-.103*(1.-t)**3
            x+=.044*sin(6.28*t+2.43*k)*(1.-t)
            z=.344+.008*cos(t*3.81)+.006*k
            width.append(.012+.014*(1.-t)*(.56+.44*cos(10.*t+k)))
            path.append(V((x*side,h,min(.373-width[-1],z)*face)))
        strand(TENDON,path,width,9)
        strand(BONE,[p+V((0,0,face*r*.81))for p,r in zip(path,width)],.004,6)
    path=[]
    for i in range(93):
        a=pi*i/92
        r=.302+.012*sin(7.3*a)+.009*sin(14.31*a)
        path.append(V((side*r*sin(a),.974+r*cos(a),face*.354)))
    strand(TENDON,path,.016,9)
    strand(LIP,[p+V((0,0,.013*face))for p in path],.0038,6)


def cheek(side):
    # Keep the centre handle exposed on each end. Both arched returns
    # terminate inside the outline of the working cabinet.
    for upper in (False,True):
        pts=[];faces=[];uv=[];rim=[]
        for j in range(13):
            t=j/12
            for i in range(29):
                u=i/28
                f=sin(pi*u)
                y=(1.108+.101*f) if upper else (.221+.135*f)
                y+=((.356 if upper else .419)-.045*f)*t+.024*sin(14*u+side)*(1.-t)
                x=1.173+.019*t**.4+.003*cos(39*u+t*3.)
                z=(u-.5)*(.616+.041*cos(3.3*t))
                p=V((side*x,y,z))
                idx=len(pts)
                uv.append((u,t))
                pts.append(p)
                if i and j:
                    face=(idx-30,idx-29,idx,idx-1)
                    faces.append(face if side<0 else face[::-1])
                if j==12:rim.append(p)
        geom(ENAMEL,pts,faces,True,uv)
        strand(BONE,rim,.0045,6)
        for k in (1,6,10,15,21,27):
            strand(TENDON,pts[k::29],.004,6)


def cradle():
    set_group("CRADLE")
    for side in (-1,1):cheek(side)
    for face in (-1,1):
        for side in (-1,1):
            for tier in range(4):
                fan(face,side,tier)
            rib(face,side)
