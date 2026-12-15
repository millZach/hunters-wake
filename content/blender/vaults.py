"""The flooded cut and the old shell vaults on either side of the channel."""
from random import Random
from geometry import V, pi, tau, sin, cos, geom, strand, tube, box, set_group

PEARL = (60,'877c67')
LIP = (60,'ad9365')
THROAT = (60,'545752')
WEB = (60,'524a40')
LINER = (60,'485659')
SEAL = (37,'42382f')
MEMBRANE = (38,'ffdb96')
BAND = (49,'90705a')
PIN = (6,'aba495')


def skin(code, grid, reverse=False):
    """Keep UVs in the direction of growth, even around an arch."""
    m=len(grid)-1
    n=len(grid[0])-1
    pts=[];uv=[];faces=[]
    for j,row in enumerate(grid):
        for k,p in enumerate(row):
            i=len(pts)
            pts.append(p)
            uv.append((k/n,j/m))
            if k and j:
                f=(i-n-2,i-n-1,i,i-1)
                faces.append(f[::-1] if reverse else f)
    geom(code,pts,faces,True,uv)


def leaf(base, up, across, face, height, spread, relief, twist):
    """One leaf of amber tissue held by a fork of the load-bearing rib."""
    def point(t,u):
        belly=sin(pi*t)**.74
        flare=spread*belly*(.52+.92*t)
        turn=.74*t+.26*t*t
        return (base+up*(height*t)+across*(twist*turn+u*(.002+flare))+
                face*(relief*(.15+(.53+.32*(1-u*u))*belly+.029*cos(u*12.+t))))
    sections=15
    grid=[[point(j/sections,k/8-1)for k in range(17)]for j in range(sections+1)]
    skin((62,'ffdb96'),grid,across.cross(up).dot(face)<0)
    size=.012
    for side in (-1,1):
        path=[row[0 if side==-1 else -1]for row in grid]
        strand(THROAT,path,[size*(1.18+.87*(1-j/sections)**3)for j in range(sections+1)],8)
        strand(LIP,[p+face*(size*.82)for p in path],size*.26,6)
        for k in range(1,5):
            t=k*.139
            path=[point(t+.241*u+.04*u*u,side*u**.74)for u in [j/9 for j in range(10)]]
            strand(SEAL,path,[size*(.65-.041*j)for j in range(10)],5)
    strand(THROAT,[row[8]for row in grid],
           [size*(1.34-.94*j/sections)for j in range(sections+1)],7)


def passage():
    # The new lining replaces the side pipes, staying inside their old
    # envelope below head height. Both openings and the pickup stay clear.
    set_group("VAULT")
    up=V((0,1,0))
    for side in (-1,1):
        wall=7.52+side*2.64
        inward=V((-side,0,0))
        along=V((0,0,side))
        def arch(t,u):
            # Follow the walls, then fold inward just under the pipe runs.
            angle=.5*pi*max(0.,(t-.58)/.42)
            y=-.071+2.298*min(t/.58,1.)+.458*sin(angle)
            weight=1.-cos(angle)
            span=.033+weight*2.628
            fillet=(.016*cos(2.53*u+5.91*t)+.009*sin(12.65*u-2.35*t))*(1.-weight)
            z=u+side*(.187*sin(6.7*t)+.133*sin(3.4*t))*(1.-((u+2)*.25)**4)*(1.-weight)
            return V((wall,y,z))+inward*(span+fillet)
        # Three overlapping bays taper into a seam at the crown. Broad,
        # asymmetrical sweeps are visible from both ends of the tunnel.
        for j in range(3):
            a=-5.78+2.52*j
            rows=[]
            for k in range(27):
                t=k/26
                row=[]
                for i in range(23):
                    r=i/22
                    u=a+2.52*(r if side>0 else 1.-r)
                    p=arch(t,u)
                    outward=inward*cos(pi*.5*t**4)-up*sin(pi*.5*t**4)
                    p+=outward*((.018+.028*t)*sin(11*pi*r+t*2.1)**2+.018*sin(5.1*r)**2)
                    row.append(p)
                rows.append(row)
            skin(WEB if (j+side)%3 else LINER,rows)
            for k in (2,6,9,14,18,21):
                path=[row[k]for row in rows]
                strand(THROAT,path,[.008+.008*sin(i*pi/26)for i in range(27)],6)
            base=V((wall,.893,0))+inward*.060+along*(.22+.081*side)
            base.z+=a+1.02
            leaf(base,up,along,inward,1.246,.247,.094,-.416)
        for j in range(4):
            a=-5.78+2.52*j
            for k in (-1,0,1):
                path=[];radii=[]
                for i in range(35):
                    t=i/34
                    sweep=k*(.079+.216*sin(t*pi*1.32+.07)**2+.129*t)
                    p=arch(t,a+sweep*(1.-t**6))
                    down=sin(.5*pi*max(0.,(t-.56)/.44))
                    radius=(.049+.038*abs(cos(pi*1.47*t)))*(.51 if k else 1.)
                    p+=inward*((.034 if not k else .011)*(1.-down))
                    p.y-=down*(.065 if k else .09)
                    path.append(p)
                    radii.append(radius)
                strand(PEARL if not k else THROAT,path,radii,9)
                ridge=[p+(inward*cos((i/34)**4*pi*.5)-up*sin((i/34)**4*pi*.5))*r*.912
                       for i,(p,r)in enumerate(zip(path,radii))]
                strand(LIP,ridge,[r*.184 for r in radii],5)
            # Stainless steel clips pin the flutes to the concrete. No
            # hardware runs through the membranes or across the walkway.
            for h in (.56,1.928):
                c=arch((h+.071)*.58/2.298,a)+inward*.064
                box(BAND,c,(.103,.085,.475))
                box(SEAL,c-inward*.048,(.125,.115,.499))
                for k in (-1,1):
                    p=c+along*(k*.187)+inward*.046
                    tube(PIN,p,p+inward*.018,.028,6)
    # Pair the opposing ribs on a continuous central keel. The lateral
    # folds taper out at the ridge instead of ending as two open tubes.
    for k in (-1,0,1):
        spine=[];radii=[]
        for i in range(65):
            t=i/64
            crest=.5+.5*cos(6*pi*t)
            spine.append(V((7.52+k*(.082+.086*crest),2.599+.028*abs(k)-.034*crest,-5.84+7.68*t)))
            radii.append(.042+.023*crest if k else .091+.025*crest)
        strand(PEARL if k else THROAT,spine,radii,11)
        for p,r,sign in ((spine[0],radii[0],-1),(spine[-1],radii[-1],1)):
            tube(THROAT,p,p+V((0,0,.084*sign)),r,11,.017)
        strand(LIP,[p-up*.89*r for p,r in zip(spine,radii)],[r*.167 for r in radii],6)
    set_group("STATION")


def eaves(center):
    """Fluted spandrel above the arch at the end of the bridge."""
    rows=[]
    for j in range(22):
        t=j/21
        row=[]
        for k in range(69):
            s=k/34.-1.
            z=center+s*(4.463-4.31*t*t)
            x=-45.586+.56*s*s-1.29*t+.154*cos(12*pi*s+.73*t)
            y=6.143+2.474*(1.-s*s)**1.41+7.658*t
            row.append(V((x,y,z)))
        rows.append(row)
    skin(WEB,rows)
    for n in (0,1,3,5):
        strand(THROAT,rows[n],.203 if not n else .073,9)
        strand(PEARL,[p+V((.145,0,0))for p in rows[n]],.094 if not n else .054,6)
    for i in range(2,69,4):
        strand(PEARL if i%8==2 else THROAT,[r[i]for r in rows],.053,8)


def garden(root,normal,size,rand):
    """Tufts of split coastal fern at the drip edge."""
    up=V((0,1,0))
    side=normal.cross(up).normalized()
    r=rand.uniform
    for k in range(7):
        tilt=k*.919+rand.random()
        direction=(normal*r(.34,.91)+side*r(-.79,.79)).normalized()
        out=direction.cross(up).normalized()
        length=size*r(.48,1.36)
        rise=r(.22,.81)
        lean=r(-.48,.57)
        def stem(t):
            return root+length*(direction*t**1.7+up*(rise*sin(t*2.29)+lean*t*t)+
                                out*(.068*sin(t*5.1+tilt)*t))
        patina=(36,rand.choice(('61602b','64713b','525e31','526735')))
        strand(patina,[stem(i/10)for i in range(11)],
               [length*(.015-.00131*i)for i in range(11)],4)
        vs=[];fs=[]
        for s in (-1,1):
            for i in range(1,10):
                t=i/10+s*.014
                q=stem(t)
                a=length*.216*sin(t*pi)**.71*r(.61,1.05)
                tip=stem(t+.089)+out*(s*a)+up*(r(-.71,.38)*a)
                axis=V((up*.36+direction*.59))*length*.056
                mid=q.lerp(tip,.49)+up*(.1*a)
                start=len(vs)
                vs.extend([q,mid-axis,mid+up*(.1*a),mid+axis,tip])
                for face in ((0,1,2),(0,2,3),(1,4,2),(2,4,3)):
                    fs.append(tuple(start+i for i in face))
        geom(patina,vs,fs,True)


def rain_hall(center):
    """A stepped landing, collecting pool and an open spiral roof."""
    # The gate is a scenic extension of the island. The last block is
    # the stance datum for both the sharp and thin-lens portrait views.
    set_group("NAVE")
    eaves(center)
    pool=3.60
    box(SEAL,(-44.11,3.675,center),(4.50,1.04,6.18))
    for i in range(6):
        y=4.468+.016*max(0,4-i)
        box((35,'6a6050'),(-43.04-.544*i,y-.204,center),(.55,.408,4.64-.188*i))
    # Only the free surface reflects the lightwell. The exposed ends of
    # the bridge look back at the masonry beneath the pool.
    box(SEAL,(-50.59,3.28,center),(10.91,.614,9.18))
    box((35,'625c50'),(-50.69,3.517,center),(10.25,.156,8.30))
    geom((61,'213f41'),[(x,pool,center+z) for x,z in (
        (-55.71,4.055),(-45.67,4.055),(-45.67,-4.055),(-55.71,-4.055))],[(0,1,2,3)])
    # Two returns border the opening at the head of the stair without
    # intruding on the shared entrance or changing its collision plane.
    for s in (-1,1):
        z=center+s*3.113
        for j in range(7):
            y=3.62+.039*cos(1.63*j)
            box((35,'645d4d'),(-45.67,y-.263,z+s*(j-3)*.346),(.34,.526,.339))
            box((35,'76694e'),(-45.64,y-.046,z+s*(j-3)*.346),(.45,.092,.343))
        for j in range(22):
            x=-45.892-.46*j
            y=3.653+.022*sin(.79*j+1.22*s)
            box((35,'675f51'),(x,y-.109,center+4.14*s),(.454,.218,.236))
            if j%4==1:
                box((35,'514c42'),(x,3.211,center+4.455*s),(.428,.621,.378))
    up=V((0,1,0))
    hub=V((-50.26,7.593,center-.55))
    def rim(a,t=0.):
        r=1.422+.076*sin(3*a)+.029*sin(7*a)+t
        return hub+V((r*cos(a),.363*cos(a)+.061*sin(4*a)+.51*t,r*.86*sin(a)))
    for j in range(3):
        hoop=[rim(i*pi/44,j*.081)for i in range(89)]
        strand((THROAT,PEARL,LIP)[j],hoop,(.129,.111,.065)[j],10)
    # A splayed lightwell rises toward the open back of the cliff.
    # The mouth is tilted toward the prevailing rain over the channel.
    def throat(t,a):
        end=V((-55.18+.586*cos(a),10.51+1.824*cos(a),center-1.52+2.55*sin(a)))
        p=rim(a,.105).lerp(end,t)
        flutter=.072*sin(12*a+2.1*t)+.039*cos(19*a)
        return p+V((.12*cos(a),.387+flutter,.318*sin(a)))*sin(pi*t)
    rows=[[throat(k/16,a*pi/52)for a in range(105)]for k in range(17)]
    skin(WEB,rows)
    for u in (0,4,7,12,16):
        strand(PEARL if u in (0,16) else THROAT,rows[u],.064 if u in (0,16) else .028,7)
    for i in range(0,104,4):
        strand(LIP if i%12==0 else THROAT,[r[i]for r in rows],.023,6)
    for j in range(12):
        a=j*pi/6
        def fold(t,u):
            v=a+(u-.5)*pi/6
            side=sin(v)
            at=V((cos(v),0,side))
            # Lift the springing line in one smooth arch over the stairs.
            start=.599*max(0.,(cos(v)-.498)/.502)**.626
            t=start+(1.-start)*t
            x=-50.49+4.74*cos(v)
            z=center+(3.021+.37*cos(v))*side
            h=pool-.282+3.61*min(t*1.6,1.)
            q=V((x,h,z))
            q+=at*(.273*sin(t*pi*2.1)+.107*cos(u*tau)+.21*sin(v*3.))
            q+=V((-side,0,cos(v)))*(.807*sin(3.4*t))
            ease=max(0.,min(1.,(t-.33)/.67))
            ease=ease*ease*(2.44-1.44*ease)
            q=q.lerp(rim(v+.632,.04),ease)
            q.y+=sin(ease*pi)*(.84+.037*cos(3*tau*u))
            return q
        rows=[[fold(k/31,i/16)for i in range(17)]for k in range(32)]
        skin(LINER if j%3 else WEB,rows)
        strand(THROAT,[row[0]for row in rows],
               [.08+.13*(1.-k/31)for k in range(32)],11)
        for k in (1,6,11,15):
            strand(PEARL if k in (1,15) else THROAT,[row[k]for row in rows],.046 if k==1 else .021,7)
        if j in (0,1,2,10,11):
            strand(PEARL,rows[0],.094,11)
            strand(LIP,[p-up*.079 for p in rows[0]],.021,7)
        if j in (0,1,6,11):
            continue
        # The lit panel follows its load-bearing shell rather than
        # intersecting the lip, both in elevation and in plan.
        low=.157+.09*(j%3)
        high=.679+.051*sin(a*8.)
        def tissue(t,u):
            belly=sin(pi*t)**.654
            c=.473+.067*sin(pi*(t-.32))
            w=.018+.39*belly
            v=c+w*u
            height=low+(high-low)*t
            inward=V((-cos(a),-.24-.77*height,-sin(a)))
            return fold(height,v)+inward*(.044+belly*(.024+.113*(1.-u*u)))
        surface=[[tissue(k/23,i/8-1)for i in range(17)]for k in range(24)]
        skin(MEMBRANE,surface)
        for s in (-1,1):
            strand(THROAT,[row[0 if s<0 else -1]for row in surface],.043,8)
            for n in range(1,5):
                t=n*.151
                strand(SEAL,[tissue(t+.214*(i/9)**1.57,s*(i/9)**.894)for i in range(10)],
                       [.018-.0013*i for i in range(10)],6)
        strand(PEARL,[row[8]for row in surface],[.052-.00178*i for i in range(24)],7)
    # Layers of broken ledge grow out over the water. A local sequence
    # keeps every leaf independent of the forest outside the gate.
    rand=Random(47104)
    for side in (-1,1):
        inward=V((0,0,-side))
        shelf=[]
        for k in range(96):
            t=k/95
            x=-46.289-7.096*t
            z=center+side*(2.145+.278*sin(7.73*t)+.211*cos(11.3*t))
            p=V((x,pool+.089+.051*sin(17*t)+.071*sin(5*t),z))
            shelf.append(p)
        courses=[]
        for j in range(8):
            u=j/7
            courses.append([p-inward*(1.083*u-.114*sin(15*u+k*.32))+
                      up*(.218*u+.038*cos(13*u+k*.14)+rand.uniform(-.018,.018))
                      for k,p in enumerate(shelf)])
        skin(LINER,courses)
        strand(THROAT,shelf,[.094+.032*cos(i*.398)for i in range(len(shelf))],8)
        strand((36,'5f6737'),courses[1],[.087+.04*sin(i*.312)for i in range(len(shelf))],6)
        for k in (2,7,23,41,68):
            garden(courses[1][k],inward,rand.uniform(.247,.623),rand)
        for k in (6,18,52):
            a=k*pi/44*side
            garden(rim(a,.219),V((-cos(a),0,-sin(a))),rand.uniform(.16,.375),rand)
    set_group('ROOST')
