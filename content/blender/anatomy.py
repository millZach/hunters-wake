"""Surface construction in metres. Rigid hardware is kept off soft-joint folds."""
from geometry import *
from pathlib import Path
import json

parts=json.loads((Path(__file__).with_name('parts')/'kestrel.json').read_text())
SKIN=(24,'a3684e')
HAIR=(25,'231d1c')
SEAM=(17,'624233')
STITCH=(17,'b39872')
WEB=(17,'383735')
TRIM=(6,'675c4e')


def strand(mat,path,radii,n=7):
    """Parallel-transport a continuous section without flipping along the path."""
    path=list(map(V,path))
    u=None
    vs=[];fs=[]
    for j,p in enumerate(path):
        tangent=(path[min(j+1,len(path)-1)]-path[max(0,j-1)]).normalized()
        if u is None:
            u=tangent.cross(V((0,1,0)) if abs(tangent.y)<.9 else V((1,0,0)))
        u=(u-u.dot(tangent)*tangent).normalized()
        v=tangent.cross(u)
        r=radii[j] if isinstance(radii,(list,tuple)) else radii
        for i in range(n):
            a=i*tau/n
            vs.append(p+r*(cos(a)*u+sin(a)*v))
            if j:
                a=(j-1)*n+i;b=(j-1)*n+(i+1)%n
                fs.append((a,b,b+n,a+n))
    geom(mat,vs,fs,True)


def garment(mat,rings,n=38,side=1,fold=.006,steps=6,seed=17,cap=True,welt=False):
    """Loft fabric over anatomical sections with compression folds and seams."""
    vs=[];fs=[]
    mids=[list(row) for row in rings]
    for j in range((len(rings)-1)*steps+1):
        u=j/steps
        i=min(len(rings)-2,int(u))
        h=u-i
        a,b,c,d=[mids[max(0,min(ix,len(rings)-1))] for ix in (i-1,i,i+1,i+2)]
        def cubic(t):
            p,q,r,s=a[t],b[t],c[t],d[t]
            return q+.5*h*((r-p)+h*(2*p-5*q+4*r-s+h*(-p+3*q-3*r+s)))
        y,x,z,w,depth=[cubic(t) for t in range(5)]
        for k in range(n):
            theta=tau*k/n
            wave=sin(89*y+5*sin(theta+seed)+2.1*sin(3*theta+y*12))
            tuck=sin(22*y+4*sin(2*theta-.8)+seed)
            # Structural folds concentrate at compression points and taper off at the seam.
            pressure=.56+.52*sin(pi*h)**2
            pressure*=.78+.22*cos(15*y-3*theta+seed)
            crease=fold*(.45*wave+.57*tuck+.29*sin(7*theta+y*24)+.17*sin(15*theta+seed+8*y))
            crease+=pressure*fold*(.32-.97*math.exp(-((wave+.79)*2.68)**2))
            vs.append((side*(x+(w+crease)*cos(theta)),y+.1*crease,z+(depth+crease)*sin(theta)))
            if j:
                a0=(j-1)*n+k;b0=(j-1)*n+(k+1)%n
                fs.append((a0,a0+n,b0+n,b0) if side==1 else (b0,b0+n,a0+n,a0))
    if cap:fs.extend([tuple(range(n)),tuple(reversed(range(len(vs)-n,len(vs))))])
    geom(mat,vs,fs,True)
    if welt:
        for j in (0,n//2):
            path=[V(p)+V((side*(.001 if j==0 else -.001),0,0))for p in vs[j::n]]
            strand((17,'4c382e'),path,.0038,6)
            for i in range(0,len(path)-1,2):
                offset=V((side*.002,0,-.002))
                strand((17,'94715a'),[path[i]+offset,path[i].lerp(path[i+1],.65)+offset],.0011,4)
    if not cap:
        for j in (3*steps,4*steps):
            rim=vs[n*j:n*(j+1)]
            strand((17,'583d31' if j==4*steps else '976850'),rim+[rim[0]],.0033,8)


def curved_panel(mat,path,width,axis=(1,0,0),edge=None):
    path=list(map(V,path));vs=[];fs=[]
    for i,p in enumerate(path):
        tangent=(path[min(i+1,len(path)-1)]-path[max(i-1,0)]).normalized()
        u=V(axis)
        u=(u-tangent*u.dot(tangent)).normalized()
        vs.extend((p-u*width/2,p+u*width/2))
        if i:fs.append((2*i-2,2*i-1,2*i+1,2*i))
    geom(mat,vs,fs,True)
    if edge:
        for j in range(2):strand(edge,vs[j::2],.0019,5)


def face():
    # Derived CC0 facial topology. Mouth and eye rims retain full resolution.
    head=parts['face']
    ob=mesh("CYB_head_24_Pigment",[blender(v)for v in head['v']],head['f'],SKIN,[True]*len(head['f']))
    color=ob.data.color_attributes.new(name='Pigment',type='BYTE_COLOR',domain='POINT')
    for i,rgb in enumerate(head['rgb']):
        color.data[i].color=tuple((c/255)**2 for c in rgb)+(1,)
    # Smooth only the face before binding. Preserve the fine orbital and lip loops.
    bpy.context.view_layer.objects.active=ob
    ob.select_set(True)
    mod=ob.modifiers.new("Facial contours","SUBSURF")
    mod.levels=1
    bpy.ops.object.modifier_apply(modifier=mod.name)
    ob.select_set(False)
    # Intersect the actual smoothed surface for roots, brows and temples.
    # This also keeps the fine hair details attached after facial proportion edits.
    from mathutils.bvhtree import BVHTree
    skin=BVHTree.FromPolygons([(v.co.x,v.co.z,-v.co.y) for v in ob.data.vertices],
                              [tuple(p.vertices) for p in ob.data.polygons])
    def skin_point(x,y,lift):
        q=skin.ray_cast((x,y,-.34),(0,0,1),.31)[0]
        if q is None:
            raise ValueError("No surface at the brow")
        return q+V((0,0,-lift))
    for side in (-1,1):
        x=side*.0312
        ellipsoid((26,'d4c7b6'),(x,1.634,-.1261),(.01365,.01205,.0136),24,16)
        ellipsoid((27,'593721'),(x,1.634,-.1383),(.00615,.00615,.00173),20,12)
        ellipsoid((27,'110d0b'),(x,1.6344,-.1396),(.0033,.0035,.00087),18,10)
        ellipsoid((28,'cbd5d7'),(x-.0024,1.6354,-.14056),(.00078,.00069,.00034),8,5)
        upper=[(.0168,1.6332,-.144),(.023,1.636,-.142),(.030,1.6371,-.1407),
               (.037,1.6366,-.1402),(.044,1.6348,-.1383),(.049,1.6344,-.1361)]
        strand((24,'714333'),[(side*a,b+.001,c)for a,b,c in upper],
               [.0004,.0013,.0023,.0017,.0011,.00045],8)
        strand((25,'241817'),[(side*a,b,c-.0007)for a,b,c in upper],
               [.00035,.00063,.00077,.00076,.00076,.00014],6)
        # Wet lower eyelid and small tear duct under the sclera.
        lower=[(.0172,1.6329,-.1431),(.022,1.630,-.1406),(.030,1.6284,-.1395),
               (.037,1.6291,-.1384),(.044,1.6318,-.1364),(.048,1.6343,-.1347)]
        strand((24,'975b46'),[(side*a,b,c)for a,b,c in lower],
               [.00041,.0011,.00123,.0011,.00092,.00038],7)
        strand((24,'b77762'),[(side*a,b+.0006,c-.00058)for a,b,c in lower],.00037,5)
        for i in range(11):
            u=i/10
            path=[(side*(.031+.014*u),1.6378-.0027*u,-.1411+.0031*u),
                  (side*(.0315+.015*u),1.6376-.0021*u,-.1424+.003*u),
                  (side*(.032+.016*u),1.6383-.0016*u,-.143+.0027*u)]
            strand(HAIR,path,[.00028,.00018,.00004],4)
        # Brows follow the orbital ridge. Keep a thin copper accent at the temple.
        rand=Random(791+side)
        def brow(t,offset=0,lift=.00082):
            x=.012+.047*t
            y=1.649+.0044*sin(t*2.91)-.0064*t**4+offset
            return skin_point(side*x,y,lift)
        def width(t):
            return .00026+.00157*min(1.,t*11.)*(1-.81*t**2)
        strand(HAIR,[brow(i/36) for i in range(37)],[width(i/36) for i in range(37)],8)
        for i in range(56):
            t=i/59
            h=width(t)+rand.uniform(.00023,.00121)*(1-t)
            strand((25,rand.choice(('32231c','281a18','1e1816'))),
                   [brow(t,-h,.00092),brow(t+.028,.15*h,.00122),brow(t+.062,h,.00098)],
                   [.00035,.00029,.000067],4)
        # A low, fitted temple contact. The opaque seal is inset under its rim.
        contour=[]
        for i in range(22):
            t=i/21
            xx=.049+.015*t
            yy=1.628-.0068*sin(t*2.47)+.007*t*t
            contour.append(skin_point(side*xx,yy,.00155))
        strand((22,'302925'),contour,[.0007+.00128*i/21 for i in range(22)])
        strand((6,'9e835f'),[p+V((0,.00059,-.00071)) for p in contour],.00082)
        pt=contour[-1]
        ellipsoid((3,'635c53'),pt,(.0038,.006,.0048),16,8)
        ellipsoid((23,'cd873b'),pt+V((side*.00062,0,-.0044)),(.0013,.0021,.00062),10,6)
        ear=V((side*.081,1.617,-.059))
        for z in (-.003,.003):
            strand((6,'a59178'),[pt+V((0,z,0)),(side*.070,1.626+z,-.102),
                    (side*.074,1.622+z,-.079),ear+V((0,z,0))],.00101)
        # Behind-ear receiver, with a ceramic shield and a small retaining screw.
        tube((3,'cabfab'),(side*.070,1.616,-.053),(side*.083,1.616,-.053),.022,19,.019)
        tube(METAL,(side*.083,1.616,-.053),(side*.085,1.616,-.053),.012,18)
        tube(TRIM,(side*.085,1.616,-.053),(side*.086,1.616,-.053),.005,8)
        strand(METAL,[(side*.079,1.610,-.053),(side*.077,1.59,-.026),(side*.060,1.566,.014),
                      (side*.036,1.543,.019)],.0038)
    # Dark mouth interior is visible through the lip line in profile.
    ellipsoid((24,'381a16'),(0,1.5679,-.159),(.022,.0042,.0054),28,12)
    hair(skin)


def hair(skin):
    origin=V((0,1.644,-.046))
    def edge(a):
        # Curved roots with a shallow widow's peak and two low temples.
        return 1.693-.612*cos(a)+.036*cos(6*a)+.012*cos(11*a+.58)-.103*abs(sin(a))**4
    def surface(direction,raise_by):
        d=direction.normalized()
        hit=skin.ray_cast(origin,d,.225)[0]
        if hit is None:hit=origin+d*.087
        return hit+d*raise_by
    def at(a,t,extra):
        return surface(V((sin(t)*sin(a),cos(t),-sin(t)*cos(a))),extra)
    n=138
    vs=[];fs=[]
    for j in range(33):
        for i in range(n):
            a=tau*i/n
            t=(j+.05)/32.05*edge(a)
            vs.append(at(a,t,.0019))
            if j:
                l=(j-1)*n+i;k=(j-1)*n+(i+1)%n
                fs.append((l,k,k+n,l+n))
    fs.append(tuple(range(n)))
    geom((25,'231c1b'),vs,fs,True)
    rand=Random(1924)
    for i in range(234):
        a=rand.uniform(-1.64,1.64)
        t=edge(a)
        start=rand.uniform(.002,.049)
        path=[at(a+.006*sin(k+i),t+start-.027*k,.00024+.00056*k) for k in range(5)]
        strand((25,rand.choice(('211815','2a1b16','31201b'))),path,
               [.000076,.00027,.00043,.00052,.00029],3)
    for i in range(-9,10):
        a=i*.154
        t=edge(a)
        path=[]
        basis=[]
        theta=math.atan2(sin(t)*cos(a),cos(t))
        for j in range(72):
            u=j/71
            side=sin(a)*sin(t)*(.979-.812*u**3)
            radius=sqrt(max(.015,1.-side*side))
            phi=-theta+(2.098+theta)*u
            d=V((side,radius*cos(phi),radius*sin(phi)))
            p=surface(d,.0031+.0018*min(1.,u*13))
            path.append(p)
            basis.append(d)
        strand(HAIR,path,[.0007+.00327*min(1,j/7)for j in range(len(path))],7)
        for k in range(3):
            braided=[]
            for j,(p,d) in enumerate(zip(path,basis)):
                axis=(path[min(j+1,71)]-path[max(j-1,0)]).normalized()
                across=d.cross(axis).normalized()
                b=j*1.71+pi*i+tau*k/3
                r=min(1.,(j+1)/8)
                braided.append(p+(.0031*across*sin(b)+.0029*d*cos(b))*r)
            strand((25,['31221c','211815','3c2d24'][k]),braided,
                   [.00044+.00199*min(1,j/8)for j in range(len(path))],5)
        for j in range(4):
            l=rand.randint(3,47)
            length=rand.randint(4,12)
            strand((25,'352722'),[p+d*(.004+.0021*sin(pi*j/length))
                  for j,(p,d) in enumerate(zip(path[l:l+length],basis[l:l+length]))],.00028,4)
    for j in range(12):
        a=tau*j/12
        path=[(.028*cos(a),1.608+.021*sin(a),.025),
              (.039*cos(a),1.602+.035*sin(a),.054),
              (.036*cos(a-.65),1.595+.034*sin(a-.65),.082),
              (.015*cos(a-1.3),1.597+.015*sin(a-1.3),.090)]
        strand((25,'241b18' if j%3 else '372923'),path,[.007,.011,.012,.007])
    tube(WEB,(0,1.606,.034),(0,1.604,.045),.036,24)


def glove(s):
    g=parts['glove']
    geom((22,'333231'),[(s*x,y,z)for x,y,z in g['v']],g['f'],True)
    # Rubber-coated knuckle guards, articulated palm and cuff seams.
    for i in range(4):
        z=-.21+i*.024
        ellipsoid((22,'43423c'),(s*(.310-.004*abs(1-i)),.801+.003*i,z),
                  (.0067,.015,.0094),10,8)
    for j in (-1,1):
        strand(WEB,[(s*.31,.818,-.163+j*.024),(s*.313,.841,-.157+j*.021),
                    (s*.306,.869,-.142+j*.017)],.0024)
    tube(WEB,(s*.285,.88,-.137),(s*.283,.892,-.132),.046,20,.05)
    box(DARK,(s*.332,.907,-.126),(.014,.034,.055))
    box((23,'c78c43'),(s*.34,.909,-.13),(.003,.003,.023))


def roll():
    # Cinched canvas roll with raised binding stitches, coiled ends and buckles.
    for s in (-1,1):
        for k in range(4):
            r=.016+.014*k
            rim=[(s*.175,1.055+r*cos(j*tau/32),.177+r*sin(j*tau/32))for j in range(33)]
            strand((17,'554239' if k%2 else '312721'),rim,.0047,7)
        for a in (.099,.129):
            path=[(s*a,1.055+.076*cos(j*tau/36),.177+.076*sin(j*tau/36))for j in range(37)]
            strand((17,'785640'),path,.0034,6)
        box(TRIM,(s*.115,1.062,.254),(.045,.032,.013))
        box(WEB,(s*.115,1.062,.262),(.029,.02,.007))
    for i in range(21):
        x=-.167+.016*i
        strand((17,'745742'),[(x,1.031,.247),(x+.008,1.031,.248)],.0014,5)


def webbing():
    # Two fitted shoulder straps and a folded diagonal rain flap.
    for s in (-1,1):
        strap=[(s*.126,1.026,-.112),(s*.122,1.129,-.112),(s*.127,1.236,-.128),
               (s*.144,1.338,-.143),(s*.154,1.408,-.120),(s*.160,1.447,-.096),
               (s*.158,1.459,.019),(s*.142,1.397,.084),(s*.141,1.279,.107),
               (s*.119,1.115,.109),(s*.112,1.047,.123)]
        curved_panel(WEB,strap,.036,edge=SEAM)
        for i in range(1,len(strap)):
            p,q=map(V,(strap[i-1],strap[i]))
            for k in range(8):
                pt=p.lerp(q,k/8)
                shift=V((s*.013,0,-.0028 if i<6 else .0028))
                strand((17,'8d7559'),[pt+shift,p.lerp(q,(k+.41)/8)+shift],.00078,4)
        for i in (1,3):
            p=strap[i]
            box(TRIM,(p[0],p[1],p[2]-.006),(.041,.032,.009))
            box(WEB,(p[0],p[1],p[2]-.012),(.029,.02,.005))
        for i in range(4):
            y=1.237+.017*i
            strand(SEAM,[(s*.196,y,.036),(s*.238,y,.073),(s*.299,y,.058)],.0024)
        for y in (.703,.755):
            box(WEB,(s*.216,y,.008),(.035,.017,.149))
            box(TRIM,(s*.235,y,.015),(.009,.019,.025))
    flap=[(-.108,1.526,-.116),(-.093,1.49,-.148),(-.031,1.454,-.17),
          (.029,1.416,-.166),(.069,1.38,-.175),(.073,1.34,-.184),(.049,1.246,-.181),
          (.029,1.187,-.163),(-.017,1.123,-.161),(-.054,1.048,-.15)]
    curved_panel((17,'744531'),flap,.037,edge=SEAM)
    strand((6,'a28764'),[(x+.010,y,z-.0035)for x,y,z in flap],.0022)
    for i in range(1,len(flap)):
        a,b=V(flap[i-1]),V(flap[i])
        for j in range(4):
            p=a.lerp(b,j/4)+V((.009,0,-.005))
            box(TRIM,p,(.007,.0025,.003))
    for i in range(5):
        x=-.134+.061*i
        z=-.148*sqrt(max(0,1-(x/.189)**2))
        box(WEB,(x,1.001,z-.003),(.018,.081,.012))
    for x in (-.042,.042):
        tube(TRIM,(x,1.005,-.155),(x,1.005,-.162),.0055,8)
