"""Ratchet, built in metres with its muzzle along local -Z.

The thorax, hinged jaw, head and four limbs have separate rest spaces.
The bearing centres below also drive the in-game forelimb and hock bends.
"""
from math import cos, exp, pi, sin, tau
from random import Random

from mathutils import Vector as V

import geometry as g
import pelt

HIDE = (17, '83796e')
DORSAL = (17, '635749')
SCAR = (17, 'aa9782')
CHITIN = (22, '51443c')
TALON = (22, '342920')
LIP = (22, '522d2b')
TENDON = (22, '774f43')
MOUTH = (22, '200f15')
TOOTH = (22, 'd7bc92')
PLATE = (6, '363335')
IRON = (6, '736860')
WORN = (6, 'ab9b82')
GREASE = (6, '292526')
SLOT = (22, '120f0f')
EYE = (23, 'ff9c22')


def bell(x):
    return exp(-x*x)


def cord(mat, path, radii, sides=9):
    """Interpolate the ridges so they follow the transitions between joints."""
    points = list(map(V, path))
    if isinstance(radii, (int, float)):
        radii = [radii]*len(points)
    spine, width = [], []
    for i, (a, b) in enumerate(zip(points, points[1:])):
        h = .0625*(a-points[max(0, i-1)]+b-points[min(i+2, len(points)-1)])
        spine.extend((a, .5*(a+b)+h))
        width.extend((radii[i], .5*(radii[i]+radii[i+1])))
    g.strand(mat, spine+[points[-1]], width+[radii[-1]], sides)


def spindle(mat, start, end, radii, n=16):
    """A lathed part with stepped lips and captive end faces."""
    start, end = V(start), V(end)
    axis = (end-start).normalized()
    u = axis.cross(V((0, 1, 0)) if abs(axis.y)<.94 else V((0, 0, 1))).normalized()
    v = axis.cross(u)
    rim = [cos(tau*i/n)*u+sin(tau*i/n)*v for i in range(n)]
    rows = [[start.lerp(end, t)+q*r for q in rim] for t, r in radii]
    pelt.rings(mat, rows)


def bearing(pos, sign, r):
    x, y, z = pos
    def axis(a):
        return (x+sign*r*a, y, z)
    spindle(IRON, axis(-.85), axis(.86), ((0,.77*r),(.1,r),(.88,r),(1,.8*r)), 20)
    spindle(GREASE, axis(.81), axis(.95), ((0,.751*r),(.93,.747*r),(1,.61*r)), 20)
    spindle(WORN, axis(.94), axis(1.03), ((0,.60*r),(.61,.53*r),(1,.505*r)))
    g.tube(PLATE, axis(1), axis(1.07), r*.37, 12)
    g.tube(IRON, axis(1.05), axis(1.11), r*.247, 6, smooth=False)
    for j in range(6):
        a = tau*(j+.5)/6
        y1,z1 = y+sin(a)*.85*r,z+cos(a)*.85*r
        g.tube(GREASE,(axis(.713)[0],y1,z1),(axis(.84)[0],y1,z1),r*.091,6)


# Shoulder hump, negative space through the belly, narrow lumbar saddle
# and the short free end of the spine, all on one continuous section.
TRUNK = (
    (-.994,.733,.118,.113), (-.903,.749,.171,.165),
    (-.788,.759,.189,.189), (-.649,.759,.211,.212),
    (-.516,.772,.235,.265), (-.382,.791,.257,.301),
    (-.269,.768,.247,.297), (-.146,.731,.241,.282),
    (.014,.698,.231,.258), (.145,.688,.216,.23),
    (.279,.705,.194,.179), (.39,.739,.164,.132),
    (.53,.78,.144,.119), (.652,.803,.165,.126),
    (.789,.803,.207,.148), (.92,.791,.197,.149),
    (1.009,.768,.135,.121), (1.088,.742,.053,.061),
    (1.163,.733,.016,.014), (1.207,.728,.001,.001))


def back(z, dims, a):
    y,w,h = dims
    c,s = cos(a),sin(a)
    cords = bell((z+.56)/.32)*bell((s-.48)/.49)
    ribs = bell(z/.289)*bell((s+.173)/.79)
    skin = (.005*cos(13*a+z*17)+.003*sin(25*a-z*22))*cords
    skin += .011*ribs*sin((z+.059*s)*74.+.68*s*s)
    sinew = .014*bell((abs(c)-.306)/.13)*max(0.,s)
    return V(((w+skin)*c, y+(h+skin)*s+sinew, z))


def trunk(rng):
    pelt.skin(HIDE, TRUNK, back, 44, 3)
    # Dorsal tendons peel away from the spine over the scapula.
    for sign in (-1,1):
        for i in range(4):
            path=[]
            for j in range(29):
                z=-.925+j*.069
                a=pi/2-sign*(.10+i*.106+.11*sin(z*7.8+i*.32))
                point=back(z,pelt.profile(TRUNK,z),a)
                point.y-=.006+.004*sin(z*22+i)
                path.append(point)
            g.strand((SCAR,DORSAL,HIDE,DORSAL)[i],path,
                     [.004]+[.009+.008*bell((p.z+.2)/.557) for p in path[1:-1]]+[.003],8)
    # The metal clamps catch the lower parts of the ribs. At the top the
    # rib heads run into the spine, where a mantle of skin hides their ends.
    stations=(-.322,-.222,-.14,-.052,.028,.115,.184,.254)
    for i,z in enumerate(stations):
        strength=(.47,.72,.91,1.,1.,.96,.78,.45)[i]
        def point(a, extra=0.):
            t=z+(.049+.0077*i)*cos(a)-.034*sin(a)**2+.01*sin(3*a+z*6.8)
            p=back(t,pelt.profile(TRUNK,t),a-pi/2)
            rise=sin(a)**2
            depth=(.008+.032*rise)*strength-.023-.026*max(0.,abs(a)-1.78)
            return p+V((sin(a),-cos(a),0))*(depth+extra)
        span=2.69-.065*abs(i-4)
        path=[point(span*(j/23-1)) for j in range(47)]
        g.strand(GREASE,path,.026,10)
        radius=[.003]+[strength*(.024+.008*rng.random())+.003 for _ in path[1:-1]]+[.003]
        g.strand((CHITIN,TENDON,IRON)[(i+1)%3],path,radius,12)
        for sign in (-1,1):
            arc=[sign*(.206+j*.142) for j in range(16)]
            path=[point(a,.024) for a in arc]
            g.strand(IRON if i%3 else CHITIN,path,
                     [.004]+[.011+.006*sin(j*.64+i)**2 for j in range(14)]+[.003],7)
            if i in (1,3,6):
                # Short split braces. Recess the bolts into the outer face.
                arc=[sign*(.218+j*.073+.106*(i%3)) for j in range(16)]
                rows=[]
                for a in arc:
                    p=point(a,.035)
                    n=V((sin(a),-cos(a),0))
                    rows.append([p+n*(.012*sin(b*tau/12))+V((0,0,.031*cos(b*tau/12))) for b in range(12)])
                pelt.rings(IRON if i!=3 else WORN,rows,sign<0)
                for j in (2,7,13):
                    p=point(arc[j],.045)
                    n=V((sin(arc[j]),-cos(arc[j]),0))
                    g.tube(GREASE,p,p+n*.006,.0084,7)
                    g.tube(WORN,p+n*.005,p+n*.007,.0045,6)
        if i%2:
            g.ellipsoid(PLATE,point(0,.025),(.055,.019,.038),12,8)
    for sign in (-1,1):
        def side(x,y,z):
            return V((sign*x,y,z))
        # The raised edge of the scapula shelters the shoulder socket.
        for i in range(4):
            a=.022*i
            path=[side(.065+a,.896-a,-.768+a),side(.128+a,.943-a*.78,-.586),
                  side(.193+a,1.016-a*.49,-.39+a*.52),side(.232+a,1.01-a,-.312),
                  side(.269+a,.916-a,-.242),side(.268+a,.765-a*.6,-.201),
                  side(.237+a*.58,.658-a*.55,-.241),side(.127+a*.39,.651-a*.239,-.356)]
            cord((DORSAL,HIDE,DORSAL,TENDON)[i],path,
                 [.007,.042,.068-.37*a,.057-a*.22,.056-a*.26,.032,.017,.002],13)
        for j in range(6):
            path=[]
            for k in range(21):
                t=k/20
                z=-.884+.546*t+.014*cos(j+t*3.3)
                a=.061+j*.149+t*t*(.83-.153*j)+.21*sin(t*6.31-.44*j)
                point=back(z,pelt.profile(TRUNK,z),a)
                point.x=sign*(point.x-.007+.003*sin(t*23.14+j))
                path.append(point)
            g.strand((HIDE,DORSAL,SCAR,HIDE,DORSAL,HIDE)[j],path,
                     [.004+(.011+.005*cos(j*.91))*sin(.05*k*pi) for k in range(21)],9)
        # Sinews attached to the dry skin of the lumbar section.
        for j in range(4):
            cord((DORSAL,HIDE)[j%2],
                 [side(.192,.66+j*.039,.288),side(.152,.73+j*.032,.524),
                  side(.169,.817+j*.027,.715),side(.224,.794+j*.019,.902)],
                 [.005,.016,.019,.008])


# Crown top, exposed width and underside at each station of the face.
SKULL = (
    (-1.475,.542,.01,.508),(-1.457,.612,.054,.499),
    (-1.422,.692,.092,.508),(-1.36,.774,.125,.534),
    (-1.282,.843,.156,.574),(-1.213,.885,.171,.611),
    (-1.131,.916,.183,.643),(-1.061,.928,.191,.646),
    (-.99,.922,.174,.595),(-.935,.915,.173,.579),
    (-.865,.927,.182,.573),(-.78,.917,.154,.588),(-.75,.837,.105,.627))


def skull(z, shape, a):
    top,w,under = shape
    s,c = sin(a),cos(a)
    height=(top-under)*.5
    # Jaw muscles in relief behind the rounded, hard leading edge.
    fold=bell((z+.987-.043*s)/.102)*bell((s+.033)/.632)
    ridge=fold*(.014*cos(15.*s+44.*z)+.006*sin(82.*z))
    y=(under+top)*.5+s*height
    return V((c*(w+ridge),y,z))


def crown(z,a,depth=0.):
    top,w,bottom=pelt.profile(SKULL,z)
    # The elongated shield hooks under its leading edge but recedes at
    # each temple, exposing a fold of muscle and the three vents.
    t=(z+1.475)/.425
    scallop=.518*bell((t-.9)/.327)+.245*bell((t-.48)/.22)
    edge=-.487+scallop+.077*sin(t*12)
    theta=a*(pi/2-edge)
    x=sin(theta)*(w+.012+depth)
    if abs(t)<.05:
        x*=.64+7.2*t
    keel=(.012*bell(a/.24)+.006*bell((abs(a)-.593)/.066))*sin(t*pi)
    y=.5*(top+bottom)+cos(theta)*(.5*(top-bottom)+.013+depth)+keel
    return V((x,y,z-.011+depth*(-.91+.91*t)))


def shell():
    ts=[-1.4748+.415*(.5-.5*cos(pi*j/53)) for j in range(54)]
    def edge(t,a):
        return t-.125*(abs(a)**2.26)*bell((t+1.06)/.213)
    for sign in (-1,1):
        grid=[]
        for t in ts:
            grid.append([crown(edge(t,j/24),sign*j/24) for j in range(25)])
        faces=[]
        for q in range(53):
            for j in range(24):
                i=q*25+j
                face=(i,i+25,i+26,i+1)
                faces.append(face if sign>0 else face[::-1])
        g.geom(PLATE,[p for row in grid for p in row],faces,True)
        for a,mat,r in ((.99,IRON,.006),(.953,GREASE,.004),(.608,IRON,.0026),(.031,GREASE,.0019)):
            g.strand(mat,[crown(edge(t,a),sign*a,.001) for t in ts],r,6)
        g.strand(CHITIN,grid[-1],.011,8)
        for a in (.277,.446,.753,.893):
            p0=crown(edge(-1.072,a),sign*a,.002)
            g.ellipsoid(IRON,p0,(.005,.005,.005),7,5)
    g.ellipsoid(PLATE,(0,.525,-1.469),(.03,.035,.017),17,11)
    g.strand(GREASE,[crown(t,0,.001) for t in ts],.0026,7)
    # The narrow amber aperture continues over the scorched centre seam.
    line=[-1.46,-1.455,-1.449,-1.444,-1.439,-1.434]
    g.strand(SLOT,[crown(z,0,.006) for z in line],[.0007,.01,.012,.011,.006,.001],9)
    g.strand(EYE,[crown(z,0,.014) for z in line],[.0003,.0015,.0034,.0021,.0015,.0003],8)
    g.ellipsoid(EYE,crown(-1.45,0,.016),(.0041,.0048,.0034),9,6)


def bite(t,sign,lower):
    # The negative segment sweeps around the arch of the incisors. Both
    # halves meet on the centreline with horizontal tangents.
    if t<0:
        a=(1.+t)*pi*.5
        x=.031*sin(a)
        z=-1.444-.012*cos(a)
        y=.489-.003*cos(a)
        t=0.
    else:
        x=.031+.071*(1.-(1.-t)**3.2)+.022*t
        z=-1.444+.366*t
        y=.489+.158*t-.008*sin(1.64*pi*t)
    if lower:
        x*=.859
        y-=.079-.054*t**1.71+.009*sin(pi*t)
        z+=.017
    return V((sign*x,y,z))


def teeth(rng,lower):
    height=1 if lower else -1
    ts=[i/8 for i in range(-8,0)]+[i/32 for i in range(33)]
    curve=[(1,t) for t in ts[:0:-1]]+[(-1,t) for t in ts]
    rim=[bite(t,sign,lower) for sign,t in curve]
    bulb=[max(0.,t)**3 for sign,t in curve]
    g.strand(LIP,rim,[.013+.019*u+.0015*sin(j*1.48) for j,u in enumerate(bulb)],12)
    edge=[]
    for i,((sign,t),p) in enumerate(zip(curve,rim)):
        a=max(0.,-t)*pi*.5
        out=V((sign*cos(a),0,-sin(a)))
        edge.append(p+out*(.009+.011*bulb[i])+V((0,-height*(.006+.003*sin(i*1.7)),0)))
    g.strand(TENDON,edge,[.004+.006*u+.0018*sin(j*.83)**2 for j,u in enumerate(bulb)],7)
    for sign in (-1,1):
        for i in range(-2,16):
            if i<0:
                t=(-.81 if i==-2 else -.39)+(.081 if lower else 0)
            else:
                t=(i+(.71 if lower else .285)+rng.uniform(-.16,.16))/17.05
            at=bite(t,sign,lower)
            f=max(0.,t)
            at.x-=sign*(.001 if i<0 else .004)
            reach=(.054-.027*f)*rng.uniform(.86,1.16)
            if i in (1,5,10): reach*=1.285
            if i<0: reach*=.916
            lean=rng.uniform(-.068,.104)
            def tip(u):
                return at+V((sign*(lean*u-.114*u*u)*reach,height*u*reach,
                             ((-.036+.103*f)*u+.245*u*u)*reach))
            r=rng.uniform(.008,.0102)*(.8 if i<0 else 1.)
            g.ellipsoid(LIP,tip(.067),(r*1.21,r*1.25,r*1.14),9,5)
            g.strand((22,'977052'),[tip(u) for u in (-.21,.057,.237,.289)],
                     [r*.74,r*1.18,r*1.023,r*.806],9)
            g.strand(TOOTH,[tip(x) for x in (.138,.26,.53,.78,.97,1.)],
                     [r*.98,r,r*.724,r*.465,r*.116,.0004],9)


def head(rng):
    g.set_group('RATCHET_head')
    pelt.skin(DORSAL,SKULL,skull,44,4)
    shell()
    # The oral roof connects the lip to the narrowest part of the snout.
    def mouth(z, dims,a):
        y,w,d=dims
        return V((w*cos(a),y+d*sin(a),z))
    pelt.skin(MOUTH,((-1.464,.504,.009,.014),(-1.45,.512,.042,.026),
               (-1.398,.53,.083,.028),(-1.318,.567,.11,.036),
               (-1.191,.627,.129,.041),(-1.1,.664,.134,.047),
               (-1.014,.651,.077,.029)),mouth,29,3)
    teeth(rng,False)
    for sign in (-1,1):
        for j in range(7):
            a=.011*j
            cord((HIDE,DORSAL,SCAR)[j%3],
                 [(sign*.102,.651+a,-1.139),(sign*(.189-a*.3),.699+a,-1.086),
                  (sign*(.178-a*.2),.779+a,-1.015),(sign*(.13-a*.5),.867+a*.71,-.992),
                  (sign*.054,.915,-.953+a*.29)],
                 [.003,.017,.011+.001*j,.013,.004])
        # A recessed field of three slits. Sink their dark roots into a
        # continuous collar, with only the outer fold standing above it.
        def collar(h,k):
            z=-.89+.082*k+.014*h
            y=.701+.095*h+.009*k
            x=.178+.014*h-.017*h*h-.016*k*k+.006*cos(4.*k+2.*h)
            return V((sign*x,y,z))
        rows=[]
        for j in range(22):
            t=1.996*j/21-.998
            row=[]
            for k in range(22):
                u=tau*k/22
                p=collar(t,cos(u)*(1.-t**6)**.36)
                p.x+=sign*(.031*sin(u)-.016-.015*t**4)
                row.append(p)
            rows.append(row)
        pelt.rings(HIDE,rows,sign<0)
        for h in (-.467,0.,.427):
            path=[collar(h,k*.598) for k in (-1.1,-1.,-.83,-.56,0,.56,.83,1.,1.1)]
            path=[p+V((sign*.016,0,0)) for p in path]
            cord(SLOT,path,[.001,.007,.009,.009,.009,.009,.009,.007,.001],8)
            for d in (-1,1):
                lip=[p+V((sign*(.003-.023*(k/4-1)**4),d*.014,0)) for k,p in enumerate(path)]
                cord(DORSAL if d<0 else HIDE,lip,[.002,.006,.007,.007,.008,.007,.007,.006,.002],8)
        cord(TENDON,[bite(0,sign,False),bite(.27,sign,False),bite(.82,sign,False),(.13*sign,.626,-1.075)],
             [.006,.013,.016,.004])
    g.set_group('RATCHET_jaw')
    mandible=((-1.451,.388,.013,.018),(-1.425,.386,.048,.028),
              (-1.375,.397,.073,.033),(-1.271,.451,.099,.039),
              (-1.151,.537,.123,.049),(-1.075,.605,.125,.065),
              (-1.006,.649,.074,.038))
    pelt.skin(HIDE,mandible,mouth,30,3)
    pelt.skin(MOUTH,((-1.444,.398,.015,.016),(-1.427,.402,.048,.019),
               (-1.36,.421,.078,.017),(-1.244,.484,.092,.024),
               (-1.14,.569,.113,.04),(-1.066,.611,.093,.052)),mouth,28,3)
    # A folded tongue and the corrugated soft palate hide the hard joint
    # at the back of the mouth even at maximum opening.
    for sign in (-1,1):
        cord((22,'612b2b'),[(sign*.006,.397,-1.372),(sign*.022,.445,-1.316),
             (sign*.031,.489,-1.25),(sign*.042,.543,-1.199),
             (sign*.029,.577,-1.149),(0,.61,-1.071)],
             [.012,.026,.033,.043,.064,.039],14)
    g.ellipsoid(MOUTH,(0,.617,-1.074),(.121,.083,.078),19,13)
    teeth(rng,True)
    for sign in (-1,1):
        for i in range(3):
            g.strand((SCAR,HIDE,CHITIN)[i],
                     [bite(j/17,sign,True)+V((sign*(.011-.013*i),-.029-.014*i,0)) for j in range(18)],
                     [.003]+[.012]*16+[.013],8)


def strut(p, q, r, mat=IRON):
    spindle(mat,p,q,((0,.86*r),(.09,1.14*r),(.57,r),(.61,1.1*r),(.69,1.1*r),(.7,.68*r),(.99,.68*r),(1,.81*r)),12)
    v=q-p
    g.tube(WORN,p+v*.715,p+v*.89,r*.703,10)
    g.tube(GREASE,p+v*.14,p+v*.182,r*1.17,10)


def fingers(sign, front):
    x0=(.463 if front else .211)*sign
    depth=-.707 if front else 1.019
    scl=1. if front else .76
    g.ellipsoid(PLATE if front else DORSAL,(x0,.094,depth),(.114*scl,.073,.097),16,10,noise=.034)
    for i in range(4):
        k=i-1.5
        def p(x,y,z):
            return V((x0+sign*scl*k*x,y,depth+scl*(z+abs(k)*.031)))
        a=p(.039,.113,-.029)
        b=p(.065,.076,-.134)
        c=p(.080,.06,-.219)
        d=p(.086,.051,-.266)
        if front:
            for u,v in ((a,b),(b,c)):
                strut(u,v,.022,PLATE)
                g.ellipsoid(IRON,u,(.031,.031,.035),10,7)
                g.tube(WORN,u-V((.032,0,0)),u+V((.032,0,0)),.013,8)
                g.tube(GREASE,u-V((.033,0,0)),u+V((.033,0,0)),.0075,6)
            g.strand(GREASE,[a+V((0,.025,0)),b+V((0,.026,0)),c+V((0,.025,0))],.007,6)
        else:
            cord(HIDE,[p(.029,.115,.019),a,b,c,d],[.04,.041,.036,.032,.019],10)
            cord(SCAR,[p(.025,.139,.012),a+V((0,.032,0)),b+V((0,.032,0)),c+V((0,.025,0))],[.006,.012,.011,.005])
        g.ellipsoid(CHITIN,c,(.029,.032,.036),10,6)
        g.ellipsoid(GREASE if front else SLOT,p(.072,.026,-.173),(.03*scl,.025,.079*scl),12,6)
        cord(TALON,[c,p(.082,.061,-.258),p(.085,.039,-.292),p(.089,.003,-.314)],
             [.029*scl,.024*scl,.014*scl,.001],10)
        cord(CHITIN,[c+V((0,.021,0)),p(.082,.079,-.258),p(.086,.05,-.292),p(.089,.004,-.314)],
             [.005,.006,.004,.0006],5)


def foreleg(sign):
    s=sign
    shoulder=V((s*.267,.758,-.339))
    elbow=V((s*.396,.467,-.177))
    wrist=V((s*.46,.219,-.594))
    for a,b,r in ((shoulder,elbow,.041),(elbow,wrist,.036)):
        along=(b-a).normalized()
        normal=along.cross(V((s,0,0))).normalized()
        other=normal.cross(along)
        g.tube(GREASE,a,b,r*1.47,12)
        for k in range(4):
            phi=k*pi*.5+.28
            offset=r*1.46*(cos(phi)*normal+sin(phi)*other)
            p=a+offset
            q=b+.702*offset
            strut(p,q,r*(.58 if k%2 else .72),IRON if k%2 else PLATE)
        for j in range(4):
            phi=j*pi*.5+.895
            offset=r*1.748*(cos(phi)*normal+sin(phi)*other)
            cord(TENDON if j%3 else GREASE,[a,a+offset+along*.084,a.lerp(b,.56)+offset*1.216,
                 b+offset*.96-along*.076,b],[.016,.012,.011,.009,.007])
    bearing(shoulder,s,.122)
    bearing(elbow,s,.078)
    bearing(wrist,s,.073)
    g.ellipsoid(DORSAL,(s*.272,.848,-.361),(.127,.166,.167),21,12,noise=.049)
    for j in range(4):
        cord((TENDON,CHITIN,IRON,GREASE)[j],
             [(s*.215,.885,-.244),(s*.344,.93-j*.018,-.327),
              (s*.375,.867-j*.021,-.447),(s*.364,.768-j*.015,-.453),
              (s*.328,.687-j*.011,-.371),(s*.301,.684,-.303)],
             [.003,.019,.021,.016,.013,.006],9)
    for s1 in (-1,1):
        g.tube(IRON,wrist+V((.046*s1,0,0)),(.461*s+.061*s1,.094,-.731),.031,11,end=.025)
    fingers(s,True)


# The steep thigh folds forward over the long, shallow shank. Loft the
# latter along Z, so it can fold back without stretching a knee cross section
# all the way to the ankle. The small Achilles ridge spans both joins.
THIGH=(
    (.399,.191,.739,.024,.031), (.421,.193,.734,.071,.093),
    (.464,.198,.724,.103,.119), (.513,.195,.71,.118,.142),
    (.606,.197,.715,.141,.157), (.691,.176,.779,.149,.182),
    (.781,.166,.825,.146,.18), (.852,.148,.831,.121,.158),
    (.902,.133,.81,.077,.112), (.931,.111,.784,.015,.027))
SHANK=(
    (.662,.191,.504,.059,.061),(.748,.194,.486,.107,.087),
    (.827,.202,.454,.103,.083),(.929,.213,.417,.076,.061),
    (1.024,.222,.389,.054,.044),(1.104,.216,.36,.053,.047),
    (1.154,.209,.339,.058,.055),(1.191,.208,.332,.04,.041),
    (1.207,.206,.326,.012,.009))
PASTERN=(
    (.048,.215,1.004,.059,.069),(.081,.217,1.032,.084,.093),
    (.139,.222,1.053,.068,.068),(.198,.224,1.074,.046,.051),
    (.269,.218,1.113,.039,.05),(.315,.214,1.144,.05,.056),
    (.339,.21,1.151,.054,.049),(.371,.21,1.135,.035,.028))


def hindleg(sign):
    def section(y,dims,a):
        x,z,w,d=dims
        c,s=cos(a),sin(a)
        thigh=bell((y-.661)/.237)
        ridge=.017*thigh*bell((s+.358-1.9*(y-.634))/.27)
        notch=.013*thigh*bell((s-.115-1.6*(y-.6))/.17)
        hock=bell((y-.227)/.106)
        w+=ridge-notch+.007*hock*cos(a*6)+.003*sin(a*11+27*y)
        return V((sign*(x+w*c),y,z+d*s))
    def lower(z,dims,a):
        x,y,w,d=dims
        ridge=.0057*bell((z-.936)/.22)*sin(5.*a+8.*z)
        return V((sign*(x+(w+ridge)*cos(a)),y+(d+ridge)*sin(a),z))
    pelt.skin(HIDE,THIGH,section,36,4,reverse=sign>0)
    pelt.skin(HIDE,SHANK,lower,25,4,reverse=sign<0)
    pelt.skin(HIDE,PASTERN,section,24,3,reverse=sign>0)
    # Follow the inner and outer muscle bellies instead of running parallel
    # strips over the entire limb.
    for j in range(4):
        path=[]
        for k in range(21):
            t=k/20
            y=.89-.457*t
            a=.65-.181*j-1.71*sin(pi*t*.718)+.62*t*t
            pt=section(y,pelt.profile(THIGH,y),a)
            pt.x-=sign*(.011+.0022*j)
            path.append(pt)
        g.strand((HIDE,DORSAL,HIDE,SCAR)[j],path,
                 [.004+(.017+.003*cos(j))*sin(pi*k/20) for k in range(21)],9)
    for j in range(3):
        a=.015*j
        path=[(sign*(.226+a),.549,.723),(sign*(.277+a),.477,.818),
              (sign*(.279+a*.45),.419-a, .933),(sign*(.259+a*.49),.383-a,1.067),
              (sign*(.249+a*.17),.345-a,1.148),(sign*(.246+a*.32),.281,1.132),
              (sign*(.248+a*.49),.185,1.093),(sign*(.24+a),.111,1.053)]
        cord((HIDE,DORSAL,SCAR)[j],path,[.006,.016,.014,.012,.013,.009,.01,.004])
    for dx in (-.023,.023):
        cord(DORSAL,[(sign*(.21+dx),.361,1.13),(sign*(.212+dx),.302,1.187),
                     (sign*(.214+dx),.195,1.131),(sign*(.218+dx),.106,1.099)],
             [.008,.013,.009,.006])
    fingers(sign,False)


def build():
    rng=Random(167125)
    previous=g.prefix
    try:
        g.set_group('RATCHET_body')
        trunk(rng)
        head(rng)
        for sign,letter in ((-1,'L'),(1,'R')):
            g.set_group('RATCHET_F'+letter)
            foreleg(sign)
            g.set_group('RATCHET_B'+letter)
            hindleg(sign)
    finally:
        g.set_group(previous)
