"""Kestrel's cut panels. The seam and a panel sample the same surface in metres."""
from geometry import *
from anatomy import strand
from casque import path_sample

CLOTH=(40,'965a40')
BIND=(40,'744430')
WORN=(40,'ae7955')
LINING=(40,'522f24')
THREAD=(17,'ae8666')
CORD=(17,'463930')
HIDE=(17,'493c33')
TWILL=(17,'544c48')
WEB=(17,'383432')
EDGE=(17,'6c5b4c')
TRIM=(6,'ae9373')
CARBON=(22,'302e2b')
BONE=(41,'dcceb6')


def stitches(path,stride=.008,direction=(0,.001,0),size=.00063,mat=THREAD):
    left=0
    for p,q in zip(path,path[1:]):
        delta=q-p
        length=delta.length
        if length<.00001:continue
        while left<length:
            a=p+delta*(left/length)+V(direction)
            strand(mat,[a,a+delta*(stride*.56/length)],size,4)
            left+=stride
        left-=length


def panel(mat,rows,loop=False,flip=False):
    n=len(rows[0])
    faces=[]
    for j in range(len(rows)-1):
        for i in range(n if loop else n-1):
            p=j*n+i;q=j*n+(i+1)%n
            face=(p,p+n,q+n,q)
            faces.append(face[::-1] if flip else face)
    geom(mat,[p for row in rows for p in row],faces,True)


def bell(t):
    return math.exp(-t*t) if abs(t)<3.2 else 0.


def pleat(d,width):
    """Fabric returning under a lip. Keep a fine pinched valley on one side."""
    t=d/width
    return .89*bell(t-.46)-.79*bell(1.89*(t+.61))-.23*bell(.88*(t-1.92))


def loft(keys,y):
    for i in range(1,len(keys)):
        if y<=keys[i][0]:
            t=max(0,(y-keys[i-1][0])/(keys[i][0]-keys[i-1][0]))
            return path_sample(keys,i-1+t)[1:]
    return keys[-1][1:]


def loop(site,y,n=72):
    return [site(k*tau/n,y)for k in range(n)]


def mark(mat,points,width,thread=None):
    strand(mat,points,width,6)
    if thread is not None:
        stitches(points,.0058,thread,.0005)


def closed(points):
    return points+[points[0]]


# (height, centre X and Z, width and depth radii) in the shared rest pose.
# Stitching is built here before the rig's lateral fit is applied.
body_profile=[
    (1.079,0,.012,.151,.111),(1.097,0,.011,.156,.112),
    (1.131,0,.012,.154,.113),(1.204,0,.007,.161,.116),
    (1.268,0,-.001,.177,.131),(1.315,0,-.008,.183,.132),
    (1.364,0,-.013,.190,.117),(1.399,0,-.015,.213,.104),
    (1.426,0,-.017,.206,.093),(1.451,0,-.022,.164,.085),
    (1.474,0,-.026,.087,.066),(1.484,0,-.026,.058,.046)]


def bodice(a,y,lift=0):
    sx,cz=sin(a),cos(a)
    _,z,w,d=loft(body_profile,y)
    x=sx*w
    front=max(0.,cz);back=max(0.,-cz)
    # Tension runs between the offset fastening, armholes and the belt.
    fold=.0023*sin(9*a+14*y)+.0017*sin(17*a+7*y)
    fold+=.0031*sin(6*a-22*y)*bell((y-1.18)*7.)
    for h,k,r,u,wide in [(1.111,-.19,.012,.0073,.188),(1.135,.62,.011,.0083,.128),
                         (1.188,.53,.021,.0092,.204),(1.224,.42,.012,.0058,.142),
                         (1.255,.247,.016,.008,.163),(1.321,.112,.02,.0059,.196),
                         (1.37,-.364,.013,.006,.086),(1.408,-.63,.018,.004,.117)]:
        line=y-h-x*k-.009*sin(a*2.9+h*36)
        fold+=u*pleat(line,r)*bell((x+.044)/wide)*front
    fold+=.012*pleat(y-1.154+abs(x)*.29+.013*cos(4*a),.013)*(.5+.5*back)
    fold+=.0077*pleat(y-1.222+.011*sin(8*a)+x*.31,.016)*back
    fold+=.0074*pleat(y-1.333+.055*abs(sx)+.026*sin(6*a),.019)*sx*sx
    fold+=.004*sin(13*a-6*y)*bell((y-1.381)*11)
    fold+=.0016*cos(19*a+38*y)*sin(14*a-31*y)
    fold+=.0023*pleat(y-1.253-x*.75+.015*sin(6*a),.009)*front
    fold+=.00137*sin(11*a-43*y)*sin(9*a+62*y)
    fold+=lift
    # Flat-cut back and small gather under each arm.
    zz=z-(d+fold)*cz-.013*front*bell((y-1.319)/.048)*bell((abs(sx)-.50)/.38)
    yy=y+bell((y-1.081)/.022)*(.016*sx+.007*sin(5*a))
    # The upper seam drops below the clavicle at the open neck.
    yy-=.061*front**4*max(0.,(y-1.404)/.08)**1.154
    return V((sx*(w+fold),yy,zz))


def storm_flap():
    # An overlapping, double-stitched storm flap. Its edge curves back from
    # the shoulder towards the opposite hip. Storm hardware is concealed.
    def bind_angle(t):
        return path_sample([(.058,),(-.179,),(-.458,),(-.72,),(-.684,),(-.168,),(.44,)],t*6)[0]
    rows=[]
    for i in range(87):
        t=i/86
        y=1.079+.37*t
        a=bind_angle(t)
        row=[]
        for j in range(20):
            k=j/19
            angle=a+.482*k
            lift=.0043+.0059*(1.-k)+.0018*sin(pi*k)
            ripple=.0029*sin(9*t+5*k)*sin(pi*k)
            row.append(bodice(angle,y,lift+ripple))
        rows.append(row)
    panel(CLOTH,rows)
    edge=[r[0] for r in rows]
    panel(LINING,[edge,[p+V((.001,0,.0071))for p in edge]])
    for i in (0,2,16,19):
        path=[row[i] for row in rows]
        if i in (0,19):mark(BIND,path,.00182)
        else:stitches(path,.0059,(0,0,-.00125),.00054)
    for t in (.067,.574,.875):
        j=int(t*86)
        p=rows[j][4]
        normal=(rows[j+1][4]-rows[j-1][4]).cross(rows[j][5]-rows[j][3]).normalized()
        tube((6,'77583e'),p,p+normal*.0018,.0055,17)
        tube(TRIM,p+normal*.0018,p+normal*.0026,.0041,17)
        tube((6,'664835'),p+normal*.0026,p+normal*.0031,.0028,16)
    mark(WORN,rows[0],.00131)


def collar():
    # A separate stand with an open throat and two turned-back edges.
    # Back is longer than the front so the neck and implant remain exposed.
    n=109
    def site(t,u,inside=0):
        # The windward leaf crosses the other side of the stand, with a
        # shallow diagonal opening for the chin. Separate the overlap in
        # depth so the lip never runs coplanar with the lining.
        a=-.234+.513*u**1.72
        a=a+(tau-2*a)*t+.301-.151*u
        x=sin(a);z=-cos(a)
        front,back=max(0,-z),max(0,z)
        top=1.52-.012*back**5+.013*abs(x)-.062*front**2+.010*x+.007*sin(3*a-.61)
        top+=.023*bell(t/.154)-.007*bell((t-1)/.13)
        # Turn up the back of the storm collar to shelter the implant.
        # Leave room under the jaw when she looks down into the wind.
        top+=(.041+.0055*x)*(1.-front**1.47)+.006*back**3
        low=1.406-.012*front+.004*sin(4*a)
        y=low+(top-low)*u
        width=.119-.017*u+.031*u**3+.006*cos(2*a+.5)
        width+=.006*bell((u-.745)/.173)*back
        depth=.119-.017*u+.016*u**3+.012*front+.016*bell(t/.1)
        roll=0
        for h,severity,slope in [(.22,.0104,.17),(.51,.0085,.23),(.748,.0063,-.09)]:
            roll+=severity*pleat(u-h+slope*sin(2*a+u)+.038*cos(5*a),.104)
        roll+=.0027*sin(7*a-4*u)+.0015*sin(13*a+u)
        roll+=.0068*pleat(u-.643+.211*cos(2*a-1.42),.078)*bell((t-.28)/.134)
        lip=.0035*bell((u-.97)/.043)
        return V((x*(width+roll+lip-inside),y,-.026+z*(depth+roll+lip-inside)))
    outer=[[site(i/(n-1),j/31)for i in range(n)] for j in range(32)]
    # Match each lining ring to the outside. Long chords would cross
    # through the depressed folds near the back of the stand.
    roll=[(1.009,.003)]+[(j/31,.0077)for j in range(31,-1,-1)]
    inner=[[site(i/(n-1),u,d)for i in range(n)]for u,d in roll]
    panel(CLOTH,outer+inner[:2])
    panel(LINING,inner[1:])
    for i in (0,n-1):
        panel(BIND,[[r[i],site(i/(n-1),j/31,.008)] for j,r in enumerate(outer)])
        mark(WORN,[r[i]for r in outer],.00237)
    for path in (outer[29],outer[31]):
        mark(BIND,path,.00136,(0,.0017,0))
    wet=Random(2743)
    for i in range(44):
        a=wet.uniform(.018,.984)
        p=site(a,1.)
        r=.00052+.0013*wet.random()**2
        ellipsoid((55,'7d4936'),p,(r,r*.88,r),8,5)
    for k in (2,29,79,n-3):
        path=[outer[j][k]for j in range(31)]
        mark(BIND,path,.00117,(0,0,-.00143))


def shoulders():
    # Two loose storm vents. The upper one arches away from the back,
    # shading the short, straighter panel over the waist. The straps are
    # fitted over both vents after sewing the turned hems.
    for upper in (False, True):
        rows=[]
        for j in range(36):
            t=j/35
            row=[]
            for i in range(85):
                v=i/84
                a=pi*(.5+v) if upper else pi*(.616+.768*v)
                arch=sin(pi*v)
                if upper:
                    top=1.432+.019*arch+.004*sin(4*a)
                    hem=1.302+.044*arch**1.48+.0041*sin(7*a+.92)
                    ease=.005+.023*t**2+.0068*arch+.0044*sin(9*a+3*t)*t
                else:
                    top=1.383+.013*arch
                    hem=1.204+.006*sin(3*a)-.013*arch+.0034*cos(7*a)
                    ease=.0015+.017*t*t+.0032*sin(11*a+t*1.8)*t
                y=top+(hem-top)*t
                ease+=.0026*sin(6*a-2*t)+.0012*sin(21*a+4*t)
                ease+=.002*pleat(1.-t-.033,.031)
                row.append(bodice(a,y,ease))
            rows.append(row)
        panel(CLOTH,rows,flip=True)
        inner=[p+V((-p.x*.018,.0021,-.0036))for p in rows[-1]]
        panel(LINING,[rows[-1],inner],flip=True)
        panel(LINING,[inner,[p+V((0,.014,-.0015))for p in inner]],flip=True)
        for side in (0,-1):
            mark(BIND,[r[side]for r in rows],.0018)
        mark(BIND,rows[-1],.00157)
        stitches(rows[-3],.0057,(0,0,.00163),.00046)
        if not upper:
            for col in (41,43):
                mark(BIND,[row[col]for row in rows],.001,(0,0,.00176))


def adjuster(rows,i,side):
    # A round-edged slide with a captive centre bar. Follow both the
    # across-body slope and the pitch of the stretched leather underneath.
    out=V((0,0,side))
    p,q=rows[i][0],rows[i][-1]
    across=(q-p).normalized()
    rise=(rows[i+2][4]-rows[i-2][4]).normalized()
    normal=across.cross(rise).normalized()*side
    if normal.dot(out)<0:normal=-normal
    center=(p+q)*.5+normal*.0039
    half=(q-p).length*.5+.00132
    def point(x,y,z=0):
        return center+x*across+y*rise+z*normal
    loop=[]
    for j in range(4):
        a=pi*.5*j
        x=(half-.0023)*(1 if j in (0,3) else -1)
        y=.0071*(1 if j<2 else -1)
        for k in range(6):
            angle=a+pi*.1*k
            loop.append(point(x+.0023*cos(angle),y+.0023*sin(angle)))
    strand(TRIM,closed(loop),.00183,9)
    tube(TRIM,point(-half,0),point(half,0),.00148,10)
    tube(TRIM,point(-.0088,0),point(.0088,0),.00213,12)
    strand(TRIM,[point(0,0,.0016),point(.0003,.005,.0022),point(.0005,.011,.0016)],.00112,8)
    # The strap doubles back through the slot. Allow the cross bar to
    # hide the join and keep the bar tack clear of the return loop.
    tab=[]
    for j in range(5):
        tab.append([x+normal*(.00196+.0015*(j/4)**3)for x in rows[i-5+j]])
    panel(HIDE,tab,flip=side>0)
    mark(CORD,tab[0],.00151)
    for j in (1,2):stitches(tab[j],.0047,out*.00095,.00047,EDGE)
    for j in (i-6,i-7):
        strand(CORD,[x+out*.0024 for x in rows[j]],.00205,7)


def coat():
    rows=[loop(bodice,1.079+.405*j/102,112) for j in range(103)]
    panel(CLOTH,rows,True)
    for i in (0,2,3):
        mark(BIND if i!=2 else WORN,closed(rows[i]),.00172)
    for side in (-1,1):
        for a in (1.12,1.61,2.08):
            line=[bodice(side*(a-.082*sin(t*pi/66)),1.084+.342*t/66,.001)for t in range(67)]
            mark(BIND,line,.00137,(side*.00147,0,0))
    shoulders()
    storm_flap()


arm_profile=[
    (.891,.288,-.056,.043,.042),(.929,.282,-.047,.042,.042),
    (.966,.281,-.027,.046,.049),(1.041,.275,.008,.052,.056),
    (1.086,.27,.018,.055,.059),(1.123,.262,.022,.050,.053),
    (1.17,.251,.017,.051,.053),(1.258,.229,-.002,.060,.069),
    (1.332,.214,-.009,.064,.078),(1.38,.205,-.013,.064,.081),
    (1.406,.197,-.014,.061,.077),(1.426,.183,-.012,.051,.062),
    (1.445,.166,-.016,.035,.042),(1.452,.151,-.017,.007,.011)]


def cuff_seal(s):
    # The ribbed seal is a continuous surface between the glove and the
    # rain sleeve. Its centre follows the wrist bend, the clamp never bends.
    rib=[]
    for j in range(57):
        u=j/56
        y=.842+.09*u
        x=.295-.01*u
        z=-.081+.036*u
        r=.033+.0063*u+.0025*sin(9*pi*u)**4
        rib.append([(s*(x+r*sin(tau*i/36)),y,z-(r+.004)*cos(tau*i/36)) for i in range(36)])
    panel((22,'282725'),rib,True,s<0)
    set_group("CYB_cuff")
    def band(y,width,r,d,mat):
        rows=[]
        for h,delta in [(-width/2,-.003),(-width/2+.002,0),(width/2-.002,0),(width/2,-.0025)]:
            rows.append([(s*(.286+(r+delta)*sin(tau*i/56)),y+h,
                -.051+.19*h-(d+delta)*cos(tau*i/56)) for i in range(56)])
        panel(mat,rows,True,s<0)
    band(.91,.029,.049,.049,(22,'332e2a'))
    for y in (.899,.92):
        band(y,.0045,.0499,.0499,(17,'53463b'))
    # A bevelled ceramic housing, retaining studs, inset glass and a
    # recessed status slit. Build these rigid parts in forearm coordinates.
    def bezel(x,w,h,b,mat):
        pts=[]; faces=[]
        for depth,r in x:
            half=w*.5-r
            high=h*.5-r
            for u,v in [(-high,-half+b),(-high+b,-half),(high-b,-half),(high,-half+b),
                        (high,half-b),(high-b,half),(-high+b,half),(-high,half-b)]:
                pts.append((s*depth,.91+u,-.051+v))
            if len(pts)>8:
                k=len(pts)-8
                for i in range(8):
                    j=(i+1)%8
                    faces.append((k+i-8,k+j-8,k+j,k+i))
        faces.append(tuple(range(k,k+8)))
        geom(mat,pts,faces if s>0 else [f[::-1] for f in faces])
    bezel([(.32,0),(.339,0),(.343,.0026)],.058,.034,.005,DARK)
    bezel([(.342,0),(.344,.001)],.036,.014,.002,(22,'161818'))
    box((23,'c78c43'),(s*.3445,.91,-.051),(.0011,.0026,.023))
    for t in (-1,1):
        for d in (-1,1):
            p=V((s*.3429,.91+t*.0087,-.051+d*.022))
            tube(STEEL,p,p+V((s*.0011,0,0)),.00159,9)
            tube(DARK,p,p+V((s*.00125,0,0)),.00078,6)
    set_group("CYB_arm")


def sleeve(s):
    cuff_seal(s)
    def arm(a,y,lift=0):
        x,z,w,d=loft(arm_profile,y)
        sa,ca=sin(a),cos(a)
        elbow=bell((y-1.122)/.084)
        delta=.0016*sin(7*a+31*y+s)+.0011*sin(13*a-24*y)
        # The large outer tube hangs across the elbow. Shorter, steeper
        # pinches meet it on the inside. No two folds circle the entire limb.
        for h,slope,depth,width,phase in [
            (.948,.033,.0097,.013,1.1),(.986,-.048,.0106,.013,2.5),
            (1.035,-.073,.0084,.021,-.23),(1.072,-.017,.0092,.012,.08),
            (1.096,.031,.0137,.011,1.1),(1.135,.043,.0104,.016,.371),
            (1.169,.035,.0154,.013,2.971),(1.216,-.012,.0088,.014,1.2),
            (1.251,-.033,.0101,.017,.53),(1.303,-.057,.0096,.019,1.5),
            (1.355,.04,.0054,.017,2.11)]:
            u=a+phase+s*(.293+.38*sin(27*h))
            line=y-h+slope*sin(u)+.0074*sin(2*u+4*y)+.0032*sin(4*a-13*h)
            line+=s*.008*cos(36*h)+.006*cos(5*a+24*h)*sin(h*67)
            # The fabric bunches at the bend and opens out into a smooth
            # field below the shoulder. Terminate ridges at tension seams.
            weight=(.5+.5*cos(u+.524*phase))**1.32
            delta+=depth*(.135+.88*weight)*(.9*pleat(line,width)
                +.136*pleat(line+.016+.005*sin(4*u),width*.52))
        delta+=bell((y-1.19)/.104)*(.009*pleat(.056*cos(a+.35)+y-1.182,.019)
            +.0056*pleat(y-1.161+.077*sin(a-1.29),.014))*(.5+.5*sin(a))
        delta+=.005*pleat(sin(a+.4*s)+.52*(y-1.06),.16)*bell((y-1.007)/.081)
        # Fine pulls at the inset seam and long compression folds at the cuff.
        delta+=.0028*bell((y-1.051)/.107)*sin(6*a-13*y+s)*cos(4*a+21*y)
        delta+=.0024*bell((y-1.34)/.084)*pleat(y-1.334-.039*cos(3*a+s),.007)
        delta+=elbow*(.0041*cos(5*a+y*21)+.0022*sin(8*a-y*19))
        delta+=bell((y-1.332)*11.)*.0067*pleat((a-1.71)+3.89*(y-1.316),.162)
        delta+=bell((y-1.351)*13.)*.0042*cos(a*9+21*y)
        # Rain cloth draws taut across the outside of the elbow and stacks
        # in alternating diagonal folds along the inside of the arm.
        pull=sin(a+.28*s)
        delta+=bell((y-1.127)/.105)*(
            .0093*pleat(y-1.128+.038*cos(a-.94*s)+.0036*sin(a*3),.0096)
            -.0057*pleat(y-1.084-.069*pull,.0084))*(.6+.37*ca)
        delta+=.0082*pleat(y-1.268+.052*sin(a+.73*s),.014)*bell((y-1.24)/.071)
        delta+=.0048*pleat(y-1.375-.029*cos(2*a-.82*s),.011)*bell(1.53*sin(.5*(a-1.52)))
        yoke=bell((y-1.383)/.045)*bell(1.46*sin(.5*(a-2.07)))
        delta+=yoke*(.0079*pleat(y-1.384+.024*cos(a-.58*s)+.0031*sin(3*a),.012)
                     +.0041*pleat(y-1.411+.019*cos(a+.29*s),.0076))
        delta*=min(1.,(y-.89)*36,(1.453-y)*26)*(.95-.073*elbow)
        d*=1-.094*bell((y-1.30)/.146)-.065*bell((y-1.011)/.106)
        w*=1-.057*bell((y-1.035)/.125)
        return V((s*(x+sa*(w+delta+lift)),y,z-ca*(d+delta+lift)))
    rows=[loop(arm,.891+.561*j/134,68) for j in range(135)]
    panel(CLOTH,rows,True,s<0)
    # A fitted elbow patch, the inside seam and the eased armhole.
    elbow=[]
    for j in range(29):
        u=j/28
        elbow.append([arm(1.994+2.09*k/21,1.034+.155*u+.013*cos(k*pi/10.5),.0027)for k in range(22)])
    panel((40,'865239'),elbow)
    for line in (elbow[0],elbow[-1],[r[0]for r in elbow],[r[-1]for r in elbow]):
        mark(BIND,line,.00143,(0,0,.0015))
    for a in (1.43,4.63):
        path=[arm(a-.39*sin(t*pi/78),.919+.482*t/78,.0003)for t in range(79)]
        mark(BIND,path,.00173,(s*.0019*sin(a),0,.0006))
    for d in (0,.0043):
        seam=[arm(.15+(pi-.18)*i/50,1.341+.055*sin(pi*i/50)+d,.0017)for i in range(51)]
        mark(WORN if d else BIND,seam,.0015,(s*.0014,0,0))
    cuff=[]
    for k in range(9):
        cuff.append([arm(a*tau/56,.892+.032*k/8+.004*cos(a*tau/56),.0043)for a in range(56)])
    panel((40,'84543c'),cuff,True)
    for line in (cuff[0],cuff[1],cuff[7]):
        mark(BIND,closed(line),.00165,(0,.0016,.0008))
    p=cuff[4][13]
    tube(TRIM,p,p+V((s*.0029,0,0)),.0051,12)


def straps():
    from mathutils.bvhtree import BVHTree
    verts=[];faces=[]
    for (name,mat),(vs,fs,_) in groups.items():
        if name!='CYB_body' or mat[0]!=40:continue
        offset=len(verts)
        verts.extend(V((x,z,-y))for x,y,z in vs)
        faces.extend(tuple(i+offset for i in f)for f in fs)
    tree=BVHTree.FromPolygons(verts,faces)
    # Each flat strap has a thickened edge, a central strip of worn grain,
    # bar-tacked keepers and two adjusters. Tension bridges shallow buckles.
    for s in (-1,1):
        front=[];rear=[]
        n=9
        for j in range(75):
            u=j/74
            y=1.055+.37*u
            center=s*(.114+.026*u-.009*sin(tau*u))
            a=[];b=[]
            for k in range(n):
                x=center+.0251*(k/8-.5)
                outward=.0044+.00093*sin(pi*k/8)
                for side,r in [(-1,a),(1,b)]:
                    hit=tree.ray_cast((x,y,side*.45),(0,0,-side),.441)[0]
                    if hit is None:
                        hit=bodice(math.asin(x/.152) if side<0 else pi-math.asin(x/.152),max(y,1.079))
                        if y<1.079:hit.z=.011+side*.117*sqrt(max(.01,1-(x/.154)**2))
                    r.append(V((x,y,hit.z+side*outward)))
            front.append(a);rear.append(b)
        for rows,d in [ (front,-1),(rear,1) ]:
            for _ in range(16):
                for j in range(1,len(rows)-1):
                    for i,p in enumerate(rows[j]):
                        dz=(rows[j-1][i].z+rows[j+1][i].z)*.5-p.z
                        p.z+=d*.75*max(0,d*dz)
        bridge=[]
        for k in range(1,31):
            t=k/31
            h=.023*sin(pi*t)**.62
            row=[]
            for p,q in zip(front[-1],rear[-1]):
                v=p.lerp(q,t)+V((0,h,0))
                hit=tree.ray_cast((v.x,1.575,v.z),(0,-1,0),.16)[0]
                if hit:v.y=max(v.y-.0079,min(1.457,hit.y+.0047))
                row.append(v)
            bridge.append(row)
        whole=front+bridge+rear[::-1]
        # Lay the strap over both shoulders as one piece. Smooth the two
        # changes of sampling direction without chasing the fabric grain.
        for _ in range(5):
            moved=[]
            for j in range(len(front)-7,len(front)+len(bridge)+7):
                for i,p in enumerate(whole[j]):
                    along=(whole[j-1][i]+whole[j+1][i])*.5
                    across=whole[j][0].lerp(whole[j][-1],i/8)
                    moved.append((p,p.lerp(along,.53).lerp(across,.21)))
            for point,value in moved:
                point[:]=value
        panel(HIDE,whole)
        for col in (0,8):
            mark(CORD,[r[col]for r in whole],.00146)
        for col in (1,7):
            stitches([row[col]for row in bridge],.005,(0,.00121,0),.0005,EDGE)
        for side,rows in [(-1,front),(1,rear)]:
            out=V((0,0,.00126*side))
            for col in (1,7):
                stitches([r[col]for r in rows],.0059,out,.00047,EDGE)
            for i in ((20,58) if side<0 else (22,71)):
                adjuster(rows,i,side)


def roll():
    """A soft tarpaulin roll. The webbing pinches each layer against the belt."""
    def edge(s,a):
        return s*(.173+.0031*cos(3*a+s)+.0017*sin(8*a-2*s)+.0011*sin(15*a+s))

    def wrap(x,a,lift=0):
        u=abs(x)
        cuff=bell((u-.112)/.018)
        fold=.0035*cos(3*a+23*x)+.0029*sin(6*a-13*x)+.0014*cos(11*a+9*x)
        fold+=.0041*pleat(u-.148+.009*sin(5*a+4*x),.009)
        fold+=.0037*pleat(sin(a-1.44+.33*sin(14*x)),.17)*(.5+.5*sin(a))
        r=lift+(.98-.79*cuff)*fold-.008*cuff-.0027*bell((u-.111)/.037)
        y=1.049-.0048*cos(21*x)-.021*x
        z=.161+.0032*sin(23*x)
        return V((x,y-(.058+r)*cos(a)+.0047*sin(a),z+(.062+r)*sin(a)))

    def lip(x):
        return 1.89+.21*sin(14*x)+.072*cos(43*x)-.034*sin(102*x)

    def turn(t):
        row=[]
        for j in range(85):
            v=j/84
            a=lip(.173*t)+tau*v
            x=.173*t+t**5*(abs(edge(1 if t>=0 else -1,a))-.173)
            row.append(wrap(x,a,.0073*(v-.75)+.0023*bell((v-.98)/.013)))
        return row

    rows=[turn(k/52)for k in range(-52,53)]
    panel((17,'483e36'),rows)
    tail=[r[-1]for r in rows]
    panel(HIDE,[tail,[p+V((0,-.0017,-.0053))for p in tail]])
    mark(EDGE,tail,.00137)
    stitches([r[-3]for r in rows],.0053,(0,.0008,.0013),.00053,EDGE)
    for s in (-1,1):
        rim=rows[0 if s<0 else -1]
        center=V((s*.172,1.045-.004*s,.16))
        # Shadow between folded plies. Leave portions of this backing exposed
        # where the canvas is tucked under itself, especially near the core.
        recess=V((s*.016,0,0))
        lining=[p-recess for p in rim]
        panel(CORD,[rim,lining],flip=s<0)
        geom((17,'2c2623'),[center-recess]+lining,
             [(0,i+2,i+1)if s>0 else(0,i+1,i+2)for i in range(len(rim)-1)])
        plies=[]
        for j in range(346):
            t=j/345
            a=lip(s*.173)+tau*(t-1)*3.61
            x=edge(s,a)
            p=wrap(x,a)
            fold=.0025*sin(3*a+11*t+s)+.0014*cos(8*a+s)
            step=.062+.922*t+.036*sin(2*a-9*t+s)*(1.-t)
            # Broad, almost flat doubled fabric with a bevel on the outer
            # edge of the fold. Avoid a stack of round concentric cords.
            row=[]
            for width,bulge in [(-.238,-.006),(-.188,.0008),(-.064,.0022),
                                (-.032,.0034),(-.012,.0035),(0.,-.0029)]:
                q=center.lerp(p,max(.015,step+width*min(1.,t*4.)))
                q.x+=s*((.0026+fold)*(.58+.42*t)+bulge)
                q.y+=.0031*(1-t)*sin(a*2+s)
                q.z-=.0042*(1-t)*sin(a-s)
                row.append(q)
            plies.append(row)
        panel(TWILL,plies,flip=s<0)
        mark((17,'635347'),[r[4]for r in plies],.00126)
        mark(CORD,rim,.00162)
        stitches(rim,.0057,(s*.0011,0,0),.00046,EDGE)
        strap=[]
        for j in range(81):
            angle=tau*j/80
            strap.append([wrap(s*.112+.00285*(k-4)+.0015*sin(angle+s),angle,
                               .0053+.0012*sin(pi*k/8))for k in range(9)])
        panel(WEB,strap,flip=True)
        for k in (0,8):
            path=[row[k]for row in strap]
            mark(CORD,path,.00151)
            stitches([row[1 if k==0 else 7]for row in strap[8:33]],.0059,(0,0,.00139),.00046,EDGE)
        adjuster(strap,19+s,1)


def belt():
    def band(a,y):
        return V((.154*sin(a),y,.011-.117*cos(a)))
    rows=[loop(band,1.035+.049*i/7)for i in range(8)]
    panel(WEB,rows,True)
    for ln in (rows[0],rows[1],rows[6],rows[7]):
        mark(CORD,closed(ln),.00173)
    for i in (-.6,.6,1.33,-1.33,2.46,-2.46):
        a=[[band(i+dx*.034,1.031+.06*j/6)+V((.0042*sin(i),0,-.0042*cos(i)))for dx in range(-2,3)]for j in range(7)]
        panel(TWILL,a)
        mark(EDGE,a[0],.00187)
        mark(EDGE,a[-1],.00187)
    center=V((.019,1.06,-.112))
    for s in (-1,1):
        p=center+V((s*.031,0,0))
        tube(TRIM,p+V((0,-.02,0)),p+V((0,.02,0)),.0034,12)
        p=center+V((0,s*.02,0))
        tube(TRIM,p+V((-.031,0,0)),p+V((.031,0,0)),.0033,12)
        for end in (-.031,.031):
            ellipsoid(TRIM,p+V((end,0,0)),(.00345,.00345,.00345),10,7)
    for x,mat in ((.008,HIDE),(-.044,WEB),(.063,TRIM)):
        box(mat,(x,1.06,-.115),(.013,.041,.006))
    beam(TRIM,center+V((-.033,0,-.005)),center+V((-.005,.001,-.004)),.0037)
