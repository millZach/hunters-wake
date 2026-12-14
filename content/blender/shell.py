"""Mantle. Layered shell growth, gill fans, leathery joints and woven harness."""
from geometry import *
from anatomy import strand,curved_panel
from casque import path_sample

BONE=(29,'bcaf9c')
EDGE=(29,'d6c5aa')
OLD=(29,'9d8b74')
RIM=(30,'945a38')
DARK_RIM=(30,'392829')
GILL=(30,'2b5656')
SOFT=(31,'33313a')
CORD=(17,'58372b')
FIBER=(17,'826049')
IRIS=(27,'b98232')

def scute(s,center,width,depth,length,angle,seed=1):
    """A thin overlapping shell, curved across the limb with a serrated edge."""
    c=V(center)
    n,m=35,17
    rows=[];fs=[]
    for j in range(m):
        u=j/(m-1)
        row=[]
        for i in range(n):
            t=i/(n-1)
            v=2*t-1
            shape=(1-.16*abs(v)**2)*(1-.48*u**4*abs(v))
            serration=.82+.07*cos(seed+v*11)+.06*cos(17*v+seed)+.067*sin(37*v-seed)
            tip=(1-.51*v*v)*(.94-.09*u**5+.17*serration*u**3)
            worn=(.0024*sin(28*u+sin(v*9))+.0019*cos(42*v+.7*u+seed))*(.15+.85*u)
            a=v*1.89
            r=(.71+.45*sin(.69*pi*u))*(1-.132*u**6)
            x=cos(a)*width*r+worn+u*angle
            y=-length*u*tip+.012*cos(a)*sin(pi*u)+.017*(1-u)*cos(a)
            z=sin(a)*depth*shape*(1.16+.147*sin(pi*u))-.025*cos(a)
            y+=.016*u**5*(serration-1)*3
            row.append(c+V((s*x,y,z)))
            if i and j:
                k=(j-1)*n+i
                fs.append((k-1,k,k+n,k+n-1))
        rows.append(row)
    geom(BONE if seed%2 else OLD,[p for row in rows for p in row],fs,True)
    strand(EDGE,rows[-1],.0038,5)
    strand(OLD,rows[-3],.0028,5)
    strand(EDGE,rows[-4],.0014,5)
    strand(DARK_RIM,[(p.x-.005*s,p.y+.001,p.z)for p in rows[-1]],.0049,5)
    for i in range(1,n-1,3):
        path=[p[i]+V((s*.0019,0,0))for p in rows[2:]]
        strand(EDGE if i%3 else OLD,path,[.0008+.0012*sin(j*pi/(m-3)) for j in range(m-2)],4)

def mantle_arm(s):
    for i in range(4):
        scute(s,(s*(.225+i*.023),1.523-i*.061,-.012),.112-i*.009,.151-i*.012,.124-i*.003,.073+i*.001,i)
    for i in range(4):
        scute(s,(s*(.331+i*.013),1.026-i*.075,.039-i*.038),.072-i*.006,.094-i*.011,.132-i*.009,.042-i*.003,7+i)
    for i in range(5):
        z=-.032+.023*i
        strand(SOFT,[(s*.296,1.244,z),(s*.321,1.131,z+.007),(s*.348,1.067,z+.02)],
               [.012,.024,.005])
    grasp(s)


def digit(s,knots,thumb=False,toe=False):
    """Variable elliptical sections around the joint line, closed by the nail."""
    def mirror(p):
        return V((s*p[0],p[1],p[2]))
    count=len(knots)-1
    pts=[path_sample(knots,i/6)for i in range(count*6+1)]
    line=[mirror(k)for k in pts]
    radii=[p[3] for p in pts]
    strand((31,'494046'),line,radii,13)
    nail=line[-1]-line[-2]
    d=nail.normalized()
    tip=line[-1]+d*(.043 if toe else .036)
    tip.y=max(tip.y,.004)
    tip.x-=s*.006
    q=V((.0,.005 if toe else .0,-.003 if not toe else .0))
    strand((29,'927755'),[line[-3],line[-2]+q,line[-1]+q,
           line[-1].lerp(tip,.48)+q*.46,tip],[radii[-3]*.86,radii[-2]*1.13,radii[-1]*1.06,
           radii[-1]*.72,.0009],10)
    for k in range(1,count):
        p=line[k*6]
        r=radii[k*6]
        ellipsoid((31,'504343'),p,(r*1.03,r*1.05,r*1.17),12,8)
        # The folds wrap across each joint rather than intersecting the fingers.
        tangent=(line[k*6+1]-line[k*6-1]).normalized()
        ext=V((0,1,0) if toe else (s*.83,0,-.53))
        ext=(ext-ext.dot(tangent)*tangent).normalized()
        cross=ext.cross(tangent).normalized()
        for j in (-1,0,1):
            path=[]
            for i in range(10):
                a=(i-4.5)*.237
                radius=r*(1.13 if j==0 else 1.026)
                path.append(p+tangent*(.33*r*j)+radius*(ext*cos(a)+cross*sin(a)))
            strand((31,'312827' if j else '675043'),path,.0014,5)


def grasp(s):
    # A palm under the overlapping tendons prevents gaps during a reach.
    ellipsoid((31,'493e41'),(s*.372,.682,-.112),(.056,.084,.068),22,14)
    for i in range(4):
        x=.335+.023*i
        z=-.156+.028*i
        l=[.94,1.,.92,.76][i]
        w=[1.,1.,.94,.84][i]
        arc=(i-1.5)*.009
        digit(s,[(x,.705,z,.023*w),(x+arc,.656,z-.017,.021*w),
                 (x+.018+arc,.671-.112*l,z-.049,.018*w),
                 (x+.013+arc,.663-.157*l,z-.058,.015*w),
                 (x-.014+arc,.667-.198*l,z-.042,.011*w),
                 (x-.022+arc,.666-.204*l,z-.025,.009*w)])
        strand((31,'685048'),[(s*.359,.859,-.075+i*.017),
               (s*(.374+.009*i),.751,-.149+.023*i),
               (s*(x+.015),.661,z-.021)], [.006,.009,.004],9)
    digit(s,[(.354,.702,-.126,.037),(.312,.674,-.151,.027),(.29,.627,-.18,.023),
             (.297,.593,-.206,.016),(.313,.58,-.21,.012)],thumb=True)


def soles(s):
    ellipsoid((31,'443c3e'),(s*.18,.062,-.061),(.081,.06,.104),22,12)
    for j in range(3):
        t=j-1
        off=abs(t)*.023
        digit(s,[(.18+.024*t,.115,-.018,.029),(.18+.047*t,.075,-.091+off,.04),
                 (.18+.068*t,.045,-.155+off,.034),(.18+.078*t,.034,-.19+off,.028),
                 (.18+.078*t,.025,-.218+off,.021)],toe=True)
        for k in range(2):
            x=s*(.18+.049*t+.01*k)
            strand((31,'5c5350'),[(s*.183,.233,.119),(x,.115,-.01),
                   (x,.097,-.077+off),(x+s*.024*t,.071,-.153+off)],[.004,.011,.007,.003])


def mantle_leg(s):
    for i in range(7):
        u=i/6
        path=[(.119+.107*u,.884,.004+.027*u),(.142+.129*u,.76,-.092+.103*u),
              (.161+.093*u,.659,-.163+.067*u),(.162+.08*u,.574,-.187+.049*u)]
        strand((31,'3f3840' if i%2 else '453e42'),[(s*x,y,z)for x,y,z in path],
               [.009,.028,.021,.005],8)
    for i in range(3):
        x=.19-.005*i
        scute(s,(s*x,.62-i*.059,-.124+.057*i),.062,.076,.097,.016,3+i)
        strand(SOFT,[(s*(.20+.018*i),.477,-.048),(s*(.201+.019*i),.387,.078),
                    (s*(.201+.018*i),.301,.154),(s*(.18+.012*i),.109,.001)],
               [.014,.028,.019,.007])
    for i in range(7):
        t=i/6
        p=V((s*.180,.106+.085*t,.006+.078*t))
        strand((31,'574d47'),[p+V((s*.043,0,0)),p+V((s*.035,.006,-.047)),
                               p+V((0,.009,-.067)),p+V((-s*.029,.003,-.041))],.0036,6)

def fan(s):
    # Curved and pleated cross-section, thin rust-colored trailing edge.
    m,n=28,61
    rows=[];fs=[]
    for j in range(m):
        u=j/(m-1);row=[]
        for i in range(n):
            t=i/(n-1)
            flare=sin(pi*t)
            x=(.033+.068*flare)*(1-u)+(.122+.213*flare)*u
            x+=sin(u*pi)*(.059+.014*cos(t*14*pi))+.007*u*sin(t*48)
            y=(1-u)*(1.769-.066*t)+u*(1.31+.169*flare-.092*t)+.05*sin(u*pi)
            y-=u**5*(.029+.027*cos(t*14*pi)+.033*sin(t*19*pi))
            z=(1-u)*(-.207+.277*t)+u*(-.242+.539*t)+.033*sin(u*pi)
            z+=.016*cos(14*pi*t)*sin(pi*u)
            row.append(V((s*x,y,z)))
            if i and j:
                k=(j-1)*n+i
                fs.append((k-1,k,k+n,k+n-1))
        rows.append(row)
    geom(GILL,[p for row in rows for p in row],fs,True)
    for i in range(0,n,3):
        path=[row[i]+V((s*.002,0,0)) for row in rows]
        r=.005 if i%2 else .003
        strand((30,'527574') if i%2 else DARK_RIM,path,[r*(1-.79*j/m)for j in range(m)],6)
        strand(RIM,path[-7:]+[path[-1]+V((.003*s,-.019,.016))],[.002,.0022,.0027,.0027,.003,.003,.002,.0006],5)
    strand(RIM,rows[-1],.0038,6)

def harness():
    keys=[(-.203,1.462,-.159),(-.18,1.403,-.224),(-.109,1.334,-.257),
          (-.031,1.258,-.254),(.034,1.17,-.23),(.108,1.073,-.186),
          (.146,1.009,-.128),(.17,.971,-.06)]
    path=[V(path_sample(keys,i/8))for i in range(57)]
    curved_panel((17,'433029'),path,.096,axis=(.8,.4,0),edge=CORD)
    bands=[]
    for k in range(-3,4):
        row=[]
        for j,p in enumerate(path):
            tangent=(path[min(j+1,56)]-path[max(0,j-1)]).normalized()
            side=tangent.cross(V((0,0,1))).normalized()
            row.append(p+side*(.0131*k+.0011*cos(k+j*2))+V((0,0,-.003-.002*sin(2*j+k))))
        bands.append(row)
        strand((17,'5c4132' if k%2 else '493228'),row,.0076,7)
    for i in range(1,55):
        for a,b in ((0,1),(5,6)):
            m=bands[a][i]+V((0,0,-.008))
            n=bands[b][i+1]+V((0,0,-.008))
            strand(FIBER,[m,(m+n)*.5+V((0,0,-.002)),n],.00175,4)
    for j in (17,26,35):
        p=path[j]+V((0,0,-.013))
        tube((1,'996b3f'),p,p+V((0,0,-.007)),.026,12,.022)
        tube((6,'67492b'),p+V((0,0,-.007)),p+V((0,0,-.012)),.015,9,.009)
    for i in range(4):
        strand(CORD,[(.168+i*.009,.948,-.041),(.18+i*.011,.955,.071),
                   (.13+i*.007,.98,.155),(.045+i*.007,1.15,.224),(-.12+i*.007,1.46,.193)],.014)


def sling():
    for i in range(8):
        x=(i-3.5)*.022
        path=[]
        for j in range(17):
            t=j/16
            path.append((x*(1-.27*t),.855-t*(.339-.029*abs(i-3.5)),-.117-.019*sin(pi*t)+.003*cos(t*24)))
        strand(CORD,path,.0037,5)
    for j in range(12):
        v=j/11
        line=[]
        for i in range(21):
            x=(i-10)*.0087
            t=abs(i-10)/10
            line.append((x*(1-.27*v),.836-v*(.315-.111*t),-.118-.021*sin(pi*v)+.0036*sin(22*t)))
        strand(FIBER if j%3==0 else CORD,line,.0021,5)
    # Two knots at the hips gather the lower netting.
    for s in (-1,1):
        for i in range(4):
            path=[(s*(.073+.02*i),.865,-.125),(s*(.152+.015*i),.812,-.09),
                  (s*(.20+.017*i),.733,-.059),(s*(.212+.01*i),.666,-.016)]
            strand(CORD if i%2 else (17,'603c2f'),path,[.008,.006,.004,.002])
