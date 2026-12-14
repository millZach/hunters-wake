"""Tangled holdfasts, colonies on the pier faces and drowned moorings."""
from geometry import *
from maintenance import IRON, OIL, BRACKET

UP=V((0,1,0))
CORD=(52,'957646')
FLOAT=(53,'fbb420')


def shell(p,normal,r,draw):
    """Fluted mantle wall, broken calcite rim and a recessed dark aperture."""
    axis=V(normal)
    u=axis.orthogonal().normalized()
    v=axis.cross(u).normalized()
    rows=[[],[],[]]
    angle=draw[0]*tau
    h=r*(.46+.84*draw[1])
    tip=p+axis*h+u*r*(draw[2]-.5)*.5
    n=10 if r>.031 else 7
    for i in range(n):
        a=(i+draw[4+i%7]*.291)*tau/n+angle
        ray=cos(a)*u+sin(a)*v
        l=r*(.76+.36*draw[3+i%7])
        rim=tip+axis*(.48*(draw[10+i%7]-.5)*r)
        rows[0].append(p+ray*l*1.17-axis*r*.22)
        rows[1].append(rim+ray*l*(.46+.22*draw[8+i%9]))
        rows[2].append(rim+(ray+.27*u)*l*(.146+.21*draw[i])-
                       axis*(.13+.12*draw[7+i])*r)
    mat=(50,('9b8971','938974','79755f','bca480')[int(draw[17]*4)])
    lateral=[(k,(k+1)%n,n+(k+1)%n,k+n) for k in range(n)]
    geom(mat,rows[0]+rows[1],lateral,True)
    geom((50,'d7cdaf'),rows[1]+rows[2],lateral,True)
    geom((50,'2c2a1f'),rows[2]+[tip-axis*.49*r],[(i,(i+1)%n,n) for i in range(n)])


def colony(x,z,s,width,rand):
    # A few old colonies have reached the top of the footings. The younger
    # shells crowd together below, especially near the corners of the plinth.
    r=rand.uniform
    normal=V((0,0,s))
    for k in range(45):
        u=r(-1.,1.)
        if k%3==1:
            u=(1 if u>0 else -1)*r(.73,1.)
        offset=u*(width*.5-.041)
        face=V((x+offset,r(.049,.73),z))
        tangent=V((1,0,0))
        outward=normal
        if k%6==0:
            outward=V((1 if u>0 else -1,0,0))
            tangent=-normal
            face=V((x+outward.x*width*.5,face.y,z))+tangent*r(.041,.46)
        size=r(.018,.047)
        # One set of eighteen site samples per primary shell, keeping the
        # surrounding headland and forest seed sequence stable.
        shell(face,outward,size,[rng.random() for _ in range(18)])
        for j in range(rand.randint(2,5)):
            a=r(-pi,pi)
            q=face+(tangent*cos(a)+UP*sin(a))*size*r(.58,1.67)
            if abs((q-V((x,q.y,z))).dot(tangent))>width*.5-.012 or not .01<q.y<.757:
                continue
            shell(q,outward,size*r(.31,.752),[rand.random() for _ in range(18)])
    # Weed hangs from the damp seam where the plinth meets the column.
    for j in range(11):
        cx=x+r(-.439,.439)*width
        y=r(.67,.772)
        length=r(.094,.59)
        w=r(.011,.047)
        sway=r(.01,.033)
        verts=[];faces=[]
        for i in range(9):
            t=i/8
            angle=j*1.793+7*t
            a=cx+sway*sin(angle)*t+.012*cos(2.71*angle)
            d=.006+.051*abs(sin(angle*1.7))*t
            b=w*(1.-t*.81)*(.75+.23*cos(2.7*angle))
            for k in (-1,0,1):
                verts.append((a+k*b,y-length*t,z+s*(d+.008*(1-abs(k))+.008*k*sin(3.61*angle))))
            if i:
                k=len(verts)-6
                faces.extend(((k,k+1,k+4,k+3),(k+1,k+2,k+5,k+4)))
        geom((51,rand.choice(['474925','62511e','474625','2b3013'])),verts,faces,True)


def kelp(p,rand,amount=1.):
    """A ruffled blade with a raised centre vein and a twisting thin edge."""
    r=rand.uniform
    a=r(-pi,pi)
    d=V((cos(a),0,sin(a)))
    side=V((-sin(a),0,cos(a)))
    length=r(.27,.89)*amount
    width=r(.022,.071)*amount
    phase=r(0,tau)
    fold=r(6.2,11.4)
    high=r(.022,.109)*amount
    verts=[];faces=[]
    for j in range(15):
        t=j/14
        f=phase+fold*t
        turn=.42*sin(f)+.21*sin(2.31*f)
        radius=width*(sin(.159+t*2.94)**.77)*(.924+.071*sin(2.5*f))
        rise=(.44+.42*sin(f*1.46))*sin(.074+t*2.926)*high
        center=p+d*(length*t)+side*(.09*sin(f)*t)+UP*rise
        for k in (-1.,-.23,.23,1.):
            offset=sin(k*1.87+f*3.52)*.172*radius*abs(k)
            lift=k*radius*sin(turn)+offset+.012*(1.-abs(k))+.007
            q=center+side*(k*radius*cos(turn))+UP*lift
            q.y=max(.004,q.y)
            verts.append(q)
        if j:
            for k in range(3):
                v=(j-1)*4+k
                faces.append((v,v+1,v+5,v+4))
    geom((51,rand.choice(['6b4815','976323','674317','635022','594210','584418'])),verts,faces,True)
    if phase<2.8:
        a=verts[1].lerp(verts[2],.5)
        b=verts[9].lerp(verts[10],.5)
        strand((51,'8b6427'),[a,b],.005,5)
        ellipsoid((51,'91672a'),b+UP*.011,(.016,.022,.017),7,4)


def rope(path,width):
    """Three helically laid yarns. Samples are spaced along the curve."""
    up=UP
    lines=[[],[],[]]
    distance=0.
    for j,(a,b) in enumerate(zip(path,path[1:])):
        tangent=(b-a).normalized()
        if abs(tangent.dot(up))>.98:up=tangent.orthogonal().normalized()
        up=(up-tangent.dot(up)*tangent).normalized()
        normal=tangent.cross(up)
        count=max(1,round((b-a).length/(width*.82)))
        for k in range(0 if j==0 else 1,count+1):
            p=a.lerp(b,k/count)
            phase=(distance+(p-a).length)*.493/width
            for i,line in enumerate(lines):
                v=phase+tau*i/3
                line.append(p+(up*cos(v)+normal*sin(v))*width*.46)
        distance+=(b-a).length
    for j,line in enumerate(lines):
        strand((52,('725739','81643d','936f43')[j]),line,width*.595,5)


def float_and_pennant(p,s,rand):
    # Rotated meridians, two raised rubber seams and a forged lifting eye.
    axis=V((-.47,.73,-s*.42)).normalized()
    u=axis.cross(UP).normalized()
    v=axis.cross(u)
    def at(h,a,r):
        return p+axis*h+r*(u*cos(a)+v*sin(a))
    heights=[(-.284,.037),(-.268,.106),(-.21,.192),(-.142,.24),(-.03,.274),
             (.084,.259),(.162,.22),(.222,.156),(.26,.076),(.294,.067)]
    n=27
    verts=[];faces=[]
    for i,(height,r) in enumerate(heights):
        for k in range(n):
            verts.append(at(height,tau*k/n,r))
            if i:
                a=(i-1)*n+k;b=(i-1)*n+(k+1)%n
                faces.append((a,b,b+n,a+n))
    geom(FLOAT,verts,faces,True)
    for j in (2,4,6):
        h,r=heights[j]
        strand((53,'e69912') if j!=4 else (53,'816535'),
               [at(h,k*tau/n,r+.001) for k in range(n+1)],.008,5)
    for k in range(7):
        path=[at(h,tau*k/7,r) for h,r in heights]
        strand((53,'f8b525'),path,.0054,5)
    tube(IRON,p+axis*.282,p+axis*.31,.068,15,.053)
    eye=p+axis*.37
    strand(BRACKET,[eye+.062*(u*cos(tau*k/19)+axis*sin(tau*k/19)) for k in range(20)],.021,9)
    for j in range(43):
        angle=rand.uniform(-pi,pi)
        h=rand.uniform(-.186,.201)
        k=next(i for i,(y,r) in enumerate(heights) if y>h)
        low,r1=heights[k-1]
        high,r2=heights[k]
        q=at(h,angle,r1+(r2-r1)*(h-low)/(high-low)-.002)
        if q.y<p.y+.021:
            shell(q,(q-p).normalized(),rand.uniform(.009,.03),[rand.random() for _ in range(18)])
    return eye


def mooring(x,z,s,rand):
    box((49,'50463a'),(x,.051,z),(1.36,.102,.98))
    tube((48,'9d4932'),(x,.072,z),(x,.505,z),.222,21,.173)
    tube(IRON,(x,.47,z),(x,.586,z),.327,24)
    tube(BRACKET,(x,.585,z),(x,.603,z),.322,24,.287)
    for a in (-1,1):
        for k in (-1,1):
            p=V((x+.579*a,.101,z+.397*k))
            tube(OIL,p,p+UP*.018,.052,12)
            tube(BRACKET,p+UP*.018,p+UP*.054,.035,6,smooth=False)
    coil=[]
    for i in range(91):
        t=i/90
        a=4.56*t*tau
        coil.append(V((x+cos(a)*(.252-.041*t),.132+.318*t+.009*cos(a),z+sin(a)*(.242-.04*t))))
    strand(CORD,coil,.036,8)
    eye=float_and_pennant(V((x+.12,.288,z-s*1.78)),s,rand)
    rope([eye+V((0,.026,0)),eye,eye+V((-.048,-.043,.096*s)),V((x-.156,.221,z-s*1.34)),
          V((x-.246,.119,z-s*.681)),V((x-.218,.141,z-s*.401)),V((x-.209,.385,z))],.032)


def stranded_marker(x,z,s,rand):
    p=V((x-.241,.286,z+s*.257))
    eye=float_and_pennant(p,s,rand)
    line=[eye+UP*.034,eye+V((.025,-.014,.044*s)),
          eye+V((.023,-.058,.049*s)),V((x-.551,.266,z+.224*s)),
          V((x-.581,.084,z+.29*s)),V((x-.557,.028,z+.405*s))]
    for i in range(28):
        a=.024+1.874*tau*i/27
        line.append(V((x-.343-.208*cos(a),.036+.022*i/27,z+s*(.53-.143*sin(a)))))
    line.extend([V((x-.474,.063,z+.771*s)),V((x-.554,.029,z+.823*s))])
    rope(line,.024)


def waterline():
    """Portable dressing, outside all gameplay and collision groups."""
    rand=Random(16767)
    r=rand.uniform
    set_group('INTERTIDAL')
    for s in (-1,1):
        z=-2+s*21.05
        x=-6.36 if s==1 else 7.27
        mooring(x,z,s,rand)
        for i in range(21):
            kelp(V((x+r(-.81,.46),.006,z-s*r(.36,2.39))),rand)
        for x,w in ((-10.61,1.),(-5.19,.8),(-.185,.95),(4.215,1.55),(10.55,1.),(14.56,1.1)):
            front=-2+s*4.11
            colony(x,front,s,w,rand)
            if x in (-5.19,10.55):
                stranded_marker(x,front,s,rand)
            for k in range(11):
                kelp(V((x+r(-.5,.5),.006,front+s*r(.035,.274))),rand,r(.71,1.14))
        for k in range(27):
            kelp(V((rand.choice([r(-.24,.3),r(3.19,3.86)]),.006,-2+s*r(11.98,12.59))),rand)
    for i in range(61):
        kelp(V((r(-14.81,-14.08),.007,r(-22,19))),rand)
    for z in (-18,-11,-4,3,12):
        tube(RUBBER,(-15.024,-1.4,z),(-15.024,.17,z),.271,17)
        for j in range(4):
            tube(TREAD,(-15.024,-1+j*.28,z),(-15.024,-.95+j*.28,z),.294,17)
