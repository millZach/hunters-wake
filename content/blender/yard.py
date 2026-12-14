"""Weather cabinets, recovery winches and glazed operations rooms."""
from geometry import *
from outfitting import casing,bolt,inspection_plate,registration,FILM,TRIM,MOUNT,INK,GASKET

SEA=(54,'577679')
BLUE=(54,'526268')
IRON=(49,'514941')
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


def winch_end(x,h,z,s,n):
    """Stepped cast flange, a worn lip and a greased hub on the drum axis."""
    axis=V((s,0,0))
    c=V((x,h,z))
    lip=(49,'9a8667')
    painted=(48,'b15830')
    steel=(49,'77766c')
    iron=(49,'3c3f3e')
    rim=(54,'58443a')
    def pos(d,r,a):
        return c+axis*d+V((0,r*cos(a),r*sin(a)))
    def lathe(mat,rows,steps,blend=False):
        vs=[];fs=[]
        for j,(d,r) in enumerate(rows):
            for k in range(steps):
                vs.append(pos(d,r,k*tau/steps))
                if j:
                    a=(j-1)*steps+k
                    b=(j-1)*steps+(k+1)%steps
                    fs.append((a,a+steps,b+steps,b))
        geom(mat,vs,fs,blend)
    # Rolled edges curve into the flat face. Keep the profile boundaries
    # separate so the broad machined rings stay flat.
    lathe(painted,[(0,.178),(0,.685)],80)
    lathe(painted,[(0,.685),(.012,.701),(.088,.701),(.102,.688)],80,True)
    lathe(painted,[(.102,.688),(.102,.573)],80)
    lathe(lip,[(.016,.707),(.018,.716),(.033,.716),(.036,.707)],80,True)
    lathe(steel,[(.076,.701),(.081,.714),(.098,.714),(.111,.701),(.111,.685)],80,True)
    lathe(iron,[(.102,.625),(.122,.618),(.124,.61),(.124,.574)],80)
    lathe(steel,[(.124,.574),(.138,.564),(.138,.556),(.132,.551)],80,True)
    lathe(rim,[(.119,.56),(.119,.193)],72)
    lathe(iron,[(.12,.282),(.157,.266),(.17,.238),(.171,.223)],56,True)
    lathe(painted,[(.15,.228),(.29,.222),(.3,.218),(.3,.179)],48)
    lathe(iron,[(.3,.19),(.325,.19),(.338,.169),(.338,.101)],48,True)
    lathe(steel,[(.335,.129),(.362,.129),(.367,.123),(.367,.085)],40)
    tube(iron,pos(.338,0,0),pos(.37,0,0),.096,16,smooth=False)
    for j in range(12):
        a=tau*j/12
        tangent=V((0,-sin(a),cos(a)))
        # A cast stiffener flares toward the centre. The bolts and washers
        # sit just outside its narrow end.
        pts=[]
        for d,side in ((.117,-1),(.117,1),(.153,1),(.153,-1)):
            for rad,half in ((.262,.036),(.427,.018)):
                pts.append(pos(d,rad,a)+tangent*(side*half))
        geom(iron,pts,[(0,1,3,2),(2,3,5,4),(4,5,7,6),(6,7,1,0),(1,7,5,3)])
        p=pos(.116,.477,a)
        tube(GASKET,p,p+axis*.009,.051,12)
        tube(steel,p+axis*.009,p+axis*.019,.045,12)
        tube(iron,p+axis*.019,p+axis*.043,.032,6,smooth=False)
        tube(lip,p+axis*.043,p+axis*.05,.017,9)
        if j%2:
            p=pos(.337,.149,a)
            tube(steel,p,p+axis*.02,.019,6,smooth=False)
        if (j+n)%4==0:
            p=pos(.107,.651,a)
            beam((48,'ddab50'),p-.073*tangent,p+.073*tangent,.012,.038)
    # Recessed balance plugs alternate around the end plate.
    for k in range(6):
        a=tau*(k+.25)/6
        p=pos(.116,.392,a)
        tube(iron,p,p+.012*axis,.041,12)
        tube(GASKET,p+.012*axis,p+.013*axis,.022,10)


def winch(x,z,n):
    collider('reel_'+str(n),(x-1.24,0,z-.817),(x+1.24,1.658,z+.817))
    casing(EARTH,(x,.153,z),(2.48,.306,1.628),.064)
    h=.94
    tube(METAL,(x-.855,h,z),(x+.855,h,z),.45,48)
    tube(DARK,(x-.873,h,z),(x+.873,h,z),.481,48)
    # Continuous coiled hose with a shallow spiral and two narrow tracer
    # lines. Its side silhouette stays round even with the camera alongside.
    sides=58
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
    geom((22,'4c473f'),points,faces,True)
    for off in (-.623,.47):
        for i in range(sides):
            a=tau*i/sides
            def point(t):
                return (x+off+.029*sin(t),h+.539*cos(t),z+.539*sin(t))
            tube((33,'af914e'),point(a),point(a+tau/sides),.013,6,caps=False)
    for s in (-1,1):
        a=x+s*.854
        winch_end(a,h,z,s,n)
        for k in (-1,1):
            beam(BLUE,(a+.23*s,.27,z+.55*k),(a+.23*s,1.054,z+.04*k),.18,.126)
            box(HAZARD,(a+.23*s,.31,z+.57*k),(.25,.107,.241))
        strand(RAIL,[(x+u,v,z+.69*s) for u,v in (
            (-.975,.29),(-.975,1.076),(-.959,1.126),(-.918,1.155),(-.862,1.16),
            (.862,1.16),(.918,1.155),(.959,1.126),(.975,1.076),(.975,.29))],.034,12)
        for w in (-.975,.975):
            for y in (.305,.957):
                tube(IRON,(x+w,y,z+.69*s),(x+w,y+.074,z+.69*s),.053,12)
            casing(METAL,(x+w,.329,z+.69*s),(.19,.068,.184),.023,2)
            for j in (-1,1):
                p=V((x+w+j*.067,.356,z+.713*s))
                tube(MOUNT,p,p+V((0,.038,0)),.016,6,smooth=False)
        box((18,'c1a36d'),(x,.16,z+.815*s),(2.22,.078,.015))
        for dx in (-.6,.6):
            box(METAL,(x+dx,.16,z+s*.825),(.38,.21,.021))
            inspection_plate(x+dx,.16,z+s*.842,s,.31,n*6+int(dx>0))


def service_islands():
    set_group("SERVICE")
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
