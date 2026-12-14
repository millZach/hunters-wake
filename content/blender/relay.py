"""Weather doors, cable runs and recessed deck drains at the relay."""
from geometry import *
from outfitting import casing, registration, FILM, TRIM, MOUNT, INK, GASKET
from maintenance import IRON, OIL

GALV=(49,'807862')
COPPER=(49,'a0653f')
CASING=(54,'6f7b75')
BOLT=(6,'98978a')
WARNING=(48,'b48539')
WIRE=(22,'22211e')


def deadlight(p,primary):
    """A round pressure window with a raised dogged rim and a weep slot."""
    y=5.542
    bronze=(49,'af8f59')
    enamel=(54,'765039' if primary else '596a64')
    def ring(material,r,a,b):
        tube(material,p(0,y,a),p(0,y,b),r,56,smooth=False)
    ring(GASKET,.454,.21,.236)
    ring(enamel,.441,.233,.269)
    ring(GALV,.421,.268,.296)
    ring(IRON,.351,.293,.309)
    ring(bronze,.341,.308,.317)
    ring(GASKET,.324,.316,.32)
    ring((39,'8d7954') if primary else (39,'42616a'),.306,.319,.321)
    for i in range(16):
        angle=tau*(i+.5)/16
        u,h=.387*sin(angle),y+.387*cos(angle)
        tube(OIL,p(u,h,.295),p(u,h,.302),.025,12)
        tube(BOLT,p(u,h,.302),p(u,h,.318),.017,6,smooth=False)
    for sign in (-1,1):
        # Two narrow bars stand proud of the glass behind the bronze lip.
        u=.157*sign
        tube(GALV,p(u,y-.273,.33),p(u,y+.273,.33),.013,9)
        for h in (y-.273,y+.273):
            tube(BOLT,p(u,h,.312),p(u,h,.339),.024,12)
        u=sign*.588
        beam(enamel,p(u,5.172,.229),p(u,5.906,.229),.034,.053)


def hatch(x,z,s,pumps,primary,roof):
    """All dimensions in metres. Local u runs right when facing the door.
    The last 35 cm between wall and collision boundary house the fittings.
    """
    def p(u,h,d):
        return V((x+s*d,h,z-s*u))

    def pad(mat,u,h,d,w,t,depth):
        box(mat,p(u,h,d),(depth,t,w))

    def stud(u,h,d,r=.012):
        tube(INK,p(u,h,d),p(u,h,d+.005),r*1.5,8)
        tube(BOLT,p(u,h,d+.005),p(u,h,d+.011),r,6,smooth=False)

    def raised(mat,u,h,d,w,t,r=.016):
        casing(mat,p(u,h,d),(.038,t,w),r,2)

    enamel=(54,('66706b' if primary else '495954') if pumps else '42646b')
    stripe=(54,'bd793d' if pumps else '487471')
    number=(3 if pumps else 4)+(0 if primary else 4)
    # A coaming with a black rubber seal, a formed inner skin and a low
    # non-slip sill. Continue down to the deck rather than into the kerb.
    pad(GASKET,0,4.922,.063,1.832,2.622,.173)
    raised(GALV,0,4.926,.154,1.787,2.58)
    pad(GASKET,0,4.922,.174,1.666,2.516,.033)
    raised(enamel,0,4.919,.194,1.608,2.448)
    pad(stripe,0,4.866,.215,1.572,.131,.006)
    pad(MOUNT,0,4.746,.216,1.559,.054,.009)
    pad(CASING,0,5.038,.216,1.547,.063,.009)
    pad(GALV,0,3.676,.228,1.69,.104,.145)
    pad((18,'bf9748'),0,3.677,.302,1.662,.084,.004)
    for k in range(3):
        pad(IRON,0,3.733,.257+k*.032,1.53,.012,.011)
    for sign in (-1,1):
        u=sign*.846
        pad(GALV,u,4.903,.176,.123,2.575,.064)
        pad(WIRE,u,4.905,.212,.018,2.539,.009)
        for j in range(8):
            stud(u+.039*sign,3.788+j*.327,.21)
        if not pumps:
            # Window glass is set behind drainable metal retaining strips.
            u=sign*.349
            raised(GASKET,u,5.538,.227,.644,.752)
            pad((39,'405658'),u,5.538,.247,.571,.665,.013)
            for k in (-1,1):
                pad(TRIM,u+k*.303,5.537,.252,.031,.736,.022)
                for h in (5.204,5.87):
                    stud(u+k*.303,h,.262,.0095)
                pad(GALV,u,5.538+k*.342,.251,.595,.036,.035)
            for j in range(3):
                h=5.366+.178*j
                tube(IRON,p(u-.306,h,.266),p(u+.306,h,.266),.011,9)
        for h in (3.886,4.722,5.12,6.035):
            # Cast dogs bridge the seam. Show the pin, both ferrules,
            # the slotted retainer and the two mounting screws.
            u=.783*sign
            raised(GALV,u,h,.234,.205,.085)
            tube(IRON,p(u,h-.082,.264),p(u,h+.082,.264),.037,10)
            for k in (-1,1):
                tube(BOLT,p(u,h+k*.047,.264),p(u,h+k*.073,.264),.045,12)
                stud(u+.079*k,h,.254)
    if pumps: deadlight(p,primary)
    # Keyed push bar, upper vent, stencil and shallow pressed channels.
    raised(GASKET,.507,4.627,.222,.184,.316)
    raised(GALV,.507,4.632,.242,.144,.285)
    for h in (4.532,4.731):
        stud(.507,h,.261)
    tube(DARK,p(.507,4.627,.26),p(.507,4.627,.309),.047,14)
    strand(GALV,[p(.507,4.627,.285),p(.507,4.627,.308),p(.485,4.627,.32),
                 p(.224,4.627,.32),p(.201,4.628,.303)],.022,10)
    tube(GASKET,p(.435,4.627,.32),p(.246,4.627,.32),.024,12)
    raised(INK,0,4.085,.22,.925,.307)
    for i in range(6):
        pad(enamel,0,3.975+.045*i,.246,.882,.022,.038)
        pad(GALV,0,3.965+.045*i,.263,.873,.01,.012)
    for u in (-.587,.587):
        raised(CASING,u,4.088,.213,.037,.425)
    raised(INK,-.389,4.501,.218,.485,.328)
    registration(FILM,p(-.389,4.501,.24),s,.241,number,across=True)
    # Throw a pool of warm light down the seal. A drip rail and gasket
    # interrupt the flat steel and keep the lamp ends away from the water.
    pad(GASKET,0,6.422,.082,1.454,.216,.164)
    raised(GALV,0,6.422,.169,1.419,.168)
    pad(AMBER,0,6.408,.2,1.198,.092,.048)
    for k in (-1,1):
        raised(IRON,.645*k,6.419,.213,.083,.144)
        stud(.645*k,6.418,.232,.016)
    pad(GALV,0,6.539,.136,1.931,.04,.362)
    pad(DARK,0,6.513,.309,1.951,.034,.02)
    for j in range(9):
        stud((j-4)*.19,6.177,.178)
    # Services in the recesses either side of the hatch. One trunk has
    # a flex loop and junction, the other a cluster of copper returns.
    for side in (-1,1):
        center=1.234*side
        pad((54,'76796c'),center,(roof+4.08)/2,.021,.606,roof-4.08,.049)
        for k in (-1,1):
            raised(GALV,center+k*.293,(roof+4.08)/2,.071,.045,roof-4.08)
            for j in range(5):
                stud(center+k*.293,4.221+.515*j,.09)
        for j in range(3):
            u=center+(j-1)*.121
            pipe=(IRON,COPPER,GALV)[j]
            r=(.046,.027,.031)[j]
            path=[p(u,h,d) for h,d in ((4.031,.149),(4.234,.149),(4.313,.133),(4.365,.108),
                                          (roof-.302,.108),(roof-.242,.094),(roof-.154,.057))]
            strand(pipe,path,r,10)
            for h in (4.402,5.798,6.273):
                tube(IRON,p(u,h-.032,.108),p(u,h+.029,.108),r+.012,10)
        for h in (4.405,5.794,6.273):
            raised(GALV,center,h,.163,.491,.04)
            for k in (-1,1):
                stud(center+.221*k,h,.182,.01)
        if pumps and side>0:
            # A corroded shut-off wheel, centered on its valve bonnet.
            u=center
            tube(IRON,p(u,5.129,.086),p(u,5.129,.212),.108,17)
            tube(COPPER,p(u,5.129,.21),p(u,5.129,.253),.066,17)
            for j in range(5):
                t=j*tau/5
                tube(WARNING,p(u,5.129,.253),p(u+.166*cos(t),5.129+.166*sin(t),.287),.016,8)
            path=[p(u+.174*cos(j*tau/28),5.129+.174*sin(j*tau/28),.286) for j in range(29)]
            strand((48,'943d26'),path,.021,10)
            stud(u,5.129,.258,.034)
            for h in (4.677,5.601):
                tube(BOLT,p(u,h-.043,.108),p(u,h+.043,.108),.062,14)
        elif side<0:
            raised(GASKET,center,5.12,.166,.529,.81)
            casing(stripe,p(center,5.127,.197),(.107,.777,.503),.031,3)
            raised(CASING,center,5.13,.248,.458,.736)
            for k in (-1,1):
                for h in (4.818,5.432):
                    stud(center+k*.187,h,.266,.015)
            for k in range(5):
                pad(INK,center,4.869+.032*k,.27,.285,.012,.006)
            # Circuit isolation and a row of covered switches distinguish
            # operations from the pressure instruments on the pump side.
            if not pumps:
                pad(GASKET,center,5.23,.269,.362,.3,.015)
                pad(IRON,center,5.236,.278,.339,.238,.014)
                for i in range(4):
                    u=center+(i-1.5)*.078
                    raised(GASKET,u,5.243,.286,.067,.141)
                    pad((54,'794433') if i==3 else TRIM,u,5.263,.306,.048,.069,.017)
                    pad((34,'d5d6ba'),u,5.33,.296,.057,.018,.024)
                    stud(u,5.188,.306,.009)
                pad(WARNING,center,5.076,.283,.318,.028,.022)
            for k in ((-1,1) if pumps else ()):
                u=center+.104*k
                tube(DARK,p(u,5.259,.264),p(u,5.259,.29),.084,18)
                tube(COPPER,p(u,5.259,.288),p(u,5.259,.304),.074,18)
                tube(FILM,p(u,5.259,.304),p(u,5.259,.306),.058,18)
                a=(.23 if k>0 else -.44)+.051*number
                beam(INK,p(u,5.259,.308),p(u+.044*sin(a),5.259+.044*cos(a),.308),.005,.005)
                for q in range(9):
                    a=(q-4)*.398
                    pad(INK,u+.046*sin(a),5.259+.046*cos(a),.308,.0035,.006,.0025)
            for k,mat in enumerate((WIRE,TRIM,WIRE)):
                u=center+(k-1)*.104
                strand(mat,[p(u,4.788,.19),p(u,4.66,.19),p(u-.013,4.568,.186),
                            p(u-.063,4.519,.182),p(u-.127,4.51,.174),
                            p(u-.162,4.536,.128),p(u-.17,4.57,.03)],.018,9)
        else:
            for j in range(2):
                pad(OIL,center,5.047+j*.365,.136,.49,.295,.176)
                raised(GALV,center,5.047+j*.365,.232,.465,.272)
                pad(INK,center,5.047+j*.365,.252,.402,.2,.012)
                for k in range(5):
                    pad(enamel,center,4.972+j*.365+.039*k,.269,.379,.019,.044)
            strand(WIRE,[p(1.449,5.57,.164),p(1.474,5.67,.174),p(1.52,5.653,.179),
                         p(1.544,5.441,.22),p(1.542,4.832,.203),p(1.521,4.683,.142),
                         p(1.467,4.607,.095),p(1.444,4.592,.009)],.017,8)


def grating(x,z,width,depth,cross=False):
    """A thin frame, lifting ends and dark slots flush with the walking plane."""
    def bar(mat,u,v,h,w,d,t):
        if cross:
            box(mat,(x+v,3.6+h,z+u),(d,t,w))
        else:
            box(mat,(x+u,3.6+h,z+v),(w,t,d))

    bar(OIL,0,0,.002,width,depth,.009)
    for s in (-1,1):
        bar(GALV,s*(width/2-.014),0,.008,.023,depth,.008)
        bar(IRON,0,s*(depth/2-.054),.008,width-.055,.105,.01)
        bar(GASKET,0,s*(depth/2-.061),.014,width*.43,.027,.004)
        for q in (-1,1):
            bar(BOLT,q*.324*width,s*(depth/2-.061),.013,.017,.018,.007)
    n=int((depth-.21)/.034)
    for k in range(n):
        v=(k-(n-1)*.5)*(depth-.21)/n
        bar(IRON if k%7==2 else MOUNT,0,v,.008,width-.036,.019,.008)
    bar(GALV,0,0,.007,.011,depth-.21,.01)


def scuppers():
    """Slotted outlets at the stair heads and alongside exposed walls."""
    set_group('DRAINS')
    for s in (-1,1):
        for z in (-3.658,-.342):
            grating(-.846 if s<0 else 4.306,z,.277,1.376)
        for x in (-8.317,-5.754,-3.182,6.728,9.406,12.146):
            z=(.728 if s>0 else -5.01) if x<0 else (.316 if s>0 else -4.817)
            grating(x,z,.229,2.183,True)
        for x in (-.129,3.728):
            grating(x,-2+s*3.269,.253,.907)
    set_group('STATION')


def receiver_grille(center):
    """Segmented cast drainage ring around the flush deck receiver."""
    set_group("BEAM")
    origin=V(center)
    up=V((0,1,0))

    def band(mat,inside,outside,y0,y1,a=0,b=tau,n=96):
        points=[];faces=[]
        for j in range(n+1):
            t=a+(b-a)*j/n
            ray=V((cos(t),0,sin(t)))
            points.extend(origin+h*up+ray*r for h,r in (
                (y0,inside),(y0,outside),(y1,outside-.002),(y1,inside+.002)))
            if not j:
                continue
            k=(j-1)*4
            faces.extend((k+i,k+i+4,k+i+5,k+i+1) for i in (0,1,2))
        if a!=0 or b!=tau:
            k=4*n
            faces.extend(((0,1,2,3),(k+3,k+2,k+1,k)))
        geom(mat,points,faces)

    band(GASKET,.615,.922,-.002,.002)
    band(COPPER,.631,.666,.002,.012)
    band(GALV,.895,.919,.002,.011)
    band(COPPER,.314,.341,.021,.024)
    band(GALV,.246,.269,.021,.023)
    # A retaining bezel and milled ridges protect the glass below footfall.
    band(IRON,.182,.22,.022,.029)
    for r in (.038,.082,.135,.169):
        band((33,'72745d'),r-.0047,r+.0047,.026,.028,n=64)
    for j in range(14):
        angle=tau*j/14
        a=angle-.21;b=angle+.21
        band((54,'505955'),.67,.891,.002,.007,a,b,9)
        band(IRON,.703,.857,.007,.008,a+.032,b-.032,8)
        for i in range(8):
            t=a+.069+.04*i
            radial=V((cos(t),0,sin(t)))
            p=origin+.009*up
            beam(GASKET,p+.717*radial,p+.842*radial,.017,.004)
        for k in (-1,1):
            t=angle+k*.184
            radial=V((cos(t),0,sin(t)))
            p=origin+.008*up+.781*radial
            tube(DARK,p,p+up*.002,.019,10)
            tube(BOLT,p,p+up*.006,.012,6,smooth=False)
        radial=V((cos(angle),0,sin(angle)))
        tangent=V((-radial.z,0,radial.x))
        p=origin+up*.026+.202*radial
        tube(BOLT,p,p+up*.005,.012,8)
        beam(DARK,p-tangent*.009+up*.005,p+tangent*.009+up*.005,.003,.002)
        p=origin+up*.022+.292*radial
        beam(DARK,p-tangent*.041,p+tangent*.041,.024,.004)
    set_group("STATION")
