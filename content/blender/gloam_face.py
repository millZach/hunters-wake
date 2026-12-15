"""Feline muzzle, moving mandible and asymmetric orbital inlay for Gloam."""
from math import cos, exp, pi, sin, tau

from mathutils import Vector as V

import geometry as g
import pelt
from pelt import front, rings

_GUM = (22, '522b28')
_WET = (22, '191316')
_FOLD = (22, '33272a')
_TEETH = (22, 'c9b38e')
_THROAT = (22, '100b0c')
_LIGHT = (10, 'e7eeef')
_DARK = (6, '3b3330')
_ALLOY = (6, '63554c')
_RIM = (6, '9d8b79')
_SCAR = (22, '8b5850')


def _bell(x):
    return exp(-x*x)


def _skull(rng, coat):
    keys = (
        # Depth, bottom of cheek, ridge, half width.
        (-1.317,.588,.630,.016), (-1.305,.555,.647,.060),
        (-1.288,.537,.652,.087), (-1.266,.536,.665,.102),
        (-1.242,.540,.683,.109), (-1.218,.550,.715,.116),
        (-1.196,.548,.756,.139), (-1.165,.547,.802,.158),
        (-1.136,.537,.838,.174), (-1.107,.520,.861,.182),
        (-1.075,.511,.877,.187), (-1.030,.507,.895,.185),
        (-.963,.512,.915,.182), (-.891,.548,.919,.164),
        (-.802,.625,.897,.127), (-.762,.670,.833,.071))

    def section(z,dims,a):
        low, high, width = dims
        s,c = sin(a),cos(a)
        depth = (high-low)*.5
        t = (high+low)*.5
        y = t+depth*s
        x = width*c
        nose = _bell((z+1.275)/.047)
        bridge = _bell((z+1.225)/.066)*_bell(x/.036)*max(0.,s)
        lip = _bell((abs(x)-.056)/.031)*max(0.,-s)
        cheek = _bell((z+1.145)/.069)*_bell((y-.633)/.048)
        brow = _bell((z+1.165)/.044)*_bell((y-.762)/.043)
        socket = _bell((y-.714-.32*(abs(x)-.09))/.023)*_bell((z+1.20)/.031)
        x = c*(width+.014*cheek+.010*brow-.009*socket-.013*max(0.,s)*nose)
        y += .018*bridge-.014*lip*nose+.009*brow
        pad = _bell((abs(x)-.053)/.031)*_bell((y-.584)/.032)*nose
        return V((x, y, z+.009*socket-.009*cheek-.010*brow-.012*pad))

    def brush(p, n):
        if p.z < -1.296 or (p.z < -1.11 and abs(p.x) < .139 and .674 < p.y < .767):
            return None
        length = .011+.033*max(0.,min(1.,(p.z+1.253)*4.7))
        tuft = -.52 if p.y < .707 else .36
        shade = min(5,max(0,round(rng.gauss(2.25+n.y*.5,1.22))))
        return V((p.x*6.,tuft,1.01)), length*1.13, shade

    rows = pelt.skin(coat[2], keys, section, 64)
    pelt.groom(rows,rng,1562,brush,coat=coat)
    return pelt.surface(rows)


def _ridges(skin, rng, coat):
    # Muscular brows close over the upper half of each orbit. The bridge
    # rises in short folds where the whisker pads gather into the snarl.
    for side in (-1,1):
        path = []
        for i in range(26):
            t = i/25
            x = .018+.107*t
            y = .701+.049*t+.006*sin(pi*t)
            if side>0:
                y += .015+.009*sin(pi*t)
            path.append(front(skin,side*x,y,-.004+.007*sin(pi*t)))
        g.strand(coat[2],path,[.002+.009*sin(pi*i/25) for i in range(26)],12)
        for j in range(148):
            i = rng.randint(0,24)
            base = path[i].lerp(path[i+1],rng.random())
            p = base+V((0,rng.uniform(-.01,.014),-.009*sin(pi*i/25)))
            d = V((rng.uniform(.01,.025)*side,rng.uniform(.008,.02),.007))
            pelt.lock(coat[rng.choice((1,2,2,2,3,4))],p,p+d*.43+V((0,.004,-.003)),
                      p+d,V((side*.41,.18,-.91)),.0023,.0026,.21)
        for k in range(4):
            crease = []
            for i in range(15):
                t = i/14
                x = .005+.043*t
                y = .644+.011*k+.008*t+.003*sin(t*pi*1.28+.56*k)
                crease.append(front(skin,x*side,y,-.0019+.0011*sin(pi*t)))
            g.strand(coat[1 if k%2 else 3],crease,
                     [.0003+.0021*sin(pi*i/14) for i in range(15)],7)
        for k in range(3):
            # Long guard hairs extend the cheeks behind the jaw hinge.
            for _ in range(64):
                x = side*rng.uniform(.112,.148)
                y = rng.uniform(.61,.688)+k*.012
                q = front(skin,x,y,.0013)
                wind = V((side*.031,-.026-.009*k,.038))
                d = wind*rng.uniform(.65,1.33)
                pelt.lock(coat[rng.choice((1,2,2,3,3,4))],q,q+d*.51+V((side*.004,0,-.002)),
                          q+d,V((side*.8,.02,-.52)),.0027,.0036,-.35)


def _living_eye(skin, rng, coat):
    # Form the wet edge and both eyelids on the same almond-shaped globe.
    def surface(x,y,rise):
        return front(skin,-.089-x,.706+y+.421*x,rise)
    def contour(a):
        c,s = cos(a),sin(a)
        return .0236*c,(.0087 if s>0 else .0126)*s*(1-.19*c*c)
    def lens(x,y):
        return .012+.0074*(1-(x/.024)**2-(y/.0145)**2)
    def at(a,r):
        x,y = contour(a)
        u,v = cos(a)*.0048-.002, sin(a)*.0094
        if r <= 1:
            x,y = (u+.002)*r-.002,v*r
        else:
            x,y = u+(x-u)*(r-1),v+(y-v)*(r-1)
        return surface(x,y,lens(x,y))
    angles = [tau*j/40 for j in range(40)]
    rows = [[at(a,r) for a in angles] for r in (.02,.67,1.,1.23,1.53,1.84,2.)]
    rings((10,'0d0b0c'),rows[:3],True,'start')
    rings((10,'c29251'),rows[2:4],True,False)
    rings((10,'dbb678'),rows[3:5],True,False)
    rings((10,'ad885e'),rows[4:6],True,False)
    rings((10,'31211b'),rows[5:],True,False)
    for a in angles:
        g.strand((10,'987143') if rng.random() > .5 else (10,'e2c591'),
                 [at(a,r)+V((0,0,-.00028)) for r in (1.06,1.27,rng.uniform(1.48,1.84))],
                 (.0006,.00039,.0001),4)
    for x,y,r in ((.005,.003,.0029),(.009,.001,.00086),(-.008,-.004,.00094)):
        g.ellipsoid(_LIGHT,surface(x,y,lens(x,y)+.0018),(r,r*.71,r*.81),9,6)
    margin = [rows[-1]]
    for width,height,rise in ((.002,.001,.013),(.004,.003,.014),
                              (.007,.007,.009),(.012,.012,.001),(.017,.018,-.009)):
        edge = []
        for a in angles:
            x,y = contour(a)
            edge.append(surface(x+cos(a)*width,y+sin(a)*height,rise+.007*max(0.,sin(a))))
        margin.append(edge)
    rings(_WET,margin[:3],True,False)
    rings(coat[1],margin[2:],True,False)
    for j in range(90):
        a = rng.random()*pi
        x,y = contour(a)
        p = surface(x+cos(a)*.007,y+.008*sin(a),.015+sin(a)*.004)
        d = V((-.013, rng.uniform(.004,.016), .010))
        pelt.lock(coat[rng.choice((1,2,2,3,4))],p,p+d*.43+V((0,.004,-.004)),p+d,
                  V((-.1,0,-1)),.0015,.0023,-.23)


def _inlay(skin, rng):
    # Seat the outer fairing in the brow and follow the exposed cheekbone.
    # Recessed lenses have their own circular sockets independent of the scar.
    rim = ((.039,.718),(.043,.736),(.064,.757),(.091,.771),(.114,.769),
           (.128,.754),(.134,.729),(.136,.711),(.149,.684),(.129,.681),
           (.112,.674),(.095,.654),(.079,.646),(.061,.651),(.044,.668),(.035,.693))
    mid = (.088,.706)
    def ring(scale,raise_by):
        result = []
        for x,y in rim:
            result.append(front(skin,mid[0]+(x-mid[0])*scale,mid[1]+(y-mid[1])*scale,raise_by))
        return result
    rows = [ring(scale,h) for scale,h in (
        (.08,.015),(.37,.014),(.67,.014),(.76,.014),(.86,.016),
        (.93,.017),(.973,.015),(1.,.007),(1.035,-.011))]
    rings(_DARK,rows[:4],True,'start')
    rings(_ALLOY,rows[3:6],True,False)
    rings(_RIM,rows[5:7],True,False)
    rings(_DARK,rows[6:],True,False)
    for scale,height,mat,radius in ((.78,.015,_RIM,.0013),(.99,.013,_ALLOY,.0018)):
        edge = ring(scale,height)
        g.strand(mat,edge+[edge[0]],radius,6)
    for u,v in ((.047,.72),(.125,.739),(.133,.693),(.084,.656)):
        p = front(skin,u,v,.0165)
        n = V((.59,.13,-.80))
        g.tube(_DARK,p,p+n*.004,.0053,9)
        g.tube(_RIM,p+n*.004,p+n*.005,.0029,6)
    # Break up the boundary with uneven scar tissue. Short wet hairs grow
    # over the metal from the temple, brow and lower cheek.
    for a,b in ((0,7),(9,15)):
        edge=ring(.975,.0154)
        skinPath=[]
        for i in range(a,b):
            for j in range(10):
                p=edge[i].lerp(edge[(i+1)%len(edge)],j/10)
                skinPath.append(p+V([rng.uniform(-.0011,.0011) for _ in range(3)]))
        # Puckered skin covers the buried flange. Vary both the thickness
        # and the line of the split, letting the hair interrupt the seam.
        pull=V((.39,.21,-.89))
        scar=[p+pull*(.001+.0025*sin(i*.15)+.0016*sin(i*.64))
              for i,p in enumerate(skinPath)]
        radii=[(.0039+.0035*sin(.16*i+.23)**2+.0015*cos(i*.51))
               *min(1.,(i+1)/7,(len(skinPath)-i)/6) for i in range(len(skinPath))]
        g.strand(_SCAR,scar,radii,8)
        g.strand(_FOLD,[p+pull*(.0023+r*.38) for p,r in zip(scar,radii)],
                 [r*.29 for r in radii],5)
        for j,p in enumerate(scar):
            m=V((mid[0]-p.x,mid[1]-p.y,0)).normalized()
            d=V((m.y,-m.x,.07))
            if rng.random()<.42:
                g.strand(_FOLD,[p+m*.003+pull*.005,p-.006*m-.003*d+pull*.003,
                         p-.019*m+.002*d+V((0,0,.014))],[.0011,.0037,.00036],6)
            for k in range(3):
                start=p-.014*m+V((0,0,.012))
                end=p+m*rng.uniform(-.003,.014)-d*rng.uniform(.003,.023)+pull*.009
                pelt.lock((17,rng.choice(('1a1617','2d2525','342922'))),start,
                          start.lerp(end,.54)+V((0,0,-.004)),end,V((.37,.16,-.916)),
                          rng.uniform(.00069,.00156),.0021,.23*sin(j*1.42+k))
    for x,y,r in ((.091,.717,.0315),(.077,.673,.016),(.052,.697,.012)):
        # A local basis keeps the concentric steel rims round in profile.
        center = front(skin,x,y,.022)
        n = V((.565,.185,-.804)).normalized()
        u = V((-n.z,0,n.x)).normalized()
        v = n.cross(u)
        def at(a,s,h):
            return center+r*(u*cos(a)*s+v*sin(a)*s+n*h)
        rows = [[at(tau*j/32,s,h) for j in range(32)] for s,h in (
            (.025,.509),(.26,.481),(.43,.423),(.59,.314),(.67,.231),(.69,.126),
            (.75,.132),(.76,.302),(.80,.341),(.89,.330),(.976,.240),(1.,.075),(1.,-.803))]
        rings((10,'2c080b'),rows[:3],True,'start')
        rings((10,'751817'),rows[2:4],True,False)
        rings((10,'401b19'),rows[3:5],True,False)
        rings(_WET,rows[4:7],True,False)
        rings(_DARK,rows[6:9],True,False)
        rings(_RIM,rows[8:10],True,False)
        rings(_ALLOY,rows[9:],True,False)
        for j in range(9):
            a = tau*j/9+.17
            g.strand((10,'ac3024'),[at(a-.12,.23,.498),at(a,.39,.462),at(a+.17,.52,.38)],
                     [r*.025,r*.04,r*.015],5)
        for a,s,h,ratio in ((4.25,.414,.47,.109),(4.64,.369,.452,.046),(1.02,.52,.364,.066)):
            q = r*ratio
            g.ellipsoid(_LIGHT,at(a,s,h),(q,q*.84,q*.91),9,6)


def _ear(sign, rng, coat):
    # Folded auricle with a turned rim and the lower lobe tucked under the fur.
    center = V((sign*.156,.828,-1.02))
    u = V((sign*.72,-.19,.66)).normalized()
    v = V((sign*.36,.91,.23)).normalized()
    n = V((sign*.609,.103,-.785)).normalized()
    def pt(a,r,d):
        w = max(0.,sin(a))
        x,y = cos(a)*(.059-.019*w),sin(a)*(.053+.036*w)
        return center+r*(x*u+y*v)+n*(d-.033*w*w-.009*max(0.,cos(a)))
    rows = [[pt(tau*i/30,r,d) for i in range(30)] for r,d in (
        (.035,-.019),(.41,-.011),(.73,.006),(.83,.023),(.937,.021),
        (1.,.01),(.93,-.007),(.65,-.024),(.028,-.031))]
    rings(_FOLD,rows[:3],sign<0,'start')
    rings(coat[1],rows[2:5],sign<0,False)
    rings(coat[3],rows[4:],sign<0,False)
    g.strand(coat[3],[pt(a*.115,.65,.014) for a in range(-14,16)],.005,7)
    for i in range(138):
        a = rng.uniform(-.58*pi,1.34*pi)
        r = rng.uniform(.71,.99)
        p = pt(a,r,.017)
        delta = u*.004+v*rng.uniform(.01,.019)-n*.014
        pelt.lock(coat[rng.choice((1,2,3,4))],p,p+delta*.46+n*.003,p+delta,n,.0014,.002,.1)
        if i%4==0:
            g.strand(coat[5],[pt(a,.72,.018),pt(a+.12,.55,.023),pt(a+.22,.36,.027)],
                     [.001,.00065,.0001],4)


def _nose(skin):
    # The alae and the centre crease descend from a broad, leathery nasal pad.
    def contour(a,scale,project):
        s,c = sin(a),cos(a)
        y = .611+scale*(.021*s+.008*c*c-.011*max(0.,-s)**3)
        x = c*(.049+.014*s)*scale
        return V((x,y,-1.32-project+.011*c*c*scale))
    rows = [[contour(tau*i/36,k,h) for i in range(36)] for k,h in
            ((.032,.010),(.41,.010),(.69,.009),(.928,.006),(1.,-.001),(.91,-.027))]
    rings((22,'292426'),rows)
    for s in (-1,1):
        def ala(a,k,d):
            c,t = cos(a),sin(a)
            return V((s*(.031+.014*k*c),.613+.007*k*t+.005*k*c,
                      -1.326+.008*k*c-d))
        cups = [[ala(tau*i/24,k,d) for i in range(24)] for k,d in
                ((.011,.002),(.43,.0017),(.87,.003),(1.,.0045),(1.32,.006),(1.49,-.002))]
        rings((22,'090707'),cups[:4],s<0,'start')
        rings((22,'322d2e'),cups[3:],s<0,False)
    g.strand(_WET,[(0,.616,-1.331),(0,.592,-1.3315),(0,.579,-1.326),
                   (0,.565,-1.309),front(skin,0,.555,.003)],
             [.0006,.0016,.002,.0024,.0035],7)


def _cheek(sign,rng,skin,coat):
    # Whisker pads, four offset rows of follicles and long undulating whiskers.
    for j in range(4):
        for k in range(6):
            x = sign*(.031+.011*k+.005*(j%2))
            y = .563+.012*j+.0013*k
            p = front(skin,x,y,.002)
            g.ellipsoid(coat[1],p,(.0036,.0028,.0038),7,5)
            if (k+j)%2 or (k==0 and j==0):
                continue
            length = rng.uniform(.112,.19)
            droop = rng.uniform(.02,.081)
            path = []
            for i in range(10):
                t = i/9
                path.append(p+V((sign*length*t, .027*sin(t*2.71)+.022*t*(j-1)-droop*t*t,
                                 -.045*sin(2.74*t)-.022*t)))
            g.strand((22,'887f71'),path,[.00071*(1.-.93*i/9) for i in range(10)],4)
    for _ in range(6):
        p = front(skin,sign*rng.uniform(.083,.110),rng.uniform(.771,.790),.007)
        g.strand(coat[5],[p,p+V((.021*sign,.039,-.012)),
                          p+V((.063*sign,.069,-.005))],[.0009,.00054,.0001],4)


def _incisor(sign,index,low):
    # Paired incisors are shallow wedges with a darker neck and a worn
    # cutting edge. Set the larger lateral teeth a little further back.
    r=(.0054,.0059,.0071)[index]*(.886 if low else 1.)
    x=sign*((.0052,.0156,.027)[index] if low else (.0059,.0178,.0308)[index])
    z=(-1.257 if low else -1.281)+(.001,.0027,.0071)[index]
    y=(.504 if low else .541)+index*.0006*sign
    h=(1 if low else -1)*((.014,.0154,.0171)[index]+.0011*sin(index*18+sign))
    g.ellipsoid(_GUM,(x,y,z),(r*1.33,.0067,r*1.37),10,7,noise=.13)
    rows=[]
    for t,w,d in ((-.22,.7,.8),(.18,.94,1.),(.34,1.,.96),(.684,1.05,.79),
                  (.897,1.01,.59),(.977,.81,.43),(1.,.613,.26)):
        row=[]
        for j in range(12):
            a=tau*j/12
            u,v=cos(a),sin(a)
            worn=.0019*(u*u+.23*sin(a*4+index)) if t>.82 else 0.
            row.append(V((x+r*w*u-.0017*sign*t,y+h*t+(-worn if low else worn),
                          z+r*d*v-.0038*t+.0019*u*sign)))
        rows.append(row)
    rings((22,'947052'),rows[:3],low,'start')
    rings(_TEETH,rows[2:],low)


def _lip(sign,low):
    # Fold the edge back into a soft cheek at both ends. The two narrow
    # ridges wet on the inside of the lip follow the same curved profile.
    if low:
        keys=((0.,.499,-1.269,.004),(.024,.496,-1.265,.005),(.054,.499,-1.239,.006),
              (.072,.506,-1.195,.007),(.083,.518,-1.154,.009),(.091,.538,-1.124,.011),
              (.105,.56,-1.066,.004))
    else:
        keys=((0.,.542,-1.291,.004),(.021,.534,-1.288,.005),(.048,.533,-1.281,.006),
              (.068,.538,-1.262,.005),(.082,.547,-1.224,.008),(.096,.557,-1.181,.008),
              (.105,.566,-1.151,.009),(.117,.582,-1.132,.002))
    points=[]
    for i in range(35):
        x=keys[-1][0]*i/34
        y,z,r=pelt.profile(keys,x)
        y+=.0016*sin(x*233+sign*2.46)+.00066*cos(z*442)
        points.append((V((sign*x,y,z)),r))
    g.strand(_WET,[p for p,r in points],[r for p,r in points],11)
    for j in range(2):
        path=[p+V((sign*r*.19,(.44+.51*j)*r*(1 if low else -1),-.61*r)) for p,r in points]
        g.strand(_FOLD if not j else _GUM,path,
                 [r*(.42 if not j else .203) for p,r in points],7)
    for j in range(10):
        p,r=points[17+j]
        offset=V((.0027*sign,(-1 if low else 1)*r*.96,-r*.32))
        g.strand(_FOLD,[p,p+offset,p+offset*1.74+V((0,0,.002))],
                 [.0029,.0024,.00031],6)


def _mouth(coat):
    # Inner palate and upper lip stay with the cranium. Each tooth emerges
    # from the gum, leaving a full dark cavity as the mandible opens.
    g.ellipsoid(_THROAT,(0,.55,-1.182),(.098,.039,.117),26,12)
    for s in (-1,1):
        _lip(s,False)
        for k in range(3):
            _incisor(s,k,False)
        g.strand(_GUM,[(s*x,y,z) for x,y,z in (
            (0,.542,-1.277),(.036,.541,-1.269),(.061,.538,-1.248),
            (.071,.543,-1.211),(.087,.552,-1.179),(.089,.554,-1.139))],
            [.005,.007,.0148,.014,.012,.008],12)
        for k in range(3):
            r=.0107+.0021*sin(k+1.3*s)
            x=s*(.075+.0056*k)
            z=-1.211+.021*k
            g.strand(_TEETH,[(x,.544,z),(x,.53+.003*k,z),(x*.984,.51+.004*k,z+.004),
                     (x*.978,.505+.0039*k,z+.009)],[r*.68,r,r*.376,.00087],10)
        main=[(s*x,y,z) for x,y,z in (
             (.064,.548,-1.238),(.064,.537,-1.242),(.063,.526,-1.243),(.061,.51,-1.239),
             (.058,.49,-1.231),(.054,.479,-1.221),(.052,.473+.002*s,-1.211))]
        g.strand((22,'a68662'),main[:3],[.017,.0158,.014],16)
        g.strand(_TEETH,main[1:],[.0155,.014,.0113,.0061,.0031,.00061],16)
        g.strand((22,'ded0b3'),[(s*.071,.53,-1.255),(s*.069,.511,-1.248),
                  (s*.062,.491,-1.235),(s*.054,.48,-1.223)],[.0004,.0011,.0008,.0002],6)
    g.set_group('GLOAM_jaw')
    keys = ((-1.279,.482,.011,.013),(-1.264,.478,.027,.037),
            (-1.236,.474,.034,.066),(-1.202,.472,.039,.075),
            (-1.161,.48,.043,.088),(-1.108,.51,.061,.106),
            (-1.038,.556,.065,.113),(-.987,.581,.044,.087))
    rows = pelt.skin(coat[1],keys,lambda z,k,a: V((k[2]*cos(a),k[0]+k[1]*sin(a),z)),32)
    g.ellipsoid(_GUM,(0,.509,-1.194),(.064,.013,.075),24,11)
    g.ellipsoid(_THROAT,(0,.532,-1.105),(.086,.057,.061),24,11)
    for s in (-1,1):
        _lip(s,True)
        for j in range(3):
            _incisor(s,j,True)
        g.strand(_GUM,[(s*x,y,z) for x,y,z in (
                 (0,.503,-1.251),(.033,.507,-1.24),(.049,.509,-1.224),
                 (.06,.515,-1.194),(.072,.526,-1.139))],
                 [.006,.009,.012,.011,.008],11)
        g.strand(_TEETH,[(s*.046,.504,-1.229),(s*.046,.516,-1.233),
                         (s*.044,.532,-1.231),(s*.042,.54,-1.225),
                         (s*.041,.546,-1.222)],[.0085,.0091,.0052,.0026,.00053],12)
        for j in range(3):
            x=s*(.053+.006*j)
            z=-1.199+.021*j
            g.strand(_TEETH,[(x,.515,z),(x,.528+.002*j,z-.003),(x*.951,.535+.004*j,z+.002)],
                     [.008,.006,.00063],8)
    tongue = ((-1.238,.517,.003,.011),(-1.226,.518,.008,.028),
              (-1.211,.519,.012,.033),(-1.169,.526,.014,.041),
              (-1.141,.53,.017,.045),(-1.098,.540,.030,.059))
    def blade(z,k,a):
        x = k[2]*cos(a)
        t = .003*sin(84*z+5*cos(a))
        return V((x,k[0]+k[1]*sin(a)-.004*_bell(x/.006)+t,z))
    pelt.skin((22,'73373c'),tongue,blade,26)
    g.strand(_GUM,[(0,.524,-1.214),(0,.532,-1.177),(0,.543,-1.123)],.0013,5)
    return rows


def build(rng,coat):
    g.set_group('GLOAM_head')
    skin = _skull(rng,coat)
    _ridges(skin,rng,coat)
    _living_eye(skin,rng,coat)
    _inlay(skin,rng)
    _nose(skin)
    for sign in (-1,1):
        _ear(sign,rng,coat)
        _cheek(sign,rng,skin,coat)
    jaw = _mouth(coat)
    def brush(p,n):
        if n.y>0:
            return None
        return V((p.x*4,-.72,.69)),.028,rng.choice((1,1,2,2,3,4))
    pelt.groom(jaw,rng,217,brush,coat=coat)
