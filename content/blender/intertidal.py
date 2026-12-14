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
    h=r*(.389+.684*draw[1])
    tip=p+axis*h+u*r*(draw[2]-.5)*.5
    n=12 if r>.033 else 9 if r>.019 else 7
    for i in range(n):
        a=(i+draw[4+i%7]*.291)*tau/n+angle
        ray=cos(a)*u+sin(a)*v
        l=r*(.861+.251*draw[3+i%7])*(1.-(i%2)*.134)
        rim=tip+axis*(.48*(draw[10+i%7]-.5)*r)
        rows[0].append(p+ray*l*1.17-axis*r*.22)
        rows[1].append(rim+ray*l*(.46+.22*draw[8+i%9]))
        rows[2].append(rim+(ray+.27*u)*l*(.146+.21*draw[i])-
                       axis*(.13+.12*draw[7+i%11])*r)
    mat=(50,('9b8971','938974','79755f','bca480')[int(draw[17]*4)])
    lateral=[(k,(k+1)%n,n+(k+1)%n,k+n) for k in range(n)]
    geom(mat,rows[0]+rows[1],lateral,r<.017)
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
        size=r(.013,.039)
        # One set of eighteen site samples per primary shell, keeping the
        # surrounding headland and forest seed sequence stable.
        shell(face,outward,size,[rng.random() for _ in range(18)])
        for j in range(rand.randint(2,5)):
            a=r(-pi,pi)
            q=face+(tangent*cos(a)+UP*sin(a))*size*r(.58,1.67)
            if abs((q-V((x,q.y,z))).dot(tangent))>width*.5-.012 or not .01<q.y<.757:
                continue
            shell(q,outward,size*r(.31,.752),[rand.random() for _ in range(18)])
    # Growth follows damp pockets rather than the entire top seam. A shared
    # root branches into short paired blades terminating in little air sacs.
    for j in range(11):
        root=x+r(-.426,.426)*width
        y=r(.286,.764)
        length=r(.118,.419)
        spread=r(.028,.092)
        phase=r(0,tau)
        tips=rand.randint(2,5)
        for k in range(tips):
            scale=r(.48,1.24)
            width_leaf=r(.0045,.013)
            bend=r(.018,.063)
            color=rand.choice(['343516','423e11','313410','2d3011','454715','655115'])
            angle=r(0,tau)
            verts=[];faces=[]
            for q in range(12):
                t=q/11
                f=5.61*t+angle
                f2=phase+t*4.714
                a=root+t*(spread*(k/(tips-1)-.5)*1.89+.021*sin(f2)+.013*sin(f*1.96))
                b=width_leaf*(.15+.85*sin(.01+t*3.12)**.72)*(.73+.27*cos(2.31*f))
                d=-.003+sin(t*2.44)*bend+.0072*t*sin(f*2.08)
                h=max(.003,y-length*scale*t)
                twist=.77*cos(phase+f*1.32)
                for side in (-1,0,1):
                    verts.append((a+side*b*cos(twist),h,z+s*(d+.005*(1-abs(side))+side*b*sin(twist))))
                if q:
                    g=len(verts)-6
                    faces.extend(((g,g+1,g+4,g+3),(g+1,g+2,g+5,g+4)))
            geom((51,color),verts,faces,True)
            if k==0 and verts[25][1]>.021:
                ellipsoid((51,'5c5418'),verts[25],(.009,.016,.009),6,4)


def kelp(p,rand,amount=1.,orientation=None):
    """Sugar kelp folds into a scalloped, corrugated sheet as it drains."""
    r=rand.uniform
    a=r(-pi,pi) if orientation is None else orientation
    d=V((cos(a),0,sin(a)))
    side=V((-sin(a),0,cos(a)))
    length=r(.283,.833)*amount
    width=r(.027,.083)*amount
    phase=r(0,tau)
    fold=r(5.31,10.43)
    high=r(.018,.099)*amount
    curl=r(-1.78,1.78)
    tilt=r(-.49,.49)
    verts=[];faces=[];uv=[]
    steps=round(18+16*length)
    cross=(-1.,-.64,-.18,0.,.18,.64,1.)
    n=len(cross)
    center=p.copy()
    for j in range(steps+1):
        t=j/steps
        f=phase+fold*t
        turn=.39*sin(f)+curl*t*t*t
        normal=side*cos(turn)-d*sin(turn)
        if j:
            center+=(d*cos(turn)+side*sin(turn))*length/steps
        rise=high*(.55+.47*sin(f*1.45))*sin(.021+t*3.03)
        twist=tilt+.61*sin(f*.91)+.26*sin(2.41*f)
        radius=width*(sin(.042+t*3.081)**.64)*(.918+.088*sin(f*1.74))
        for k in cross:
            edge=abs(k)
            pleat=3.23*f+1.7*k+.52*cos(f*1.62+k*2.42)
            lace=.84+.14*sin(pleat)+.077*sin(1.77*pleat)
            w=k*radius*(1.-edge**3*(1.-lace))
            ridge=.139*radius*max(0.,1.-edge*6)
            ripple=.23*radius*sin(pleat-1.5)*edge**2
            h=rise+ridge+w*sin(twist)+ripple+radius*.18*k*k
            q=center+normal*(w*cos(twist))+UP*h
            # A compliant edge folds back instead of intersecting the deck.
            if q.y<.003:
                q+=UP*((.003-q.y)*1.23)
            verts.append(q)
            uv.append((.5+.5*k,t))
        if j:
            for k in range(n-1):
                v=(j-1)*n+k
                faces.append((v,v+1,v+n+1,v+n))
    geom((51,rand.choice(['6c4914','8d5e17','534315','52441a','564316','4b4216'])),
         verts,faces,True,uv)
    if phase<2.82:
        # Wiry, forked holdfast with a cluster of small, polished air sacs.
        base=verts[n//2]
        for k in (-1,1):
            line=[base+side*k*width*(t+.17*sin(5*t))-d*length*t*.134+
                  UP*(.014*sin(t*pi)+.004*t) for t in (0,.17,.33,.51,.68,.85,1.)]
            strand((51,'69431a'),line,[.0046,.004,.004,.0038,.003,.002,.0009],5)
            if k==1 or phase<.76:
                ellipsoid((51,'795422'),line[3]+UP*.008,(.012,.014,.011),8,5)


def sample_line(path,step,seat):
    """Centripetal Catmull–Rom, resampled in metres so bends keep the lay."""
    controls=[path[0]*2-path[1],*path,path[-1]*2-path[-2]]
    curve=[path[0]]
    dist=[0.]
    for a,b,c,d in zip(controls,controls[1:],controls[2:],controls[3:]):
        x,y,z=[sqrt((q-p).length) for p,q in ((a,b),(b,c),(c,d))]
        v=y*((b-a)/x-(c-a)/(x+y)+(c-b)/y)
        w=y*((c-b)/y-(d-b)/(y+z)+(d-c)/z)
        k=max(6,math.ceil(y*y*2./step))
        for j in range(1,k+1):
            t=j/k
            p=b.lerp(c,t*t*(3-2*t))+(v*(1-t)-w*t)*t*(1-t)
            p.y=max(p.y,seat)
            dist.append(dist[-1]+(p-curve[-1]).length)
            curve.append(p)
    count=math.ceil(dist[-1]/step)
    points=[]
    j=1
    for k in range(count+1):
        s=dist[-1]*(k/count)
        while dist[j]<s:j+=1
        points.append(curve[j-1].lerp(curve[j],(s-dist[j-1])/(dist[j]-dist[j-1])))
    return points,dist[-1]/count


def rope(path,width,loose=False):
    """Three counter-twisted yarns seated in the grooves of the adjacent ply."""
    path,step=sample_line(path,width*.402,width*.933)
    lines=[[],[],[]]
    up=(path[1]-path[0]).orthogonal().normalized()
    for j,p in enumerate(path):
        t=(path[min(j+1,len(path)-1)]-path[max(0,j-1)]).normalized()
        up=(up-t.dot(up)*t).normalized()
        right=t.cross(up)
        phase=j*step*.661/width
        for i,line in enumerate(lines):
            v=phase+tau*i/3
            line.append(p+(up*cos(v)+right*sin(v))*width*.507)
    n=8
    rand=Random(42+len(path))
    for i,line in enumerate(lines):
        verts=[];faces=[];uv=[]
        up=(line[0]-path[0]).normalized()
        for j,p in enumerate(line):
            t=(line[min(j+1,len(line)-1)]-line[max(0,j-1)]).normalized()
            up=(up-t.dot(up)*t).normalized()
            right=t.cross(up)
            radius=width*(.566+.021*sin(j*.429+i))
            for k in range(n):
                angle=tau*k/n
                q=p+(up*cos(angle)+right*sin(angle))*radius
                q.y=max(.0014,q.y)
                verts.append(q)
                uv.append((k/n,j*step/(width*512)))
                if j:
                    a=(j-1)*n+k;b=(j-1)*n+(k+1)%n
                    faces.append((a,b,b+n,a+n))
            if 8<j<len(line)-5 and rand.random()<.05:
                # Occasional pulled fibres. Both ends tuck into the cord.
                tip=(p-path[j]).normalized()
                thread=[line[j+k]+tip*radius*(.51+.97*sin(pi*k/4)) for k in range(5)]
                strand(CORD,thread,[.00036,.00061,.00055,.00055,.00036],3)
        cord=(52,('827058','957955','8c7351')[i])
        geom(cord,verts,faces,True,uv,True)
        if loose:
            p=line[-1]
            for k in range(5):
                ray=up*cos(tau*k/5)+right*sin(tau*k/5)
                start=p+ray*width*.27-t*.009
                reach=width*rand.uniform(.6,1.7)
                end=start+t*reach+ray*width*.338
                end.y=max(.003,end.y-.006)
                strand(CORD,[start,p+ray*width*.32,end],
                       [width*.236,width*.18,width*.049],5)
            geom(CORD,verts[-n:],[tuple(range(n))])


def thimble(eye,normal,width):
    """The pendant doubles through the iron eye, then binds to itself."""
    side=UP.cross(normal).normalized()
    # The first leg passes through the eye and over its upper bow.
    tip=eye+UP*.07
    bight=[eye+normal*.028-UP*.122,eye+normal*.024-UP*.054,
           eye-normal*.022+UP*.006,tip-normal*.059,tip+UP*.045-normal*.029,
           tip+UP*.045+normal*.031,tip+normal*.067,eye+normal*.086,
           eye+normal*.084-UP*.087]
    for j,q in enumerate(bight):
        q.x+=.012*sin(j*.89)
    for i in range(5):
        a=eye+normal*.056-UP*(.066+.011*i)
        strand((49,'796147') if i in (0,4) else (52,'644734'),
               [a+(.03*cos(tau*k/16))*side+normal*(.03+width)*sin(tau*k/16)
                for k in range(17)],.006,6)
    return bight


def float_and_pennant(p,s,rand):
    """Moulded float with an iron swage, heavy cap seam and a deep growth band."""
    axis=V((-.48,.86,-s*.193)).normalized()
    normal=V((.16,0,s))
    normal=(normal-axis.dot(normal)*axis).normalized()
    u=normal.cross(axis)
    v=axis.cross(u)
    def at(h,a,r):
        return p+axis*h+r*(u*cos(a)+v*sin(a))
    profile=[(-.295,.004),(-.291,.055),(-.281,.093),(-.263,.132),(-.24,.165),
             (-.211,.195),(-.18,.221),(-.14,.242),(-.102,.256),(-.069,.263),
             (-.041,.267),(.001,.268),(.044,.264),(.082,.257),(.118,.246),
             (.152,.23),(.18,.211),(.205,.192),(.231,.166),(.254,.138),
             (.274,.106),(.284,.084),(.294,.078),(.305,.074)]
    # Seat the lowest point of the rotated surface on the slab.
    p.y=-min(axis.y*h-r*sqrt(1-axis.y**2) for h,r in profile)-.001
    n=48
    verts=[];faces=[];uv=[]
    for i,(h,r) in enumerate(profile):
        for k in range(n):
            angle=tau*k/n
            q=at(h,angle,r*(1+.004*sin(5*angle+h*22)+.003*cos(8*angle-h*37)))
            verts.append(q)
            uv.append((k/n,(h+.3)/.61))
            if i:
                a=(i-1)*n+k;b=(i-1)*n+(k+1)%n
                faces.append((a,b,b+n,a+n))
    geom(FLOAT,verts,faces,True,uv,True)
    for h,r in [profile[j] for j in (6,11,17)]:
        strong=abs(h)<.05
        strand((53,'a98238') if strong else (53,'e8a82b'),
               [at(h,k*tau/n,r+.001) for k in range(n+1)],.0078 if strong else .0047,8)
        if strong:
            for side in (-1,1):
                strand((53,'d99a27'),[at(h+.011*side,k*tau/n,r-.0003) for k in range(n+1)],.0031,6)
    for k in range(6):
        path=[at(h,tau*k/6,r-.001) for h,r in profile[2:-1]]
        strand((53,'dc982b'),path,.0036,6)
    for h,r,wide,end,mat in ((.286,.089,.014,.089,IRON),(.3,.083,.014,.071,BRACKET),
                              (.314,.061,.017,.049,IRON)):
        tube(mat,p+axis*h,p+axis*(h+wide),r,28,end)
    eye=p+axis*.392
    # Keep the eye upright so that the throat is clear of the crimp.
    across=V((s,0,-.16)).normalized()
    strand(BRACKET,[eye+.059*across*cos(tau*k/32)+.074*UP*sin(tau*k/32)
                    for k in range(33)],.0195,11)
    tube(IRON,p+axis*.317,eye-UP*.067,.037,16,.029)
    for k in range(8):
        tube(OIL,at(.293,tau*k/8,.071),at(.308,tau*k/8,.071),.007,6)
    for j in range(158):
        angle=rand.uniform(-pi,pi)
        h=rand.uniform(-.269,.021)
        k=next(i for i,(y,r) in enumerate(profile) if y>h)
        low,r1=profile[k-1]
        high,r2=profile[k]
        q=at(h,angle,r1+(r2-r1)*(h-low)/(high-low)-.002)
        if .011<q.y<.189+rand.uniform(-.041,.052):
            axis_out=(q-p).normalized()
            tangent=axis_out.orthogonal().normalized()
            size=rand.uniform(.01,.029)
            shell(q,axis_out,size,[rand.random() for _ in range(18)])
            for _ in range(rand.randint(1,3)):
                a=rand.uniform(0,tau)
                edge=q+size*(cos(a)*tangent+sin(a)*tangent.cross(axis_out))
                shell(edge,axis_out,size*rand.uniform(.31,.72),[rand.random() for _ in range(18)])
    return eye,V((.16,0,s)).normalized()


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
    rope(coil,.036)
    eye,normal=float_and_pennant(V((x+.12,.29,z-s*1.78)),s,rand)
    line=thimble(eye,normal,.031)
    line.extend([V((x-.176,.286,z-s*1.357)),V((x-.278,.114,z-s*.787)),
                 V((x-.319,.156,z-s*.473)),V((x-.268,.344,z-s*.159)),V((x-.209,.385,z))])
    rope(line,.031)


def stranded_marker(x,z,s,rand):
    p=V((x-.241,.286,z+s*.269))
    eye,normal=float_and_pennant(p,s,rand)
    line=thimble(eye,normal,.023)
    def on_deck(dx,y,dz):
        return V((x+dx,y,z+dz*s))
    line.extend([on_deck(-.55,.3,.219),on_deck(-.603,.119,.283),
                 on_deck(-.589,.043,.431)])
    for i in range(32):
        t=i/31
        a=-.421+2.065*tau*t
        line.append(on_deck(-.333-(.265-.094*t)*cos(a),.023+.006*sin(3*a)+.021*t**4,
                            .611+(.175-.064*t)*sin(a)+.014*sin(a*2+.78)))
    line.extend([on_deck(-.47,.068,.712),on_deck(-.394,.068,.789),
                 on_deck(-.292,.031,.854),on_deck(-.108,.024,.879)])
    rope(line,.023,True)



def west_rail():
    """Sea-facing stanchions, keyed collars and the open mooring bays."""
    rand=Random(446821)
    oxide=(48,'ab5329')
    salt=(49,'857966')
    iron=(49,'625143')
    x=-14.73
    along=V((0,0,1))

    def bolt(p,r):
        tube(OIL,p,p+UP*.009,r*1.42,8)
        tube(salt,p+UP*.009,p+UP*.032,r,6,smooth=False)

    def crust(p,r,scale,count):
        for k in range(count):
            h=rand.uniform(.0,scale)
            a=rand.uniform(-.57,3.67)
            out=V((sin(a),0,cos(a)))
            origin=p+out*(r-.003)+UP*h
            radius=rand.uniform(.014,.038)
            shell(origin,out,radius,[rand.random() for _ in range(18)])
            if k%2:
                offset=UP.cross(out)*radius*.74+UP*.013
                shell(origin+offset,out,radius*.58,[rand.random() for _ in range(18)])

    for bay,z in enumerate(range(-23,20,4)):
        p=V((x,0,z))
        # Mooring post cast in one piece. Water collects at the lower
        # washer and peels the paint off the underside of the cap.
        box(iron,p+UP*.032,(.483,.064,.48))
        for i in (-1,1):
            for j in (-1,1):
                bolt(p+V((i*.189,.064,j*.188)),.026)
        tube(IRON,p+UP*.056,p+UP*.128,.235,18,.191)
        tube(iron,p+UP*.119,p+UP*.485,.193,18,.168,caps=False)
        tube(BRACKET,p+UP*.446,p+UP*.493,.17,18,.247,caps=False)
        tube(oxide,p+UP*.491,p+UP*.559,.248,20,.249)
        tube(oxide,p+UP*.558,p+UP*.578,.249,20,.218)
        tube((48,'ba693a'),p+UP*.577,p+UP*.581,.183,20)
        crust(p+UP*.099,.188,.19,rand.randint(4,9))
        if z%3==0:
            continue
        # Mating sockets and packed hold-downs around the immersed joints.
        a=p+along*.38
        b=p+along*min(3.62,19.584-z)
        paint=oxide if bay in (2,5,6,9) else iron
        for i in range(4):
            base=a.lerp(b,i/3)
            box(IRON,base+UP*.021,(.185,.042,.148))
            for side in (-1,1):
                bolt(base+V((side*.066,.042,.043*side)),.013)
            tube(BRACKET,base+UP*.039,base+UP*.139,.068,10,.056)
            tube(paint,base+UP*.135,base+UP*.92,.038,10)
            tube(salt,base+UP*.136,base+UP*.162,.046,9)
            for height,radius in ((.92,.054),(.481,.042)):
                centre=base+UP*height
                tube(iron,centre-along*.069,centre+along*.069,radius,10)
                for sign in (-1,1):
                    tube(salt,centre+along*(sign*.059),centre+along*(sign*.072),radius*1.077,10,caps=False)
            crust(base+UP*.087,.057,.106,rand.randint(3,6))
            crust(base+UP*.155,.038,rand.uniform(.108,.27),rand.randint(3,7))
        for height,radius in ((.92,.042),(.481,.028)):
            offset=UP*height
            tube(paint,a+offset,b+offset,radius,12,caps=False)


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
            marker=x in (-5.19,10.55)
            if marker:
                stranded_marker(x,front,s,rand)
            # The receding tide leaves little interleaved heaps of wrack.
            for k in range(2 if marker else 1):
                root=V((x+r(.061,.273),.005,front+s*r(.16,.35)))
                for _ in range(10):
                    offset=V((r(-.099,.099),r(-.003,.016),r(-.077,.064)))
                    angle=s*r(-.27,1.75) if marker else s*r(-.13,3.24)
                    kelp(root+offset,rand,r(.65,1.21),angle)
        for k in range(27):
            kelp(V((rand.choice([r(-.24,.3),r(3.19,3.86)]),.006,-2+s*r(11.98,12.59))),rand)
    for i in range(61):
        kelp(V((r(-14.81,-14.08),.007,r(-22,19))),rand)
    for z in (-18,-11,-4,3,12):
        tube(RUBBER,(-15.024,-1.4,z),(-15.024,.17,z),.271,17)
        # A dished end and retaining washer close the rubber fender.
        p=V((-15.024,.17,z))
        tube(IRON,p-UP*.021,p+UP*.016,.25,22,.237)
        tube((48,'955634'),p+UP*.015,p+UP*.024,.193,22)
        tube(OIL,p+UP*.023,p+UP*.031,.081,16)
        tube(BRACKET,p+UP*.03,p+UP*.067,.048,6,smooth=False)
        for k in range(7):
            angle=k*tau/7
            bearing=p+UP*.023+V((cos(angle),0,sin(angle)))*.161
            tube(IRON,bearing,bearing+UP*.02,.019,6,smooth=False)
        for j in range(4):
            tube(TREAD,(-15.024,-1+j*.28,z),(-15.024,-.95+j*.28,z),.294,17)
