"""Working faces of the four freestanding cabinets, in engine metres."""
from geometry import V, pi, tau, sin, cos, box, beam, tube, strand, METAL, STEEL, DARK
from meters import enamel
from outfitting import casing, bolt, inspection_plate, registration, FILM, TRIM, INK, GASKET

ZINC=(49,'aaa189')
STEEL_BLUE=(54,'56686b')
RUBBER=(22,'232526')
COPPER=(49,'976237')
OIL=(49,'494539')
ORANGE=(48,'be662b')


def weather_panel(x,z,s,n):
    """A hooded, removable cassette with analogue instruments."""
    def p(u,h,d):
        return V((x+s*u,h,z+s*d))

    def plate(mat,u,h,d,w,t,depth,r=.016):
        casing(mat,p(u,h,d),(w,t,depth),r,2)

    panel=(54,'939688' if n==3 else '767f69')
    plate(GASKET,0,1.17,.278,1.915,1.742,.082)
    plate(panel,0,1.17,.335,1.851,1.673,.066,.029)
    for side in (-1,1):
        u=.864*side
        for h in (.413,.856,1.47,1.935):
            bolt(p(u,h,.369),s,.014,ZINC)
        # A tube bent at each mounting lug, with an overmoulded centre.
        u=.797*side
        path=[p(u,h,d) for h,d in ((.941,.37),(.941,.452),(.958,.471),
                                   (1.381,.471),(1.399,.452),(1.399,.37))]
        strand(METAL,path,.022,10)
        tube(RUBBER,p(u,1.046,.471),p(u,1.306,.471),.027,12)
    # Galvanised drip flange, with turned-down cheek plates.
    plate(OIL,0,1.908,.436,1.47,.044,.187)
    for side in (-1,1):
        box(TRIM,p(side*.723,1.816,.431),(.017,.159,.143))
        box(STEEL,p(side*.723,1.815,.51),(.024,.161,.011))
    plate(STEEL_BLUE,0,1.571,.397,1.384,.552,.066)
    for k in (-1,0,1):
        u=k*.438
        # Recessed enamel dials with drilled bezels, warning sector and pointer.
        h=1.578
        for base,lo,hi,r in ((GASKET,.424,.457,.184),(ZINC,.456,.481,.169),
                              (OIL,.481,.489,.145),(GASKET,.489,.491,.137)):
            tube(base,p(u,h,lo),p(u,h,hi),r,48,smooth=False)
        enamel(p(u,h,.492),s,k)
        # Rolled retaining ring, a shadow line and a turned central bush.
        for rad,depth,size,finish in ((.143,.49,.005,ZINC),(.136,.493,.003,OIL)):
            rim=[p(u+rad*sin(j*pi/32),h+rad*cos(j*pi/32),depth)for j in range(65)]
            strand(finish,rim,size,6)
        tube(OIL,p(u,h,.493),p(u,h,.501),.013,16)
        tube(ZINC,p(u,h,.501),p(u,h,.503),.0071,16)
        box(INK,p(u,h,.5034),(.009,.0015,.0009))
        for j in range(4):
            a=pi*(.25+j*.5)
            bolt(p(u+.157*sin(a),h+.157*cos(a),.481),s,.007,TRIM)
    plate(GASKET,-.32,1.093,.379,.673,.243,.036)
    plate(TRIM,-.32,1.093,.403,.648,.222,.026)
    for k in range(5):
        u=-.56+.119*k
        tube(OIL,p(u,1.11,.411),p(u,1.11,.451),.047,14)
        tube(ORANGE if k==4 else STEEL_BLUE,p(u,1.11,.451),p(u,1.11,.471),.037,14)
        box(FILM,p(u,1.035,.419),(.074,.018,.007))
    plate(INK,.401,1.099,.385,.405,.22,.035)
    registration(FILM,p(.401,1.099,.406),s,.139,n*10)
    for k in range(7):
        h=.486+.05*k
        box(DARK,p(-.291,h,.373),(.853,.033,.022))
        beam(panel,p(-.721,h+.013,.406),p(.139,h+.013,.406),.058,.026)
    inspection_plate(*p(.422,.7,.375),s,.37,32+n)
    for a in (-.579,-.42,.52):
        strand(RUBBER,[p(a,.305,.367),p(a,.266,.382),p(a,.236,.425)],.036,10)


def webbing(points,h,s):
    """Tension a strap around the cross section of every turn of the lead."""
    # Intersect the actual cable at the fastening height. The strap touches
    # the outer turns and bridges the hollow between them under tension.
    centers=[]
    for a,b in zip(points,points[1:]):
        if min(a.y,b.y)<=h<max(a.y,b.y) and abs(a.y-b.y)>1.e-6:
            centers.append(a.lerp(b,(h-a.y)/(b.y-a.y)))
    if not centers: return
    center=sum(centers,V((0,0,0)))/len(centers)
    for side in (-1,1):
        section=[q for q in centers if (q.x-center.x)*side>0]
        outline=[]
        for j in range(25):
            t=tau*j/24
            n=V((sin(t),0,cos(t)))
            at=max(section,key=lambda q:q.dot(n))
            outline.append(at+.03*n)
        # Each perimeter strip folds around the bundle. Shallow welts
        # over the top and bottom folds pick up wet glints in profile.
        for a,b in zip(outline,outline[1:]):
            beam((17,'876136'),a,b,.006,.073)
        for off in (-.034,.034):
            strand((17,'b9945f'),[a+V((0,off,0)) for a in outline],.0038,5)
        face=max(outline,key=lambda p:s*p.z)
        for sign in (-1,1):
            box(ZINC,face+V((.021*sign,0,0)),(.008,.082,.012))
            box(ZINC,face+V((0,.038*sign,0)),(.049,.007,.012))


def cable_bay(x,z,s,n):
    """An open locker with a hung rubber shore lead, sockets and quick couplings."""
    def p(u,h,d):
        return V((x+s*u,h,z+s*d))
    def line(mat,u,h,d,k,r,sides=12):
        tube(mat,p(u,h,d),p(u,h,k),r,sides)
    box((49,'444631'),p(0,1.162,.261),(1.876,1.743,.034))
    for u in (-.88,-.43,.071,.23,.864):
        box(METAL,p(u,1.16,.296),(.052,1.755,.062))
        for h in (.381,1.912):
            bolt(p(u,h,.33),s,.016,ZINC)
    for h in (.413,1.829):
        box(TRIM,p(0,h,.304),(1.859,.092,.05))
    # Each long loop carries on into the next. Vary the sag and twist
    # across the bundle so the hanging part bears on the upper hook.
    u=-.282 if n==4 else -.318
    h=1.744
    line(OIL,u,h,.296,.479,.116,23)
    cable=[]
    count=4
    for j in range(count*42+1):
        k=j/42
        a=tau*k
        r=.39+.016*k
        l=.534+.022*k
        cable.append(p(u+r*sin(a)+.051*sin(a*2)+.019*sin(.93*k),
                       h+.146-l*(1-cos(a)),.323+.043*k+.011*sin(a+.462*k)))
    rubber=(22,'332c27' if n==4 else '1f2827')
    strand(rubber,cable,.021,9)
    line(ORANGE,u,h,.475,.517,.157,24)
    line(METAL,u,h,.512,.522,.095,21)
    for j in range(4):
        bolt(p(u+.071*cos(j*pi/2),h+.071*sin(j*pi/2),.522),s,.011,ZINC)
    # The free end drops beside the other turns. Brass sleeve and strain relief.
    end=[p(.027,1.806,.487),p(.152,1.665,.48),p(.207,1.379,.483),
         p(.204,.914,.475),p(.253,.548,.471),p(.36,.434,.462),
         p(.522,.408,.45),p(.601,.48,.445),p(.609,.637,.437)]
    strand(rubber,[cable[-1],*end],.021,10)
    for mat,y1,y2,r in ((GASKET,.61,.681,.043),(COPPER,.681,.764,.051),
                        (ORANGE,.764,.812,.067),(ZINC,.812,.85,.063)):
        tube(mat,p(.609,y1,.437),p(.609,y2,.437),r,15)
    webbing(cable,1.223,s)
    box(OIL,p(.61,.857,.355),(.193,.079,.175))
    tube(GASKET,p(.609,.847,.437),p(.609,.905,.437),.079,14)
    casing((54,'765b39'),p(.596,1.398,.363),(.448,1.017,.086),.023,2)
    for j in range(2):
        h=1.175+j*.363
        line(GASKET,.595,h,.403,.429,.133,24)
        line(ZINC,.595,h,.429,.484,.112,24)
        line(OIL,.595,h,.484,.497,.089,20)
        line((54,'354341'),.595,h,.497,.508,.077,20)
        for v,q in ((-.034,.019),(.034,.019),(0,-.034)):
            line(GASKET,.595+v,h+q,.505,.511,.014,9)
    box(INK,p(.59,1.806,.414),(.264,.144,.013))
    registration(FILM,p(.59,1.806,.424),s,.095,n*10)
    for j in range(4):
        u=-.833+j*.457
        bolt(p(u,.397,.332),s,.014)
