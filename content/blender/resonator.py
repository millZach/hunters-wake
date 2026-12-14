"""Dock salvage. Separate rigid pieces rotate about their physical pivots."""
from geometry import V, tube, strand
from cradle import cradle
from geometry import geom, set_group, box, beam, cos, sin, tau
from outfitting import casing, GASKET, MOUNT, FILM, INK

ALLOY=(49,'82766a')
BRASS=(49,'b0824a')
CAST=(54,'535b54')
RUBBER=(22,'212427')
BONE=(57,'b5a48a')
LAMP=(58,'99ebe0')
UP=V((0,1,0))


def radial(a):
    return V((sin(a),0,cos(a)))


def disc(mat,y,z,r,end=None,n=32):
    tube(mat,(0,y,0),(0,z,0),r,n,end)


def band(mat,base,height,inner,outer,a,b,n=18):
    pts=[]
    faces=[]
    for i in range(n+1):
        d=radial(a+(b-a)*i/n)
        pts.extend(UP*(base+y)+d*r for r,y in
                   ((inner,0),(outer,0),(outer,height),(inner,height)))
        if i:
            k=i*4
            for j in range(4):
                l=(j+1)%4
                faces.append((k-4+j,k-4+l,k+l,k+j))
    faces.extend(((3,2,1,0),(4*n,4*n+1,4*n+2,4*n+3)))
    geom(mat,pts,[face[::-1] for face in faces])


def emitter():
    """A watertight acoustic pod riding in a rubber flotation ring."""
    set_group('POD')
    disc(RUBBER,.002,.018,.084,.109)
    disc(ALLOY,.017,.038,.108,.114)
    disc(RUBBER,.037,.072,.115,.115)
    disc(CAST,.071,.096,.108,.103)
    disc(ALLOY,.094,.103,.097,.09)
    disc(GASKET,.102,.114,.081,.079)
    disc(BRASS,.111,.118,.071,.067)
    disc(GASKET,.117,.124,.064,.058)
    disc(LAMP,.123,.134,.046,.039)
    disc(RUBBER,.134,.138,.032,.028)
    for j in range(6):
        angle=j*tau/6
        d=radial(angle)
        tangent=UP.cross(d)
        # A horizontal steel shaft is shared by both petal profiles.
        hinge=d*.119+UP*.078
        tube(ALLOY,hinge-tangent*.041,hinge+tangent*.041,.008,12)
        for s in (-1,1):
            c=hinge+tangent*(s*.031)
            tube(BRASS,c-tangent*.007,c+tangent*.007,.013,12)
            beam(CAST,c,d*.089+UP*.053+tangent*(s*.031),.014,.024)
        p=d*.089+UP*.098
        tube(RUBBER,p,p+UP*.006,.008,10)
        tube(ALLOY,p+UP*.006,p+UP*.01,.0056,6,smooth=False)
        band(LAMP,.048,.009,.113,.116,angle+.13,angle+.926,8)
        for k in range(3):
            band(INK,.104,.002,.065+.004*k,.067+.004*k,angle+.103,angle+.947,8)
        # Machined grille over the diaphragm.
        band(BRASS,.136,.005,.004,.029,angle+.15,angle+.29,3)


def winding():
    """Kestrel's short anodised antenna with an insulated pickup filament."""
    set_group('VANE')
    tube(GASKET,(-.024,0,0),(.024,0,0),.011,12)
    for s in (-1,1):
        a=V((s*.017,0,0))
        b=V((s*.028,.084,0))
        beam(ALLOY,a,b,.009,.01)
        tube(BRASS,(s*.017,.008,-.007),(s*.017,.008,.008),.005,9)
    casing(CAST,(0,.077,0),(.065,.106,.015),.007)
    casing(GASKET,(0,.077,.008),(.054,.092,.008),.003)
    casing((49,'96734e'),(0,.077,.013),(.047,.084,.004),.002)
    for j in range(9):
        y=.04+j*.0086
        box(INK,(0,y,.015),(.041,.004,.002))
    for side in (-1,1):
        box(ALLOY,(side*.027,.076,.011),(.004,.097,.006))
    box(LAMP,(0,.115,.016),(.033,.004,.002))
    casing(ALLOY,(0,.128,0),(.069,.009,.026),.004)
    box(GASKET,(0,.076,-.008),(.052,.083,.004))
    box(LAMP,(0,.103,-.011),(.034,.007,.003))
    for i in range(5):
        box(MOUNT,(0,.052+i*.008,-.011),(.046,.002,.002))


def lamella():
    """Mantle binds a thin ridged shell to the same hinge."""
    set_group('LAMELLA')
    tube(GASKET,(-.023,0,0),(.023,0,0),.011,12)
    def surface(t,u):
        width=(.013+.026*sin(t*3.02)**.77)*(1.-.773*t**4)
        turn=.009*sin(t*4.1)
        return V((turn+width*u,.139*t,.024*sin(t*3.649)+
                  (.003+.013*t)*(1.-u*u)+.0017*cos(u*12+t*3)))
    pts=[]
    faces=[]
    n=18
    m=14
    for side in (0,1):
        for i in range(n+1):
            for j in range(m+1):
                t=i/n
                u=j*2/m-1
                k=len(pts)
                p=surface(t,u)-UP*.001-V((0,0,side*(.008-.004*t)))
                pts.append(p)
                if i and j:
                    quad=(k-m-2,k-m-1,k,k-1)
                    faces.append(quad if side==0 else quad[::-1])
    count=(m+1)*(n+1)
    ring=list(range(m))+[i*(m+1)+m for i in range(n)]+list(range(count-1,count-m-1,-1))+[
        i*(m+1) for i in reversed(range(1,n+1))]
    for i,k in enumerate(ring):
        l=ring[(i+1)%len(ring)]
        faces.append((k,k+count,l+count,l))
    geom(BONE,pts,faces,True)
    for side in (-1,1):
        strand((57,'586358'),[surface(i/n,side*.918) for i in range(n+1)],.0023,6)
        strand((57,'88765a'),[surface(i/n,side*.337) for i in range(n+1)],.0017,6)
    for i in range(6):
        p=surface(.285+i*.084,0)
        tube((57,'3e352d'),p-V((0,0,.003)),p+V((0,0,.003)),.0042,10)
        tube(LAMP,p+V((0,0,.0028)),p+V((0,0,.0035)),.0026,9)


def key():
    """An exchangeable cell. The bottom shoe is the attachment surface."""
    set_group('EXCHANGE')
    casing(GASKET,(0,.002,0),(.059,.012,.073),.005)
    casing(CAST,(0,.008,0),(.058,.014,.067),.005)
    casing(BRASS,(0,.014,0),(.054,.005,.064),.004)
    casing(RUBBER,(0,.017,0),(.048,.006,.061),.004)
    for i in range(3):
        x=(i-1)*.012
        casing(LAMP,(x,.02,-.004),(.008,.003,.036),.002,2)
    for sign in (-1,1):
        tube(ALLOY,(sign*.017,.017,.021),(sign*.017,.022,.021),.003,6)
        tube(ALLOY,(sign*.019,.017,-.026),(sign*.019,.022,-.026),.002,6)
        for j in range(6):
            box(GASKET,(sign*.028,.008,-.019+j*.007),(.003,.009,.003))
    box(FILM,(0,.0205,.021),(.016,.001,.004))


def dock():
    """Rotary service clamp. The axis passes through the centre bearing."""
    set_group('LOCK')
    disc(GASKET,.0,.004,.189)
    disc(ALLOY,.004,.009,.165,.16)
    disc(CAST,.009,.016,.151,.143)
    disc(GASKET,.016,.018,.114)
    disc(BRASS,.017,.021,.09,.086)
    disc(RUBBER,.02,.024,.071)
    for i in range(6):
        a=tau*i/6
        d=radial(a)
        band((49,'a49c8b'),.003,.008,.166,.184,a+.108,a+.972,12)
        band(LAMP,.015,.004,.121,.132,a+.084,a+.812,12)
        p=d*.098+UP*.018
        tube(ALLOY,p,p+UP*.006,.008,6,smooth=False)
        for k in range(3):
            band(GASKET,.008,.005,.171,.185,a+.164+.052*k,a+.189+.052*k,2)
    for sign in (-1,1):
        box(ALLOY,(.052*sign,.025,0),(.012,.009,.088))
        for j in range(2):
            p=V((.052*sign,.029,(j-.5)*.063))
            tube(BRASS,p,p+UP*.006,.004,6,smooth=False)


def supply_lift():
    """A sealed supply well. Both shutters slide under the runners."""
    set_group('WELL')
    casing(GASKET,(0,.001,0),(.911,.007,.721),.038)
    for s in (-1,1):
        casing((49,'655c52'),(s*.425,.009,0),(.071,.019,.713),.017)
        casing((54,'56635e'),(0,.009,s*.322),(.791,.019,.07),.017)
        box(RUBBER,(0,.018,s*.321),(.692,.006,.018))
        for j in range(-2,3):
            x=j*.133
            tube(ALLOY,(x-.046,.014,s*.294),(x+.046,.014,s*.294),.011,10)
        for j in (-1,1):
            p=V((s*.429,.017,j*.318))
            tube(INK,p,p+UP*.005,.014,9)
            tube(ALLOY,p+UP*.005,p+UP*.012,.01,6,smooth=False)
        for j in range(6):
            box((48,'c78634'),(s*.429,.019,(j-2.5)*.081),(.041,.003,.039),.421)
    # Keep the guides visible until the cover meets its stops. The
    # shutter's lower face clears the top of this plate at 7 mm.
    casing((54,'494f46'),(0,.003,0),(.743,.004,.505),.035)
    for side in (-1,1):
        x=.239*side
        tube(RUBBER,(x,.004,0),(x,.0056,0),.092,16)
        tube(ALLOY,(x,.005,0),(x,.0063,0),.078,16)
        tube(GASKET,(x,.0058,0),(x,.0068,0),.046,16)
        for i in (-1,1):
            z=i*.169
            box(BRASS,(x,.0054,z),(.209,.001,.033))
            for k in range(-2,3):
                box(CAST,(x+k*.039,.0061,z),(.019,.001,.033))
    for i in range(-4,5):
        box((49,'484f51'),(i*.028,.0056,0),(.014,.001,.39))
    set_group('SHUTTER')
    casing((54,'656d63'),(0,0,-.15),(.771,.014,.283),.022)
    casing(INK,(0,.007,-.146),(.621,.006,.16),.017)
    for k in range(6):
        z=-.146+(k-2.5)*.024
        box(ALLOY,(0,.011,z),(.609,.004,.014))
    for sign in (-1,1):
        for step in (-.046,-.241):
            p=V((sign*.357,.006,step))
            tube(BRASS,p,p+UP*.006,.01,6,smooth=False)
        box(MOUNT,(sign*.16,.012,-.146),(.023,.006,.166))


def fittings():
    cradle()
    supply_lift()
    emitter()
    winding()
    lamella()
    key()
    dock()
