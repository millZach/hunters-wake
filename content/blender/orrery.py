"""Wild Island hand art. The Prism carries a miniature ring orrery.

All contours are local-space drawings, in the same orientation as the
other ornaments in tideglass. Outer petals and the satellite each have
their own origin so the same animation can be used in both views.
"""
from math import cos, sin, pi, tau
from mathutils import Vector as V
import geometry as g
from tideglass import _surface, _loft, _thread, _jewel, _edge, _site


onyx = (29, '192429')
iron = (2, '50585b')
stipple = (22, '292e2b')
platinum = (6, 'bbc9c7')
moss = (29, '5b614c')
ivory = (29, 'd8d2bb')
bronze = (2, 'aa7746')
glaze = (10, '1b5666')
ember = (31, 'cb632e')
blue = (28, '6ce3f7')
spark = (28, 'f9ca77')
shell = (29, '3a3030')
horn = (29, 'd2c3a4')
agate = (6, '8ea195')


def _rib(mat, points, width, n=8):
    g.strand(mat, [V(p)*.001 for p in points], width*.001, n)


def _plate(mat, station, center, rx, ry, depth, a=0, span=tau, slope=.0, sides=66):
    """Extrude a split ring with rolled inner and outer edges."""
    rows=[]
    n=max(3, int(sides*span/tau))
    complete=span>tau-.0001
    lip=min(2., depth*.39, ry*.27)
    for j in range(n if complete else n+1):
        phi=a+span*j/n
        c,s=cos(phi),sin(phi)
        p=V((c, s, 0))
        core=V((center[0],center[1],-station+slope*rx*c))
        half=depth*.5
        edge=((rx-lip,half),(rx,half-lip),(rx,lip-half),(rx-lip,-half),
              (ry+lip,-half),(ry,lip-half),(ry,half-lip),(ry+lip,half))
        rows.append([core+p*r+V((0,0,z)) for r,z in edge])
    _surface(mat,rows,True,complete,not complete,smooth=False)


def _ring(station, center, r, shade, accents):
    _plate(onyx,station,center,r+1,r-7,12)
    _plate(shade,station,center,r+3,r-3,9)
    _plate(bronze,station-6,center,r-2,r-4,2.5)
    for i in range(3):
        a=i*tau/3+.258
        _plate(iron,station,center,r+5,r+2,10,a,.46)
        _plate(accents,station-5,center,r+3,r-.3,2.1,a+.037,.388)
        _plate(shade,station-2,center,r+4,r,6,a+.531,1.275)
        for j in range(5):
            _plate(ivory,station-6,center,r+2,r-(3 if j==2 else 1),1.4,a+.64+j*.085,.024,sides=420)


def _frame():
    g.set_group("ORRERY")
    # A sea-worn cast backing, fabric beneath, nested metalwork and an
    # asymmetric ceramic cheek. The suspended glass shows through it.
    rail=_loft(onyx,[(-91,-24,4,6),(-78,-23,24,19),(-38,-20,38,30),
                     (32,-13,45,39),(83,-16,45,35),(137,-21,38,32),
                     (192,-26,34,23),(248,-28,33,19),(301,-12,23,15),
                     (317,-5,12,9),(326,-4,3,2)],sides=22)
    for side in (-1,1):
        case=_loft(moss if side>0 else iron,[
            (-72,-24,3,6,18),(-51,-18,8,16,28),(-22,-10,12,25,34),
            (31,2,12,32,39),(87,-4,10,30,42),(136,-15,8,21,39),
            (183,-20,6,17,34),(200,-21,2,5,33)],side)
        _edge(platinum,case,side,.03,.949,lambda t:.87+.24*sin(t*pi),1.67)
        _edge(onyx,case,side,.08,.88,lambda t:-.53+.36*t,1.77)
        _edge(bronze,case,side,.19,.74,lambda t:-.97+.14*t,1.4)
        for k in range(10):
            t=.15+k*.061
            a=.375 if side==1 else pi-.375
            p=_site(case,t,a)
            if k in (0,4,9):
                _jewel(onyx,p,(2,4.15,4.15),10)
                _jewel(platinum,p+V((side*1.84,0,0)),(1,2.55,2.55),8)
            else:
                _thread(stipple,[_site(case,t+i*.012,a+side*(i-2)*.149) for i in range(5)],1.46)
        # The split creates a window onto a bead of trapped sky. The two
        # halves deliberately differ in colour, relief and length.
        leaf=_loft(iron if side>0 else moss,[
            (132,-24,6,15,25),(189,-16,14,22,35),(241,-1,17,27,50),
            (305,13,15,19,60),(367,24,12,18,57),(421,26,11,17,51),
            (482,25,8,14,43),(523,24,6,9,36),(544,22,1,2,31)],side)
        _edge(platinum,leaf,side,.10,.97,lambda t:1.17+.26*sin(6*t),1.82)
        _edge(onyx,leaf,side,.07,.96,lambda t:-.042+.168*cos(7*t),3.49)
        _edge(blue,leaf,side,.38,.88,lambda t:-.042+.168*cos(7*t),1.73)
        _edge(bronze,leaf,side,.27,.948,lambda t:-1.05+.317*cos(5*t),1.32)
        for t in (.22,.232,.245,.518,.721,.732,.836):
            path=[_site(leaf,t+.003*j,(j*.19-1.8)*side+(pi if side<0 else 0)) for j in range(24)]
            _thread(onyx if t in (.22,.721) else ivory,path,1.53)
        for k in range(5):
            t=k*.035+.35
            _jewel(bronze,_site(leaf,t,pi-.79 if side<0 else .79),(3,3,4))
        _edge(stipple,rail,side,.06,.932,lambda t:-1.19+.053*sin(12.*t),5.1)
    # Cloth bow underneath the case casts a second silhouette between
    # the hands. Bound loops, two coloured threads, a hanging seal.
    bow=_loft(stipple,[(-18,-25,12,6),(0,-51,24,12),(12,-85,25,13),
                       (28,-99,23,10),(64,-91,16,6),(94,-61,13,6),
                       (163,-47,20,7),(218,-58,31,10),(263,-40,15,5)])
    for side in (-1,1):
        _edge(iron,bow,side,.016,.99,lambda t:-.5+.29*sin(t*9),1.74)
    for j in range(12):
        k=.105+j*.025
        _rib(stipple if j%5 else bronze,[_site(bow,k+.011*i/16,i*tau/16) for i in range(17)],1.8)
    # Solar dial. Warm glass floats just above the metal back.
    _ring(72,(0,26),50,iron,spark)
    _ring(156,(0,27),42,bronze,blue)
    _jewel(onyx,V((0,26,-68)),(44,44,14),36,14)
    _jewel(glaze,V((0,26,-57)),(36,36,15),38,14)
    _plate(platinum,48,(0,26),38,35,3)
    _plate(ember,48,(0,26),34,31,3,.6,4.89)
    _plate(blue,46,(0,26),30,28,2,1.72,3.98)
    _plate(onyx,43,(0,26),21,17,7)
    _jewel(blue,V((0,26,-41)),(7,7,2))
    _loft(glaze,[(99,31,4,5),(154,29,34,33),(186,27,27,28),
                 (235,15,24,24),(292,7,15,17),(352,13,7,11),
                 (395,24,3,3),(432,25,1,1)],sides=11)
    for k in range(7):
        phi=tau*k/7
        def strand(t):
            r=24*(1-t)+4
            return V((r*cos(phi+3*t),23+r*sin(phi+3*t)-10*sin(pi*t),-201-232*t))
        _thread(blue if k%2==0 else bronze,[strand(i/24) for i in range(25)],1.64)
    _ring(224,(0,23),42,iron,blue)
    _ring(446,(0,24),46,onyx,blue)
    _jewel(blue,V((0,24,-473)),(7,7,43),7,6)
    for side in (-1,1):
        # Contact patches seen through the notch in the dial.
        _plate(iron,134,(0,28),55,46,49,side*1.4-.22,.44)
        _plate(ivory,134,(0,28),56,55,11,side*1.4-.22,.44)
        _jewel(spark,V((21*side,73,-72)),(2.68,2.68,4))


def _satellite():
    g.set_group("SUNDIAL")
    # Local Z-axis centred on the transparent orbit, with etched scales
    # on the inside as well as the outside of the broken hoop.
    for j in range(2):
        a=pi*j+.261
        _plate(iron,0,(0,0),73,61,14,a,2.425,.278)
        _plate(platinum,0,(0,0),74,71,9,a+.265,1.97,.282)
        _plate(blue,0,(0,0),62,59,4,a+.168,2.02,.308)
        _plate(bronze,0,(0,0),78,69,17,a+.17,.32,.255)
        _plate(stipple,0,(0,0),76,65,19,a+1.475,.36,.271)
        for i in range(15):
            q=a+.55+i*.117
            _plate(ivory if i%4 else spark,-7,(0,0),71,65 if i%4 else 62,1.54,q,.017,.28,sides=680)
    _plate(glaze,0,(0,0),44,37,9,.19,5.57,-.41)
    _plate(blue,0,(0,0),45,42,5,.88,3.92,-.41)
    _jewel(blue,V((0,0,0)),(8,7,29),9,10)


def _bloom():
    g.set_group("COROLLA")
    for side in (-1,1):
        rows=_loft(platinum,[(14,35,4,5,29),(75,47,9,15,47),(145,45,9,11,46),
                            (230,36,9,8,53),(311,44,8,6,71),(398,53,8,8,76),
                            (482,52,8,6,60),(566,41,7,6,35),(608,30,1,1,17)],side)
        _edge(bronze,rows,side,.02,.98,lambda t:.86-.55*t,2.69)
        _edge(blue,rows,side,.14,.94,lambda t:.86-.55*t,1.82)
        for j in range(7):
            q=.23+.085*j
            p=_site(rows,q,pi-.78 if side<0 else .78)
            _thread(glaze,[p+V((side*(3+17*sin(x*pi)),5*sin(x*pi),-56*x)) for x in (0.,.21,.48,.69,.92,1.)],3.9)
    for j in range(3):
        a=j*tau/3+.27
        _plate(blue,473,(0,24),63,61,5,a,1.92,-.268)
        _plate(iron,476,(0,24),64,62,6,a,1.52,-.268)
        _plate(ivory,477,(0,24),69,63,14,a+.03,.24,-.268)


def _petal():
    """A folded hook grows out of a bed of coloured growth rings."""
    g.set_group("NACRE")
    socket=_loft(shell,[(-56,3,2,2),(-41,0,13,10),(-15,-6,18,16),
                        (4,0,20,18),(22,8,17,16),(45,16,12,11),
                        (72,18,5,4),(76,18,1,1)])
    for j in range(9):
        k=.123+j*.067
        pts=[_site(socket,k+.011*sin(3*tau*i/26),i*tau/26) for i in range(27)]
        _rib(agate if j%3 else bronze,pts,1.55,6)
    blade=_loft(horn,[(-9,1,2,3),(21,6,9,14),(64,18,11,19),
                       (105,22,10,20),(148,18,9,19),(199,7,8,17),
                       (236,-9,7,14),(264,-29,5,10),(285,-53,3,6),
                       (296,-78,1,2),(299,-87,.39,.37)],sides=23)
    _loft(shell,[(4,9,3,4),(41,22,12,13),(93,31,12,14),
                 (142,27,11,15),(206,8,7,15),(261,-32,2,5),(267,-43,1,1)])
    for side in (-1,1):
        _edge(agate,blade,side,.073,.899,lambda t:-.32+.483*t,1.86)
        _edge(ember,blade,side,.143,.616,lambda t:-.56+.413*t,1.49)
        _edge(platinum,blade,side,.134,.863,lambda t:-1.14+.182*t,1.29)
        for i in range(11):
            k=.094+.047*i
            path=[_site(blade,k+.013*j,(j*.152-.817)*side+(pi if side<0 else 0))
                  for j in range(12)]
            _thread(shell,path,1.8,6)
            _thread(agate,path[2:9],1.41,6)
        for j in range(5):
            pt=_site(blade,.23+.047*j,pi+.78 if side<0 else -.78)
            _jewel(ember if j%2 else spark,pt,(1.5,2.3,3.2))
    crest=_loft(agate,[(1,9,1,2),(19,23,6,13),(65,33,7,15),
                       (89,41,6,10),(122,53,3,6),(142,63,.6,.7)])
    _edge(ember,crest,1,.12,.92,lambda t:.338+.5*t,1.43)


def _cuff():
    """Fresh shell growth clings to the forearm, separate from the hand."""
    g.set_group("RAVEL")
    # Four carpal plates, each nested inside the previous flare. Register
    # the two oblique seams with the wing bones on the leading hand.
    for n,(root,breadth,flare) in enumerate(((38,45,65),(82,61,80),
                                               (131,72,86),(191,82,94))):
        def ridge(t, phi, bias=0):
            tilt=sin(2*phi+.37*n)
            lip=sin(phi*4+.397*n)*.5+.5
            length=root+t*(67+21*n-19*lip)+tilt*17.
            radial=breadth+t**.78*(flare-breadth)+5*sin(pi*t)
            radial+=3.7*cos(6*phi+t*2.1)*t+2.4*sin(phi*4+.12*n)+bias
            return V((radial*.89*cos(phi),radial*sin(phi),length))
        for h in range(3):
            start=tau*h/3+.083*n
            span=tau/3-.169
            def pt(t,k,bias=0):
                return ridge(t,start+span*k-.28*t,bias)
            profile=[(.00,-5),(.19,-3),(.42,0),(.74,1.1),(.93,1.8),
                     (1.,1.2),(1.,-3),(.42,-7),(.03,-7)]
            base=shell if (h+n)%2 else (29,'2c403e')
            _surface(base,[[pt(t,j/19,w) for t,w in profile] for j in range(20)],
                     wrap=True,caps=True)
            for t,mat,w in ((.954,agate,2.13),(.831,bronze,1.24),(.44,agate,1.14)):
                _thread(mat,[pt(t,j/24,2.) for j in range(25)],w,7,.42)
            for k in range(6):
                t=(k+.52)/6
                _thread(iron,[pt(.14+j/16,t+.046*sin(.43*j),1.84) for j in range(12)],1.51)
            _jewel(ember if n%2 else bronze,pt(.75,.52,1.65),(5,5,7),8)
            _jewel(spark,pt(.75,.52,5.6),(2.14,2.14,4.65),7)
    _plate(iron,-34,(0,0),47,31,21,slope=.238)
    _plate(bronze,-27,(0,0),48,45,5,slope=.231)
    _plate(agate,-43,(0,0),48,45,4,slope=.225)


def build():
    previous=g.prefix
    try:
        _frame()
        _satellite()
        _bloom()
        _petal()
        _cuff()
    finally:
        g.set_group(previous)
