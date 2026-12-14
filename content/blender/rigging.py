"""A repaired canvas sling and a knotted net, draped around Mantle's body."""
from geometry import *
from anatomy import strand
from casque import path_sample,grid

AUBURN=(17,'77422f')
FIBRE=(17,'884732')
LINEN=(17,'563e30')
STITCH=(17,'715a43')
WEFT=(17,'443735')
BRASS=(1,'aa7744')
PATINA=(6,'66442c')


def clasp(p,side,long,n,k):
    """Spun, rolled bronze fastener, with an incised scale motif."""
    a=(long-.23*side).normalized()
    b=(side+.23*long).normalized()
    def point(r,t,d):
        v=sin(t)
        return p+a*(.033*r*cos(t))+b*(.019*r*v*(1-.29*cos(t)**2))+n*d
    profile=[(.78,-.006),(1.,-.003),(1.,.002),(.88,.005),(.837,.003),
             (.79,.0033),(.72,.0048),(.44,.0077),(.219,.0088),(.01,.009)]
    rows=[[point(r,j*tau/32,d)for j in range(33)]for r,d in profile]
    grid(PATINA,rows[:3])
    grid(BRASS,rows[2:4])
    grid(PATINA,rows[3:6])
    grid((6,'9b6a44'),rows[5:])
    for j in range(20):
        t=j*tau/20
        strand((1,'bd935f'),[point(.87,t,.0051),point(.962,t+.046,.0045)],.00064,4)
    for s in (-1,1):
        for j in range(5):
            path=[]
            for i in range(13):
                v=i/12
                x=.256*j-.586+.175*v
                y=s*.41*sin(v*pi*.5)*(1.-.5*abs(x))
                path.append(p+a*(.033*x)+b*(.019*y)+n*(.0094-.007*(x*x+y*y)))
            strand(PATINA if (k+j)%3 else BRASS,path,.00062,5)


# The last three components point out from the wearer's body. The tape
# rolls under the arm and flattens over the shoulder, without a twist.
WRAP=[(-.21,1.536,-.015,0,1,-.08),
      (-.209,1.516,-.111,-.25,.61,-.86),(-.193,1.456,-.172,-.26,.27,-.92),
      (-.152,1.393,-.213,-.39,.18,-.97),(-.106,1.323,-.253,-.225,0,-1),
      (-.041,1.244,-.238,-.118,-.164,-1),(.017,1.187,-.196,0,-.257,-1),
      (.084,1.132,-.153,.43,-.27,-.87),(.136,1.094,-.102,.72,-.33,-.607),
      (.17,1.048,-.039,.92,-.12,-.47),(.181,1.028,.045,1,0,.067),
      (.17,1.044,.119,.83,-.15,.514),(.123,1.107,.174,.62,.01,.88),
      (.088,1.159,.206,.28,.02,.96),(.021,1.236,.262,0,0,1),
      (-.057,1.316,.255,-.09,.03,1),(-.134,1.402,.209,-.32,.19,.87),
      (-.179,1.477,.154,-.46,.51,.72),(-.209,1.519,.081,-.2,.89,.38)]


def tape(t):
    data=WRAP[-1:]+WRAP+WRAP[:2]
    a=1.+t%len(WRAP)
    p=path_sample(data,a)
    low=V(path_sample(data,a-.052)[:3])
    high=V(path_sample(data,a+.052)[:3])
    along=(high-low).normalized()
    side=along.cross(V(p[3:])).normalized()
    return V(p[:3]),side,along,side.cross(along).normalized()


def ribbon(basis,rows,tail=False):
    count=21;rng=Random(3241+int(tail))
    mat=LINEN if tail else WEFT
    pts=[];faces=[];lines=[];tear={}
    for j,(p,side,along,n) in enumerate(basis):
        v=j/rows
        row=[]
        for i in range(count):
            u=i/(count-1)*2-1
            fold=.0034*cos(11*u-.07*j)+.0028*sin(5*u+.132*j)+.0018*sin(18*u+.02*j)
            edge=abs(u)**6*(.0025*sin(j*.602+i)+.0031*cos(.291*j)+.00314*sin(1.46*j+i))
            width=.053+.0067*sin(v*4*pi)-abs(u)**5*.0028
            drape=.0057-.011*u*u+fold-.002*sin(.4*j+.7*u)
            delta=(.028*sin(5.*u)+.027*sin(13*u+1.7)+.014*sin(27*u))*v**2 if tail else 0
            q=p+side*(width*u+edge)+n*drape+along*delta
            row.append(q)
            pts.append(q)
            if i and j:
                k=j*count+i
                rim=min(i,count-i)
                cut=.024*(rim<3)+(.16 if tail and v>.66 else .004)
                if rng.random()<cut:
                    tear[j,i]=q
                else:
                    faces.append((k-count-1,k-count,k,k-1))
        lines.append(row)
    geom(mat,pts,faces,True)
    for i in (0,1,3,17,19,20):
        path=[r[i]for r in lines]
        strand(LINEN if i%2==0 else WEFT,path,.00187 if i%2==0 else .00141,5)
    for i in (2,18):
        for j in range(1,rows-1,2):
            p=lines[j][i];q=lines[j+1][i]
            if (p-q).length>.032:continue
            strand(STITCH,[p,(p+q)*.5+basis[j][3]*.00149,q],.00081,4)
    # Split yarn at the selvage and fray the worn through end, with
    # longer strands concentrated at the unsupported fringes.
    for j,i in list(tear)+[(rows,i)for i in range(1,count-1)if tail]:
        for k in range(3):
            p=lines[j][i].lerp(lines[j][i-1],rng.random())
            d=V((rng.uniform(-.006,.006),rng.uniform(-.031 if tail else -.013,-.005),
                 rng.uniform(-.009,.009)))
            strand(LINEN if k else STITCH,[p,p+d*.42+basis[j][3]*.003,p+d],
                   [.0011,.00085,.000124],4)


def harness():
    rows=len(WRAP)*9
    sets=[tape(i/9)for i in range(rows+1)]
    ribbon(sets,rows)
    # A worn flap is held to the main wrap by the lower clasp.
    tail=[]
    for j in range(44):
        v=j/43
        p,b,t,n=tape(4.25+v*4.05)
        p+=n*(.014+.017*v)+V((.04*v,-.197*v*v,.027*v**2))
        tail.append((p,b,t,n))
    ribbon(tail,43,True)
    for j,k in enumerate((4.026,5.204)):
        p,b,t,n=tape(k)
        if j:p=tail[7][0]+V((.027,-.026,-.007))
        clasp(p+n*.015,b,t,n,j)


def girdle(a,u):
    forward=max(0.,cos(a))
    back=max(0.,-cos(a))
    w=sin(a)
    x=w*(.170+.078*u+.026*sin(pi*u))
    y=.991-.092*u-.092*forward**4-.047*back**3+.011*w
    z=.067-cos(a)*(.158+.043*u+.022*sin(pi*u)+.056*back*u)
    z+=.007*sin(4*a+13*u)+.003*sin(15*a-3*u)
    return V((x,y,z))


def net(a,v,back):
    u=abs(a)
    # A v-shaped panel. Each successive course is picked up from fewer
    # loops so that the cords converge between the legs.
    wave=.0033*cos(18*a+v*14)+.002*sin(34*a+9*v)
    x=a*(.188-.108*v+.008*cos(4*v))
    start=.91+.048*u if back else .855+.074*u
    y=start-v*(.366-.15*u-.091*u**3)-.021*(1-u**1.43)*sin(pi*v)
    y+=.009*sin(4*a+2*v)+wave
    if back:
        z=.288+.035*sin(4.12*v)-.052*u*u-.146*v*v
    else:
        z=-.139-.078*sin(1.79*v)+.023*u*u+.007*sin(5.1*v)
    return V((x,y,z+wave))


def sling():
    rng=Random(8192)
    rows=[[girdle(k*pi/64,j/9)for k in range(-64,65)]for j in range(10)]
    for j in range(10):
        path=[]
        for k in range(-64,65):
            a=k*pi/64
            u=.14+.76*(j/9)+.08*cos(2.01*a+.5*j)+.067*sin(3*a+j*.9)
            p=girdle(a,u)
            p.y+=.003*cos(5*j+k*.8)
            path.append(p)
        strand(AUBURN if j%3 else FIBRE,path,.00594 if j%2 else .0074,7)
    grid((17,'5e342a'),rows[1:9])
    for back in (True,False):
        # Keep horizontal and vertical cords on the same knot lattice.
        m=14 if back else 15
        n=24
        lattice=[]
        for j in range(m+1):
            row=[]
            for i in range(n+1):
                a=i/(n/2)-1
                v=j/m
                p=net(a+.008*sin(3*j+2*i),v,back)
                p.z+=.0026*cos(i+j*pi)
                p.y+=rng.uniform(-.003,.003)
                row.append(p)
            lattice.append(row)
        for j,row in enumerate(lattice):
            line=[]
            for i,p in enumerate(row):
                if i:
                    b=.5*(p+row[i-1])+V((0,-rng.uniform(.001,.0051),.0009))
                    line.append(b)
                line.append(p)
            strand(AUBURN if j%4!=1 else FIBRE,line,.00183 if j%3 else .00242,5)
        for i in range(n+1):
            t=(i*2/n)-1
            line=[r[i]for r in lattice]
            p=girdle((pi if back else 0)+t*(-1 if back else 1)*1.12,.4)
            mid=(line[0]+p)*.5+V((.013*t,0,.013 if back else -.013))
            strand(FIBRE if i%3 else AUBURN,[p,mid]+line,.00217 if i%3 else .00345,5)
            if i%3==0:
                p=line[-1];q=p+V((rng.uniform(-.007,.007),-rng.uniform(.021,.073),.003))
                strand(AUBURN,[p,p.lerp(q,.66)+V((.002,0,.004)),q],[.0026,.003,.0004],5)
            for j in range(1,m,3):
                p=line[j]
                strand(AUBURN,[p+V((-.004,-.003,0)),p+V((.001,.003,.002)),
                               p+V((.003,-.001,-.003))],.00287,4)
        for s in (-1,1):
            for j in range(4):
                path=[]
                for k in range(17):
                    t=k/16
                    p=net(s,.19+.048*j,back)
                    q=girdle(s*(.782+1.009*t) if not back else s*(pi-.782-1.009*t),.81)
                    p=p.lerp(q,.14+.86*t)
                    p.y-=(.127+.015*j)*sin(pi*t)
                    p.x+=s*.046*sin(pi*t)
                    p.z+=(1 if back else -1)*.048*sin(pi*t)
                    path.append(p)
                strand(FIBRE if j==1 else AUBURN,path,.00375+.00064*j,6)
    # Cords knotted on one hip bind the panel to the belt.
    for s in (-1,1):
        base=girdle(s*.906,.59)
        for j in range(7):
            strand(FIBRE if j%2 else AUBURN,[base+V((s*.018*sin(t*pi/8+.62*j),
                    .029*cos(t*pi/8),.023*sin(t*pi/8)))for t in range(17)],.0041,6)
        for j in range(7):
            path=[base]
            for k in range(1,11):
                t=k/10
                v=V((s*(.036+.015*j)*t,-t*(.113+.018*j),.09*t*t-.043*sin(t*pi)))
                path.append(base+v+V((.004*cos(3*k+j),.002*sin(k*2),.002*cos(4*k))))
            strand(AUBURN if j%3 else LINEN,path,[.0056-.0047*i/10 for i in range(11)],6)
