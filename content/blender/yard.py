"""Weather cabinets, recovery winches and glazed operations rooms."""
from geometry import *
from outfitting import casing,bolt,inspection_plate,registration,FILM,TRIM,MOUNT,INK,GASKET

SEA=(33,'486163')
BLUE=(33,'435355')
IRON=(33,'443f38')
HAZARD=(18,'c18f3e')


def cabinet(x,z,n):
    # One solid for the base and both doors. Visible dimensions follow it.
    collider('motor_'+str(n),(x-1.09,0,z-.54),(x+1.09,2.14,z+.54))
    casing(EARTH,(x,.13,z),(2.18,.26,1.08),.056)
    casing(SEA,(x,1.16,z),(2.047,1.92,.935),.034)
    casing(METAL,(x,2.103,z),(2.187,.076,1.079),.047)
    for s in (-1,1):
        for j in (-1,1):
            u=x+.497*j
            box(GASKET,(u,1.17,z+.466*s),(.977,1.736,.024))
            casing(BLUE if j==s else SEA,(u,1.17,z+.479*s),(.956,1.7,.039),.018,1)
            handle=V((u-.338*j,1.13,z+.514*s))
            box(METAL,handle,(.061,.215,.038))
            box(STEEL,handle+V((0,.016,.024*s)),(.033,.124,.022))
            for k in range(8):
                h=1.739-k*.0301
                box(DARK,(u,h,z+.501*s),(.606,.014,.013))
                box(TRIM,(u,h+.01,z+.509*s),(.61,.01,.033))
            for h in (.54,1.19,1.82):
                tube(METAL,(u+.47*j,h,z+.515*s),(u+.47*j,h+.089,z+.515*s),.015,8)
            box(INK,(u,1.273,z+s*.509),(.255,.125,.015))
            registration(FILM,(u,1.277,z+s*.518),s,.089,n*10+int(j>0))
            for w in (-.39,.39):
                bolt((u+w,.42,z+.5*s),s,.015)
        box(HAZARD,(x,.153,z+.542*s),(1.83,.089,.01))
        for j in range(3):
            u=x+s*1.036
            v=z+.19*(j-1)
            tube(IRON,(u,.229,v),(u,1.623,v),.048,12)
            for h in (.353,1.216,1.58):
                tube(MOUNT,(u,h,v),(u,h+.04,v),.064,12)


def winch(x,z,n):
    collider('reel_'+str(n),(x-1.24,0,z-.817),(x+1.24,1.658,z+.817))
    casing(EARTH,(x,.153,z),(2.48,.306,1.628),.064)
    h=.94
    tube(METAL,(x-1.111,h,z),(x+1.111,h,z),.45,24)
    tube(DARK,(x-.873,h,z),(x+.873,h,z),.481,48)
    # Continuous coiled hose with a shallow spiral and two narrow tracer
    # lines. Its side silhouette stays round even with the camera alongside.
    sides=42
    winds=24
    points=[]
    faces=[]
    for i in range(sides*winds+1):
        a=i*tau/sides
        t=i/(sides*winds)
        u=x-.81+1.62*t
        r=.495+.006*sin(t*18+.24*cos(a))
        for j in range(9):
            theta=tau*j/9.
            radial=r+.037*cos(theta)
            points.append((u+.034*sin(theta),h+radial*cos(a),z+radial*sin(a)))
            if i:
                k=(i-1)*9
                m=(j+1)%9
                faces.append((k+j,k+9+j,k+9+m,k+m))
    geom((22,'433e36'),points,faces,True)
    for off in (-.623,.47):
        for i in range(sides):
            a=tau*i/sides
            def point(t):
                return (x+off+.029*sin(t),h+.539*cos(t),z+.539*sin(t))
            tube((33,'af914e'),point(a),point(a+tau/sides),.013,6,caps=False)
    for s in (-1,1):
        a=x+s*.854
        tube((1,'8a4328'),(a,h,z),(a+s*.111,h,z),.709,54)
        for dx in (.006,.098):
            tube((6,'7a6e62'),(a+s*dx,h,z),(a+s*(dx+.014),h,z),.715,54)
        tube(TRIM,(a+s*.11,h,z),(a+s*.131,h,z),.618,52)
        tube(METAL,(a+s*.129,h,z),(a+s*.153,h,z),.556,52)
        tube(TREAD,(a+s*.151,h,z),(a+s*.357,h,z),.227,20)
        tube(STEEL,(a+s*.345,h,z),(a+s*.37,h,z),.164,12)
        for j in range(12):
            r=tau*j/12
            p=V((a+.157*s,h+.48*cos(r),z+.48*sin(r)))
            tube(MOUNT,p,p+V((.024*s,0,0)),.035,6)
        for k in (-1,1):
            beam(BLUE,(a+.23*s,.27,z+.55*k),(a+.23*s,1.054,z+.04*k),.18,.126)
            box(HAZARD,(a+.23*s,.31,z+.57*k),(.25,.107,.241))
        tube(RAIL,(x-.994,1.16,z+.69*s),(x+.994,1.16,z+.69*s),.034,10)
        for w in (-.975,.975):
            tube(TREAD,(x+w,.29,z+.69*s),(x+w,1.16,z+.69*s),.036,10)
        box((18,'c1a36d'),(x,.16,z+.815*s),(2.22,.078,.015))
        for dx in (-.6,.6):
            box(METAL,(x+dx,.16,z+s*.825),(.38,.21,.021))
            inspection_plate(x+dx,.16,z+s*.842,s,.31,n*6+int(dx>0))


def service_islands():
    # Two equivalent opportunities to break sight on each half of the quay.
    # The central stairs and the path from each spawn to its first cell stay free.
    for n,side in enumerate((-1,1)):
        cabinet(-11.87,-2+side*13.12,3+n)
        cabinet(17.01,-2+side*5.68,5+n)
        winch(9.67,-2+side*14.32,7+n)
        winch(-2.19,-2+side*5.61,9+n)


def glazing(x,z,width,s,lit):
    # Layers run outwards from the existing wall skin to a drained sill.
    box((39,'847458') if lit else (39,'3e5358'),(x,5.5,z+s*.225),(width-.096,1.55,.04))
    for sign in (-1,1):
        u=x+sign*(.5*width-.043)
        box(RUBBER,(u,5.5,z+s*.248),(.031,1.578,.043))
        box(TRIM,(u,5.5,z+s*.27),(.029,1.663,.022))
        for h in (4.81,5.777,6.15):
            bolt((u,h,z+s*.282),s,.009)
        u=x+sign*(.5*width-.14)
        box(METAL,(u,4.651,z+s*.337),(.097,.116,.093))
        bolt((u,4.665,z+s*.396),s)
    for h in (4.723,5.86,6.293):
        box(METAL,(x,h,z+s*.258),(width-.076,.05,.068))
        box(TRIM,(x,h+.015,z+s*.292),(width-.082,.027,.028))
    for j in range(6):
        x0=x+(j-2.5)*.104
        box(DARK,(x0,4.674,z+s*.224),(.054,.01,.014))


def hatch(x,z,s):
    # A sealed service hatch, with dogs and the actuator on the hinge side.
    for side in (-1,1):
        v=z+side*.767
        box(METAL,(x+s*.226,4.93,v),(.086,2.47,.063))
        for h in (3.88,4.48,5.15,5.94):
            tube(STEEL,(x+s*.265,h,v),(x+s*.265,h+.136,v),.035,9)
            box(TRIM,(x+s*.255,h+.07,v-side*.079),(.043,.081,.139))
        box(GASKET,(x+s*.224,5.51,z+.346*side),(.05,.695,.609))
        box((39,'43565a'),(x+s*.259,5.51,z+.346*side),(.025,.596,.521))
        for h in (5.311,5.488,5.664):
            tube(STEEL,(x+s*.277,h,z+.05*side),(x+s*.277,h,z+.653*side),.0094,7)
    box(GASKET,(x+s*.255,4.65,z+.49),(.041,.26,.074))
    tube(STEEL,(x+s*.307,4.68,z+.49),(x+s*.307,4.68,z+.197),.024,10)
    for i in range(6):
        box(DARK,(x+s*.226,4.026+i*.048,z-.19),(.044,.019,.68))
    box(STEEL,(x+s*.24,3.641,z),(.23,.072,1.71))
    box((18,'cca255'),(x+s*.358,3.639,z),(.013,.059,1.72))
