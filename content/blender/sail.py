"""Sail. Thin, swept cartilage rays around a heavy central brow."""
from geometry import V, Random, set_group, strand, ellipsoid, bead, sin, cos, pi, tau, math
from actors import contour
from casque import casque
from gular import trunk, trunk_site
from palms import grasp
from shell import lace, soles, backplate
from sinew import forelimb, haunch
from tailoring import panel


def fin(s):
    # Project each crest out past the shoulder. Each fold runs from the
    # orbital arch to a rough, translucent and slightly scalloped edge.
    set_group('ALI_head')
    rand=Random(17767+s)
    gaps=14
    steps=12
    n=gaps*steps
    extent=50
    lengths=[rand.uniform(-.008,.007) for _ in range(gaps+1)]
    lengths[0]=.018
    lengths[-1]=-.012
    def site(t,h):
        ray=h*gaps
        u=ray-int(ray)
        j=min(gaps-1,int(ray))
        k=.5-.5*cos(u*pi)
        extra=lengths[j]*(1-k)+lengths[j+1]*k if h<1 else lengths[-1]
        wave=sin(u*pi)**1.35
        x=.055+.0164*sin(pi*h)
        x+=t*(.235+.089*(1.-h)+.031*sin(pi*h)+extra)
        x-=(.022*wave+.003*cos(ray*41.))*t**9
        r=.0029*sin(96.*h+.36*sin(19.*h+9.1*t)+4.*t)
        fray=t**21*(.0013*sin(ray*51.+.3*s)+.0011*cos(ray*39.-s))
        x+=fray
        y=1.761-.177*h+t*(.127-.108*h)-.045*sin(pi*t)
        y+=.023*sin(h*pi)*sin(t*pi)+.033*sin(7.*h+2.8*t+.21*s)*t**1.78+.004*sin(12*t+h*16+s)*t
        y+=.007*cos(ray*pi*2)*t*(.54-h)
        # A convex leading spar and the rolled, concave following membrane.
        z=-.166-.043*h+.236*t**1.83+.046*cos(pi*h)*t
        z-=.033*sin(pi*t)*(.91-.46*h)
        z+=.009*wave*(.28+.91*t)+r*(.5+.54*t)
        z+=.006*cos(22*t+h*3.+s)*t*t
        return V((x*s,y,z))
    rows=[[site(j/extent,i/n)for i in range(n+1)]for j in range(extent+1)]
    pores=[]
    for j in range(gaps):
        x=steps*j+rand.randrange(2,7)
        y=rand.randrange(41,48)
        pores.append((x,y,1,1,rand.uniform(0,tau)))
    lace(rows,pores,s,(30,'896656'))
    for j in range(gaps+1):
        # Compress the lower rays and carry the ridges around the skull.
        t=j/gaps
        path=[rows[i][j*steps] for i in range(extent+1)]
        color='574b3d' if j<3 else '866145' if j<8 else 'b1755c'
        width=.0039+.0056*(1.-t)**3
        radii=[width*(1.-.86*(k/extent)**1.26) for k in range(extent+1)]
        offset=[q+V((0,0,-r*.16)) for q,r in zip(path,radii)]
        strand((30,color),offset,radii,9)
        for k in (-1,1):
            line=[p+V((0,r*k*.63,-.79*r)) for p,r in zip(offset,radii)]
            strand((30,'967b59' if j<9 else 'c28d69'),line,[r*.117 for r in radii],5)
        if j%3==1:
            bead((56,'94745c'),path[-1],.00135,.006+rand.random()*.004)
        if j==gaps:continue
        # Branching capillaries between neighbouring cartilage ribs.
        for k in range(6):
            u=rand.uniform(.25,.83)
            path=[]
            for b in range(13):
                q=b/12
                point=site(min(1,u+.154*q),(j+.163+.67*q+.026*sin(12*q))/gaps)
                path.append(point-V((0,0,.00036)))
            strand((30,rand.choice(('825942','ae7958','925940'))),path,
                   [.00077-.00061*i/12 for i in range(13)],3)
    strand((30,'b47e57'),rows[-1],.00091,6)
    # The basal plate continues inside the fin, closing the gap to the temple.
    for side in (0,1):
        web=[]
        for j in range(51):
            h=j/50
            p=site(.26,h)
            q=V((s*.059,1.72-.134*h,-.089-.048*h))
            web.append([p.lerp(q,k/12)+V((0,.009*sin(pi*k/12),side*.011)) for k in range(13)])
        panel((30,'574535' if side else '594739'),web,False,(side==0)==(s>0))


def nape():
    # The dorsal scales interleave right and left, with a worn keel on top.
    for j in range(10):
        u=j/9
        set_group('ALI_gular' if j<3 else 'ALI_body')
        for s in (-1,1):
            v=u+.018*s
            y=1.607-.545*v
            d=.036+.164*(1.-math.exp(-7.*v))-.047*v*v
            r=.073+.077*sin(v*pi)
            plate=[]
            for k in range(21):
                row=[]
                t=k/20
                for i in range(16):
                    f=i/15
                    x=(.003+r*f**.9)*(.93-.23*t)
                    dy=.056-.118*t+.013*cos(pi*f)-.033*f
                    z=d-.057*f*f+.044*t+.019*sin(pi*t)
                    z+=.0036*cos(24*f+.9*sin(7*t))-.012*f*t
                    row.append(V((s*x,y+dy,z)))
                plate.append(row)
            panel((29,('585244','635b4d','4f4a3e')[j%3]),plate,False,s<0)
            strand((29,'978362'),plate[-1],.00121,6)
            strand((29,'726451'),[row[0] for row in plate],.00212,6)


def carina(s):
    """Nested ridges come down the ribs from behind the throat pouch."""
    rng=Random(645+s)
    for k in range(7):
        angle=.14+.09*(k/6)
        outer=1.043+.14*sin(.84*k)+.42*(k/6)
        base=1.381-.0582*k
        width=.112-.042*k/6
        rows=[]
        for j in range(14):
            t=j/13
            row=[]
            for i in range(25):
                u=i/24
                a=angle+u*(outer-angle)+.114*(1.-t)-.032*cos(u*pi)+.01*s
                y=base+(.114-.078*k/6)*u-.029*u*u-width*t+.031*sin(pi*u)
                y+=.0048*sin(18*u+1.9*k+.9*t+s*.29)*t*t
                mass=sin(pi*u)**.48
                depth=(.015+.007*(1.-u))*sin(pi*t*.898)**.76
                # A growth line travels the full sweep of each scale.
                depth+=.0031*sin(5.3*t-1.)+.0013*sin(16*t+.77*cos(u*12))
                depth+=.00091*sin(39*u+2.*t+s)+.0022*t**13
                v=trunk_site(s*a,y)
                v+=V((s*sin(a),.035,-cos(a)))*(mass*depth-.00072)
                row.append(v)
            rows.append(row)
        shell=('847453','a5996e','89775d')[k%3]
        panel((29,shell),rows,False,s>0)
        strand((29,'caba85'),rows[-1],[.00015+.00194*sin(i*pi/24)**.76 for i in range(25)],5)
        # The medial edge continues down the sternum into smaller scutes.
        for j in (4,9):
            guide=rows[j]
            strand((29,'9b916a'),guide,[.0001+.00092*sin(i*pi/24) for i in range(25)],4)
        for j in range(8):
            i=rng.randrange(6,21)
            a=rng.randrange(7,13)
            r=rng.uniform(.00061,.00155)
            ellipsoid((29,'baae84'),rows[a][i],(r,r*.88,r),5,3)
    # Keels with a narrow dark recess between, rather than a single
    # painted stripe on a cylindrical trunk.
    for j in range(3):
        line=[];radii=[]
        for i in range(44):
            t=i/43
            a=.038+.046*j+.18*t**3+.011*sin(19*t+.2*s)
            y=.936+.437*t
            line.append(trunk_site(s*a,y)+V((0,0,-.0044*sin(t*pi))))
            radii.append(.00017+(.0069-.0013*j)*sin(t*pi)**.61)
        strand((29,'bda771' if j==1 else '8d7959'),line,radii,7)


def torc(s,site):
    """A double rolled rim and interrupted inlay move with the upper arm."""
    def arc(u,t,k=0.):
        a=t*tau
        y=1.244+.046*u-.022*sin(a-.31)+.007*sin(a*2)
        extra=.0043+.0026*sin(pi*u)+k+.0017*sin(3*a+.31*s)
        return site(a,y)+V((s*sin(a),.107,-cos(a)))*extra
    rows=[[arc(j/12,i/80)for i in range(80)]for j in range(13)]
    panel((6,'716454'),rows,True,s<0)
    for j in (0,2,10,12):
        strand((6,'c4b08b' if j in (0,12) else '786246'),rows[j]+[rows[j][0]],.00264 if j in (0,12) else .00108,6)
    for i in range(32):
        path=[arc(.24+.52*j/6,(i+.22+.416*j/6)/32,.00047)for j in range(7)]
        strand((6,'9a8a66' if i%4 else '383937'),path,.00146,4)
    for i in range(6):
        v=arc(.48,i/6,.00183)
        ellipsoid((6,'ba9b67'),v,(.0067,.00695,.00675),9,5)


def shawl():
    """Three overlapping pieces under tension from an offset waist clasp."""
    set_group('ALI_belt')
    def cloth_site(a,t,layer):
        back=abs(a)>pi/2
        u=sin(a)
        v=cos(a)
        drop=.112+.157*v*v+.117*max(0.,-v)+.054*sin(a*2+.72)
        drop+=.038*sin(3*a-.88)+.018*cos(8*a+.7)+.01*sin(15*a+1.8)
        drop*=1. if layer==0 else .45 if layer==1 else .241
        hem=sin(23*a+1.21*t)*.009+sin(44*a-3*t)*.0041
        y=.982+.033*u-.027*v+.024*sin(2*a+.62)-drop*t+hem*t*t
        y-=.043*(1.-t) if layer==0 else .026 if layer==1 else 0
        p=13*a-3*t+1.28*sin(5*a+1.*t)
        crease=(.0112*cos(p)+.004*cos(2*p+.68)+.0026*cos(4*p+.97))
        r=crease+.0138*layer+.013*sin(3*a+3.7*t)
        # The trailing panel flares away from the digitigrade hips.
        x=u*(.214+.062*t+r+.046*sin(pi*t))
        z=.065-v*(.161+.099*t+.043*sin(t*pi)+r+(.058 if back else .044)*t)
        return V((x,y,z))
    for layer,dye in enumerate(('483f39','5b5147','61584a')):
        n=144
        m=30 if not layer else 18
        rows=[[cloth_site(tau*i/n,j/m,layer)for i in range(n)]for j in range(m+1)]
        panel((17,dye),rows,True,True)
        strand((17,'81715c'),rows[-1]+[rows[-1][0]],.0023,5)
        if layer==0:
            rng=Random(29184)
            for i in range(n):
                if rng.random()<.48:continue
                p=rows[-1][i]
                q=p+V((rng.uniform(-.01,.01),-rng.uniform(.005,.028),.004))
                strand((17,'62524a'),[p,p.lerp(q,.42)+V((0,0,.003)),q],[.00182,.00124,.00026],4)
        else:
            strand((17,'433b38'),rows[1]+[rows[1][0]],.00266,6)
    v=cloth_site(-.678,.63,2)+V((-.011,0,-.022))
    for j in range(4):
        p=v+V((-.003*j,0,-.004*j))
        r=.058-.0082*j
        strand((6,'c3ad89' if j%2==0 else '695949'),
               [p+V((.77*r*cos(tau*i/48),r*sin(tau*i/48),-.68*r*cos(tau*i/48)))for i in range(49)],.0044,8)
    ellipsoid((6,'7f7458'),v,(.041,.041,.029),24,14)
    ellipsoid((29,'a6885e'),v+V((-.016,.004,-.018)),(.024,.026,.019),17,11)


def sail():
    set_group('ALI_body')
    trunk()
    set_group('ALI_head')
    contour((31,'514c37'),[(1.461,0,-.105,.066,.063),(1.515,0,-.109,.081,.091),
                 (1.552,0,-.134,.087,.118),(1.58,0,-.14,.102,.168),
                 (1.623,0,-.124,.117,.192),(1.663,0,-.107,.119,.189),
                 (1.705,0,-.085,.108,.158),(1.746,0,-.082,.074,.124),
                 (1.766,0,-.070,.047,.096)],48,crease=.012)
    casque()
    for s in (-1,1):
        fin(s)
        set_group('ALI_arm')
        torc(s,forelimb(s))
        grasp(s)
        set_group('ALI_leg')
        haunch(s)
        soles(s)
        set_group('ALI_body')
        carina(s)
        backplate(s,0)
        backplate(s,1)
    nape()
    shawl()
