"""Feline muzzle, moving mandible and asymmetric orbital inlay for Gloam."""
from math import cos, exp, pi, sin, tau

from mathutils import Vector as V

import geometry as g
import pelt
from pelt import front, rings

_GUM = (22, '522b28')
_WET = (22, '191316')
_FOLD = (22, '33272a')
_TEETH = (22, 'c8aa7c')
_THROAT = (22, '100b0c')
_LIGHT = (10, 'e7eeef')
_DARK = (6, '3b3330')
_ALLOY = (6, '63554c')
_RIM = (6, '9d8b79')
_SCAR = (22, '67403a')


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
        (.08,.017),(.37,.016),(.67,.016),(.76,.017),(.86,.026),
        (.93,.031),(.973,.030),(1.,.023),(1.035,-.011))]
    rings(_DARK,rows[:4],True,'start')
    rings(_ALLOY,rows[3:6],True,False)
    rings(_RIM,rows[5:7],True,False)
    rings(_DARK,rows[6:],True,False)
    for scale,height,mat,radius in ((.78,.021,_RIM,.0017),(.99,.022,_ALLOY,.0021)):
        edge = ring(scale,height)
        g.strand(mat,edge+[edge[0]],radius,6)
    for u,v in ((.047,.72),(.125,.739),(.133,.693),(.084,.656)):
        p = front(skin,u,v,.029)
        n = V((.59,.13,-.80))
        g.tube(_DARK,p,p+n*.004,.0053,9)
        g.tube(_RIM,p+n*.004,p+n*.005,.0029,6)
    for a,b in ((0,7),(10,16)):
        path = ring(1.01,.013)
        pieces = []
        for i in range(a,b):
            for j in range(6):
                p = path[i].lerp(path[(i+1)%len(path)],j/6)
                pieces.append(p+V([rng.uniform(-.002,.002) for _ in range(3)]))
        g.strand(_SCAR,pieces,[rng.uniform(.0035,.0095) for _ in pieces],7)
        for j,p in enumerate(pieces):
            if rng.random()<.36:
                g.ellipsoid(_SCAR,p+V((.003,.004,-.004)),(.006,.005,.006),7,4,.24)
            if rng.random()<.33:
                g.strand(_FOLD,[p+V((.007,.001,-.002)),p+V((0,-.002,-.009)),
                                p+V((-.005,-.009,-.006))],[.001,.0025,.0006],5)
    for x,y,r in ((.091,.717,.031),(.077,.673,.016),(.052,.697,.012)):
        # A local basis keeps the concentric steel rims round in profile.
        center = front(skin,x,y,.029)
        n = V((.565,.185,-.804)).normalized()
        u = V((-n.z,0,n.x)).normalized()
        v = n.cross(u)
        def at(a,s,h):
            return center+r*(u*cos(a)*s+v*sin(a)*s+n*h)
        rows = [[at(tau*j/32,s,h) for j in range(32)] for s,h in (
            (.025,.509),(.26,.481),(.43,.423),(.59,.314),(.67,.231),(.69,.126),
            (.75,.132),(.76,.302),(.80,.341),(.89,.330),(.976,.240),(1.,.075),(1.,-.803))]
        rings((10,'4d0c0a'),rows[:3],True,'start')
        rings((10,'a22218'),rows[2:4],True,False)
        rings((10,'401b19'),rows[3:5],True,False)
        rings(_WET,rows[4:7],True,False)
        rings(_DARK,rows[6:9],True,False)
        rings(_RIM,rows[8:10],True,False)
        rings(_ALLOY,rows[9:],True,False)
        for j in range(6):
            a = tau*j/6+.17
            g.strand((10,'e04428'),[at(a-.12,.23,.498),at(a,.39,.462),at(a+.17,.52,.38)],
                     [r*.025,r*.04,r*.015],5)
        for a,s,h,ratio in ((4.25,.414,.47,.085),(4.64,.369,.452,.038),(1.02,.52,.364,.047)):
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


def _mouth(coat):
    # Inner palate and upper lip stay with the cranium. Each tooth emerges
    # from the gum, leaving a full dark cavity as the mandible opens.
    g.ellipsoid(_THROAT,(0,.55,-1.182),(.098,.039,.117),26,12)
    for s in (-1,1):
        g.strand(_WET,[(s*x,y,z) for x,y,z in (
            (.001,.546,-1.296),(.039,.53,-1.287),(.067,.531,-1.265),(.087,.539,-1.224),
            (.097,.547,-1.181),(.105,.567,-1.146),(.116,.578,-1.135))],
            [.006,.008,.010,.009,.008,.009,.002],8)
        g.strand(_GUM,[(s*.058,.548,-1.247),(s*.067,.546,-1.24),(s*.072,.544,-1.193)],.011,9)
        for k in range(3):
            g.strand(_TEETH,[(s*(.009+.014*k),.553,-1.279+.003*k),
                             (s*(.009+.014*k),.532-.001*k,-1.279+.003*k),
                             (s*(.009+.014*k),.527-.002*k-.00061*k*s,-1.277+.003*k)],
                      [.008,.006,.003],8)
        for k in range(3):
            g.strand(_TEETH,[(s*.073,.543,-1.212+.02*k),(s*.071,.525,-1.213+.02*k),
                             (s*.068,.51,-1.207+.02*k)],[.012,.009,.001],8)
        g.strand(_TEETH,[(s*x,y,z) for x,y,z in (
            (.064,.55,-1.238),(.065,.531,-1.248),(.065,.512,-1.246),
            (.061,.492,-1.236),(.055,.480,-1.216),(.052,.475+.002*s,-1.207))],
            [.016,.0149,.0118,.007,.0033,.0004],14)
    g.set_group('GLOAM_jaw')
    keys = ((-1.279,.482,.011,.013),(-1.264,.478,.027,.037),
            (-1.236,.474,.034,.066),(-1.202,.472,.039,.075),
            (-1.161,.48,.043,.088),(-1.108,.51,.061,.106),
            (-1.038,.556,.065,.113),(-.987,.581,.044,.087))
    rows = pelt.skin(coat[1],keys,lambda z,k,a: V((k[2]*cos(a),k[0]+k[1]*sin(a),z)),32)
    g.ellipsoid(_GUM,(0,.509,-1.194),(.064,.013,.075),24,11)
    g.ellipsoid(_THROAT,(0,.532,-1.105),(.086,.057,.061),24,11)
    for s in (-1,1):
        g.strand(_WET,[(s*x,y,z) for x,y,z in (
            (.001,.498,-1.269),(.041,.5,-1.252),(.065,.501,-1.219),
            (.076,.508,-1.174),(.091,.535,-1.131),(.094,.56,-1.066))],
            [.006,.008,.009,.012,.011,.012],8)
        for j in range(3):
            g.strand(_TEETH,[(s*(.008+.011*j),.501,-1.255+.004*j),
                             (s*(.008+.011*j),.519,-1.258+.004*j),
                             (s*(.008+.011*j),.522,-1.253+.004*j)],[.008,.006,.003],8)
        g.strand(_TEETH,[(s*.046,.498,-1.228),(s*.046,.518,-1.239),
                         (s*.046,.534,-1.238),(s*.046,.543,-1.232)],
                 [.010,.008,.004,.0005],10)
        g.strand(_GUM,[(s*.033,.511,-1.24),(s*.049,.514,-1.221),
                       (s*.06,.518,-1.194),(s*.072,.526,-1.139)],
                 [.006,.009,.011,.008],9)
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
