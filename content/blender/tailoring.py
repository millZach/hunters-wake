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
    # Broad panels stay taut at the ribs. Compress the lower folds
    # in a fan from the fastener, then ease the gathering into the belt.
    fold=.0012*sin(9*a+14*y)+.00093*sin(17*a+7*y)
    fold+=.00156*sin(6*a-22*y)*bell((y-1.18)*7.)
    for h,k,r,u,wide in [(1.109,-.12,.009,.0057,.188),(1.137,.69,.012,.0064,.115),
                         (1.193,-.37,.015,.0042,.144),(1.248,-.46,.011,.0064,.145),
                         (1.314,-.118,.021,.0037,.16),(1.365,.34,.013,.0024,.073)]:
        line=y-h-x*k-.006*sin(a*2.9+h*36)
        fold+=u*pleat(line,r)*bell((x+.042)/wide)*front
    fold+=.0096*pleat(y-1.136+abs(x)*.28+.009*cos(4*a),.013)*(.5+.5*back)
    fold+=.0063*pleat(y-1.214+.006*sin(8*a)+x*.31,.015)*back
    fold+=.0062*pleat(y-1.333+.055*abs(sx)+.026*sin(6*a),.019)*sx*sx
    fold+=.0027*sin(13*a-6*y)*bell((y-1.381)*11)
    fold+=.00112*cos(19*a+38*y)*sin(14*a-31*y)
    fold+=.0027*pleat(y-1.253+x*.59+.015*sin(6*a),.0074)*front
    fold+=.00087*sin(11*a-43*y)*sin(9*a+62*y)
    fold+=lift
    # Flat-cut back and small gather under each arm.
    zz=z-(d+fold)*cz-.013*front*bell((y-1.319)/.048)*bell((abs(sx)-.50)/.38)
    yy=y+bell((y-1.081)/.022)*(.016*sx+.007*sin(5*a))
    # The upper seam drops below the clavicle at the open neck.
    yy-=.061*front**4*max(0.,(y-1.404)/.08)**1.154
    return V((sx*(w+fold),yy,zz))


def storm_flap():
    # The outer front runs from the lower stud, around the right
    # armhole and back to the neck. Turn only the free edge outwards.
    def edge(t):
        if t<.656:
            return .014-1.49*t+.034*sin(pi*t/.656)
        u=(t-.656)/.344
        return -.964+.136*u+1.263*u**1.14
    rows=[]
    for i in range(95):
        t=i/94
        a=edge(t)
        row=[]
        for j in range(63):
            k=j/62
            theta=a+(1.305-a)*k
            hem=-.015*(1-k)**3*bell(t*16)
            y=1.091+.363*t+hem
            depth=.0097*(1-k)**1.35+.00086+.0016*bell(k/.053)
            depth+=.0011*sin(61*t+3*k)*bell(k/.25)
            depth+=.0009*sin(163*t+17*k)*bell(k/.117)
            # The diagonal edge hangs free across the waist. The
            # attached side vanishes into the side seam under the arm.
            depth+=.0031*bell((t-.345)/.22)*sin(3*pi*k)*bell(k/.58)
            row.append(bodice(theta,y,depth))
        rows.append(row)
    panel((40,'995d42'),rows)
    lip=[r[0]for r in rows]
    inner=[p+V((-.055*p.x,0,.0066))for p in lip]
    panel(LINING,[lip,inner])
    panel(BIND,[rows[0],[p+V((0,.0006,.0061)) for p in rows[0]]])
    mark(BIND,lip,.00138)
    for i in (1,2):
        stitches([r[i]for r in rows],.0047,(0,0,-.00117),.0004)
    mark(BIND,rows[0],.00173)
    mark(WORN,rows[1],.00079,(0,0,-.00101))
    for i in (3,74):
        j=3
        p=rows[i][j]
        normal=(rows[i+1][j]-rows[i-1][j]).cross(rows[i][j+1]-rows[i][j-1]).normalized()
        for mat,l,h,r in [((17,'4d3427'),0,.0016,.0056),((6,'77583e'),.0016,.0034,.0043),
                          (TRIM,.0034,.0041,.0034),((6,'40352d'),.0041,.0042,.00138)]:
            tube(mat,p+normal*l,p+normal*h,r,16)


def collar(shell):
    # A separate stand with an open throat and two turned-back edges.
    # Back is longer than the front so the neck and implant remain exposed.
    n=109
    # The join is a curve on the assembled coat. A radial cast in each
    # sagittal slice follows the storm flap, the yoke and the two shoulders.
    # Sweep the centre toward the inside of the neck at the front overlap.
    def root(t):
        a=-.127+(tau+.626)*t
        x=sin(a);z=-cos(a)
        axis=V((0,.013+.046*x**6+.028*max(0,z),z*.14)).normalized()
        origin=V((x*.129,1.367+.006*x,-.012))
        hit=shell.ray_cast(origin+axis*.24,-axis,.24)[0]
        if hit is None:
            raise ValueError(f"Unseated collar at {t}")
        return hit,axis
    seam=[root(i/(n-1))for i in range(n)]
    def site(t,u,inside=0):
        # The windward leaf crosses the other side of the stand, with a
        # shallow diagonal opening for the chin. Separate the overlap in
        # depth so the lip never runs coplanar with the lining.
        a=-.313+.57*u**1.57
        a=a+(tau-2*a)*t+.186-.132*u
        x=sin(a);z=-cos(a)
        front,back=max(0,-z),max(0,z)
        # Drop the back between the shoulder blades so all three neck
        # plates can move above a curved central notch in the collar.
        top=1.562+.0024*x-.047*front**1.64+.0085*sin(3*a-.61)
        top-=.062*back**8-.0042*abs(x)
        top+=.023*bell(t/.155)-.024*bell((t-1)/.106)
        low=1.411-.008*front+.006*sin(4*a)
        y=low+(top-low)*u
        width=.123-.022*u+.023*u**3+.004*cos(2*a+.5)
        width+=.0075*bell((u-.745)/.173)*back
        depth=.119-.017*u+.017*u**3+(.013+.025*u**2)*front+.011*bell(t/.13)
        # One seam folds away from the jaw. Pull the back corners out
        # into small dog-ears rather than stacking horizontal rings.
        slack=.49+.51*(1.-front)
        roll=.0123*pleat(u-.346+.162*sin(2*a+u)+.038*cos(5*a),.152)
        roll+=.0079*pleat(u-.798-.176*cos(2*a+u+.241),.11)*abs(x)
        roll+=.0023*sin(7*a-4*u)+.0019*sin(13*a+u)
        roll+=.0068*pleat(u-.643+.211*cos(2*a-1.42),.078)*bell((t-.28)/.134)
        roll*=slack
        roll+=.0073*pleat(u-.54-.24*sin(3*a+1.74*u),.089)*abs(x)
        roll+=.0058*pleat(u-.297-.09*cos(5*a+2.84*u),.089)*back
        roll+=.0047*pleat(u-.794-.142*cos(4*a+2.12*u),.109)*(.5+.5*cos(a-2.33))
        roll+=.0021*pleat(u-.677-.096*sin(9*a+.41*u),.042)*abs(x)
        roll+=.00134*sin(17.*a+8.*u)*sin(2.*a+6.4*u)*abs(x)
        lip=.0021*bell((u-.97)/.048)
        tip=V((x*(width+roll+lip-inside),y,-.026+z*(depth+roll+lip-inside)))
        hit,axis=seam[round(t*(n-1))]
        stem=hit+axis*(.0034-inside)
        fade=min(1.,u/.652)
        fade=fade*fade*(3.-2.*fade)
        tip.x=stem.x+(tip.x-stem.x)*fade
        tip.z=stem.z+(tip.z-stem.z)*fade
        tip.y=stem.y+(top-stem.y)*u
        return tip
    outer=[[site(i/(n-1),j/31)for i in range(n)] for j in range(32)]
    # Match each lining ring to the outside. Long chords would cross
    # through the depressed folds near the back of the stand.
    roll=[(1.009,.003)]+[(j/31,.0077)for j in range(31,-1,-1)]
    inner=[[site(i/(n-1),u,d)for i in range(n)]for u,d in roll]
    panel(CLOTH,outer+inner[:2])
    panel(LINING,inner[1:])
    panel(BIND,[inner[-1],outer[0]])
    mark(BIND,outer[0],.00165)
    stitches(outer[2],.006,(0,.00135,0),.00048)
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
    (.966,.281,-.027,.049,.052),(1.041,.275,.008,.057,.061),
    (1.086,.27,.018,.061,.064),(1.123,.262,.022,.059,.059),
    (1.17,.251,.017,.058,.062),(1.258,.229,-.002,.061,.067),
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
        delta=.00122*sin(7*a+31*y+s)+.00084*sin(13*a-24*y)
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
            delta+=depth*(.071+.74*weight)*(.85*pleat(line,width*.884)
                +.136*pleat(line+.016+.005*sin(4*u),width*.52))
        delta+=bell((y-1.19)/.104)*(.009*pleat(.056*cos(a+.35)+y-1.182,.019)
            +.0056*pleat(y-1.161+.077*sin(a-1.29),.014))*(.5+.5*sin(a))
        delta+=.005*pleat(sin(a+.4*s)+.52*(y-1.06),.16)*bell((y-1.007)/.081)
        # Fine pulls at the inset seam and long compression folds at the cuff.
        delta+=.0028*bell((y-1.051)/.107)*sin(6*a-13*y+s)*cos(4*a+21*y)
        delta+=.0024*bell((y-1.34)/.084)*pleat(y-1.334-.039*cos(3*a+s),.007)
        delta+=elbow*(.0031*cos(5*a+y*21)+.00183*sin(8*a-y*19))
        delta+=bell((y-1.332)*11.)*.0067*pleat((a-1.71)+3.89*(y-1.316),.162)
        delta+=bell((y-1.351)*13.)*.0026*cos(a*9+21*y)
        # Rain cloth draws taut across the outside of the elbow and stacks
        # in alternating diagonal folds along the inside of the arm.
        pull=sin(a+.28*s)
        delta+=bell((y-1.127)/.105)*(
            .0093*pleat(y-1.128+.038*cos(a-.94*s)+.0036*sin(a*3),.0096)
            -.0057*pleat(y-1.084-.069*pull,.0084))*(.6+.37*ca)
        delta+=.0054*pleat(y-1.268+.052*sin(a+.73*s),.013)*bell((y-1.24)/.071)
        delta+=.0048*pleat(y-1.375-.029*cos(2*a-.82*s),.011)*bell(1.53*sin(.5*(a-1.52)))
        yoke=bell((y-1.383)/.045)*bell(1.46*sin(.5*(a-2.07)))
        delta+=yoke*(.0079*pleat(y-1.384+.024*cos(a-.58*s)+.0031*sin(3*a),.012)
                     +.0041*pleat(y-1.411+.019*cos(a+.29*s),.0076))
        # Two compressed ridges meet along the inside seam of the
        # elbow and fan open over the outside, beneath the patch.
        cinch=.57+.43*cos(a-.48)
        delta+=cinch*(.0107*pleat(y-1.117+.038*sin(a+.41*s),.012)
                     +.0074*pleat(y-1.083-.042*sin(a-.127*s),.0093))
        delta+=.0091*pleat(y-1.03+.033*cos(a-.53*s),.0137)*(.57+.43*sin(a))
        # Long diagonal pulls into the armhole gather at the seam and
        # open towards the rear of the shoulder.
        crown=bell((y-1.392)/.073)
        delta+=crown*(.0094*pleat(y-1.405+.032*cos(2*a+.7*s),.011)
                      +.0048*pleat(y-1.363-.042*cos(a+1.4*s),.008)
                      +.0036*pleat(y-1.376+.031*sin(2*a+.46)+.007*cos(6*a),.009))
        delta+=crown*(.0011*sin(17*a+45*y)+.00093*cos(23*a+88*y))
        delta*=min(1.,(y-.89)*36,(1.453-y)*26)*(.92+.063*elbow)
        y+=.0092*crown*max(0.,sa)*(.57+.43*cos(2*a-2.42))
        d*=1-.094*bell((y-1.30)/.146)-.065*bell((y-1.011)/.106)
        w*=1-.057*bell((y-1.035)/.125)
        return V((s*(x+sa*(w+delta+lift)),y,z-ca*(d+delta+lift)))
    rows=[loop(arm,.891+.561*j/168,72) for j in range(169)]
    panel(CLOTH,rows,True,s<0)
    # A fitted elbow patch, the inside seam and the eased armhole.
    elbow=[]
    for j in range(29):
        u=j/28
        elbow.append([arm(1.994+2.09*k/21,1.034+.155*u+.013*cos(k*pi/10.5),.0027)for k in range(22)])
    panel((40,'865239'),elbow,flip=s<0)
    for line in (elbow[0],elbow[-1],[r[0]for r in elbow],[r[-1]for r in elbow]):
        mark(BIND,line,.00143,(0,0,.0015))
    for a in (1.43,4.63):
        path=[arm(a-.39*sin(t*pi/78),.919+.482*t/78,.0003)for t in range(79)]
        mark(BIND,path,.00173,(s*.0019*sin(a),0,.0006))
    for d in (0,.0043):
        seam=[arm(.15+(pi-.18)*i/50,1.354+.033*sin(pi*i/50)+d,.0017)for i in range(51)]
        mark(WORN if d else BIND,seam,.0011,(s*.0014,0,0))
    cuff=[]
    for k in range(9):
        cuff.append([arm(a*tau/56,.892+.032*k/8+.004*cos(a*tau/56),.0043)for a in range(56)])
    panel((40,'84543c'),cuff,True,s<0)
    for line in (cuff[0],cuff[1],cuff[7]):
        mark(BIND,closed(line),.00165,(0,.0016,.0008))
    p=cuff[4][13]
    tube(TRIM,p,p+V((s*.0029,0,0)),.0051,12)


def coat_shell():
    from mathutils.bvhtree import BVHTree
    verts=[];faces=[]
    for (name,mat),(vs,fs,_) in groups.items():
        if name!='CYB_body' or mat[0]!=40:continue
        offset=len(verts)
        verts.extend(V((x,z,-y))for x,y,z in vs)
        faces.extend(tuple(i+offset for i in f)for f in fs)
    return BVHTree.FromPolygons(verts,faces)


def straps(tree):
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
        # The upper storm vent stands proud of the shoulder. Project the
        # two bends out past its top edge after smoothing, then draw the
        # webbing taut across those supports. Re-use the same corrected
        # rows for the stitches and slide hardware.
        seats=whole[55:-55]
        supports=[]
        for row in seats:
            profile=[]
            for p in row:
                centre=V((p.x,1.3,-.012))
                direction=(p-centre).normalized()
                hit=tree.ray_cast(centre+direction*.32,-direction,.32)[0]
                radial=(p-centre).length
                minimum=(hit-centre).length+.0049 if hit else radial
                profile.append([centre,direction,max(radial,minimum)])
            supports.append(profile)
        for _ in range(22):
            for j in range(1,len(supports)-1):
                for i,k in enumerate(supports[j]):
                    span=(supports[j-1][i][2]+supports[j+1][i][2])*.5
                    k[2]+=max(0.,span-k[2])*.71
        for row,profile in zip(seats,supports):
            for p,(centre,direction,r) in zip(row,profile):
                p[:]=centre+direction*r
        panel(HIDE,whole)
        for col in (0,8):
            mark(CORD,[r[col]for r in whole],.00146)
        for col in (1,7):
            stitches([row[col]for row in bridge],.005,(0,.00121,0),.0005,EDGE)
        for side,rows in [(-1,front),(1,rear)]:
            out=V((0,0,.00126*side))
            for col in (1,7):
                stitches([r[col]for r in rows],.0059,out,.00047,EDGE)
            for i in ((15,55) if side<0 else (17,68)):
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
