"""Sealed electrical fittings and steelwork for the exposed decks."""
from geometry import *
from outfitting import bolt, casing, registration

IRON=(49,'47423a')
BRACKET=(49,'615247')
BRONZE=(49,'88633b')
OIL=(49,'2f2b25')
OXIDE=(49,'a74f2a')
GRAPHITE=(22,'181b1d')
LENS=(47,'f5cc82')


def lamp(x,y,z,s=1):
    """Oval bulkhead fitting, ribbed glass, wire guard and a drain below."""
    def pt(u,h,d):
        return V((x+u,y+h,z+s*d))

    def loop(w,h,d,mat,r):
        path=[]
        for direction in (1,-1):
            for k in range(11):
                a=pi*k/10
                path.append(pt(direction*w*cos(a),direction*(h+w*sin(a)),d))
        strand(mat,path+[path[0]],r,6)

    # The back is bolted through a dark gasket. Ends of the two straps are
    # visible across the narrower cast housing.
    for h in (-.133,.133):
        casing(IRON,pt(0,h,-.03),(.348,.047,.083),.018,1)
        for side in (-1,1):
            bolt(pt(side*.148,h,.012),s,.013,BRONZE)
    casing(GRAPHITE,pt(0,0,-.021),(.229,.434,.08),.022,2)
    casing(OIL,pt(0,0,.012),(.237,.401,.057),.026,2)
    loop(.127,.119,.042,BRACKET,.021)
    loop(.116,.119,.063,GRAPHITE,.009)
    # Rounded end caps and a subtly fluted, continuous glass surface.
    rings=[(-.238,.012),(-.226,.055),(-.194,.092),(-.149,.109),(-.113,.111),
           (.113,.111),(.149,.109),(.194,.092),(.226,.055),(.238,.012)]
    verts=[];faces=[]
    for k,(h,r) in enumerate(rings):
        for i in range(25):
            a=i*pi/24
            verts.append(pt(r*cos(a),h,.05+r*sin(a)*(.94+.026*(i%2))))
            if k and i:
                j=len(verts)-1
                faces.append((j-26,j-25,j,j-1))
    geom(LENS,verts,faces,True)
    for h in (-.121,.002,.121):
        strand(OIL,[pt(.129*cos(i*pi/12),h,.042+.133*sin(i*pi/12)) for i in range(13)],.0072,6)
    for side in (-1,1):
        strand(IRON,[pt(side*.061*(.34+.66*r/.111),h*1.044,.05+r*.96+.011) for h,r in rings],.0067,6)
        # Short retaining ears around the hinge.
        for h in (-.118,.118):
            a=pt(.121*side,h-.021,.05)
            tube(BRONZE,a,a+V((0,.042,0)),.017,8)
    tube(OIL,pt(0,-.252,.05),pt(0,-.21,.05),.031,9)
    tube(IRON,pt(0,.218,.022),pt(0,.259,.022),.047,10,.033)
    if y==2.25:
        strand(BRACKET,[pt(0,.249,.022),pt(0,.315,.022),pt(0,.349,.005),
                         pt(0,.387,-.042),pt(0,.438,-.042)],.022,8)


def switchbox(x,y,z,s,side):
    """Two conduits, clamps and a hinged service box with a gasketed lid."""
    def at(u,h,d):
        return V((x+u*side,y+h,z+s*d))
    casing(GRAPHITE,at(0,0,.02),(.24,.344,.057),.015,2)
    casing(IRON,at(0,0,.086),(.218,.317,.127),.018,2)
    casing(GRAPHITE,at(0,0,.15),(.225,.322,.012),.01,1)
    casing((49,'8b866e'),at(0,0,.167),(.229,.326,.028),.012,2)
    box(OIL,at(-.113,.015,.157),(.029,.143,.029))
    for j in (-1,1):
        tube(BRACKET,at(-.117,j*.081-.034,.177),at(-.117,j*.081+.034,.177),.016,7)
        for k in (-1,1):
            bolt(at(j*.085,k*.131,.181),s,.011,IRON)
        u=.049*j
        # The iron saddles hold both runs against the formwork until they
        # pass through sleeves in the beam seat above.
        strand(OXIDE if j>0 else IRON,[at(u,.14,.072),at(u,1.174,.072),
               at(u,1.252,.072),at(u,1.39,.072)],.016 if j<0 else .021,9)
        for h in (.167,.214,.45,1.041,1.286):
            tube(BRACKET,at(u,h-.02,.072),at(u,h+.02,.072),.029,9)
        tube(GRAPHITE,at(u,1.302,.072),at(u,1.367,.072),.034,9)
        tube(IRON,at(u,-.17,.068),at(u,-.207,.068),.027,8)
    for h in (.45,1.041):
        box(OIL,at(0,h,.019),(.212,.043,.053))
        for j in (-1,1):bolt(at(.086*j,h,.045),s,.008,BRONZE)
    strand(GRAPHITE,[at(-.05,-.192,.067),at(-.04,-.279,.065),at(.006,-.31,.073),
                     at(.044,-.271,.069),at(.049,-.195,.067)],.014)
    box(OIL,at(.007,.042,.183),(.107,.058,.009))
    for i,length in enumerate((.082,.063,.077,.043)):
        box((34,'a29474'),at(0,.059-i*.011,.189),(length,.003,.002))


def pier_hardware(x1,x2,z,s,index):
    center=(x1+x2)*.5
    half=(x2-x1)*.5+.06
    front=z+s*.36
    # Form-tie holes lie on the shutter-board courses. Recess the centre
    # of each socket behind the outer ring of corroded steel.
    direction=V((0,0,s))
    for j in (-1,1):
        x=center+j*(half-.071)
        for h in (1.014,1.681,2.35):
            p=V((x,h,front))
            tube((49,'77664c'),p,p+direction*.004,.018,9)
            tube((2,'202124'),p+direction*.004,p+direction*.006,.012,8)
    # Every other upright has a cable run, leaving the sightline through
    # the bay clear. Offset on the two lit columns for the lamp housing.
    if index in (0,1,4,5):
        shift=1 if index in (1,4,5) else -1
        switchbox(center+shift*(half-.152),1.338,front,s,shift)
    if index in (0,2,3,5):
        width=min(.36,(x2-x1)*.62)
        x=center+(.035 if index==0 else -.056)
        box(IRON,(x,2.037,front+s*.011),(width,.281,.023))
        registration((34,'e3d8ad'),(x,2.037,front+s*.023),s,.164,index+1)
    # Compression plate between column and beam seat.
    casing((49,'564e42'),(center,2.687,z),(x2-x1+.28,.067,.887),.033,2)
    for side in (-1,1):
        p=V((center+side*(half-.02),2.656,z+s*.413))
        tube(IRON,p-V((0,.038,0)),p,.023,6,smooth=False)


def pipe_end(x,z,h,s,r):
    """Blank flange with a sealing ring and six fasteners."""
    c=V((x,h,z));n=V((0,0,s))
    for d,b,k,mat in ((-.116,-.047,1.17,BRACKET),(-.048,-.037,1.31,GRAPHITE),
                      (-.036,.009,1.31,IRON),(.009,.014,.91,OXIDE)):
        tube(mat,c+n*d,c+n*b,r*k,14)
    for k in range(6):
        a=tau*k/6
        q=c+r*1.1*V((cos(a),sin(a),0))
        tube(BRACKET,q+n*.009,q+n*.031,r*.12,6,smooth=False)


def ceiling_lines(s):
    z=-2+s*4.065
    for x1,x2 in ((-10.57,-5.23),(-5.14,-.32),(4.69,10.35),(10.59,14.45)):
        for k in (0,1):
            h=2.987-k*.102
            a=V((x1,h,z-s*.12*k));b=V((x2,h,z-s*.12*k))
            tube(OXIDE if not k else (49,'55564c'),a,b,.038 if k else .057,10)
            for v in (.16,.52,.89):
                p=a.lerp(b,v)
                tube(IRON,p-V((.047,0,0)),p+V((.047,0,0)),.057 if k else .077,10)
                if k:box(IRON,p+V((0,.116,0)),(.054,.24,.024))
        for j in range(2):
            a=V((x1,2.93,z-s*(.41+.08*j)))
            cable(GRAPHITE,a,a+V((x2-x1,0,0)),.217+j*.081,.018,14)
