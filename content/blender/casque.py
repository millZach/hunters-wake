"""Mantle's continuous nacre crown, sockets, throat and swept gill arches."""
from geometry import *
from anatomy import strand

NACRE=(29,'bcad9f')
RIDGE=(29,'c8baa2')
OLD=(29,'877766')
ROOT=(31,'33262a')
FLESH=(31,'503b32')
LINING=(30,'6d3829')
MOUTH=(31,'221c1c')
EYE=(27,'171619')

def path_sample(keys,t):
    i=min(int(t),len(keys)-2)
    f=t-i
    a,b,c,d=[keys[max(0,min(k,len(keys)-1))] for k in (i-1,i,i+1,i+2)]
    return [q+.5*f*((r-p)+f*(2*p-5*q+4*r-s+f*(-p+3*q-3*r+s)))
            for p,q,r,s in zip(a,b,c,d)]

# Midline height, forward position, half width, lateral height/depth offsets.
# The flare over each orbit is one continuous surface with the nose keel.
crown=[(1.518,-.342,.002,.003,.003),(1.563,-.356,.027,.02,.019),
       (1.604,-.357,.046,.041,.041),(1.646,-.344,.076,.026,.057),
       (1.697,-.316,.121,-.046,.091),(1.752,-.263,.139,-.09,.106),
       (1.801,-.188,.139,-.107,.087),(1.823,-.096,.128,-.115,.067),
       (1.815,-.017,.105,-.109,.064),(1.775,.062,.075,-.081,.038),
       (1.703,.105,.049,-.059,.016),(1.617,.125,.019,-.026,.006)]

def surface(t,s):
    h,z,w,drop,recede=path_sample(crown,t)
    u=abs(s)
    rise=sin(min(1.,t/3)*pi*.5)
    undulate=.00076*sin(34*u+1.56*sin(5*t))+.00043*sin(t*33+16*u)+.00038*sin(u*112+t*5+s*8)
    crest=.0031*math.exp(-u*11.)-.00078*math.exp(-((u-.139)*28)**2)
    # Splay the brow over both wet lenses and leave a depression where
    # its lower edge grows into the frontal ridge.
    shelf=math.exp(-((t-3.97-.51*u)/.62)**2-((u-.69)/.33)**2)
    groove=math.exp(-((t-4.11-.56*u)/.62)**2-((u-.466)/.112)**2)
    d=(undulate+crest+.0108*shelf-.0021*groove)*rise
    # Shallow growth folds in the shell itself. Individual filaments
    # along this close-fitting curve would flicker at playing distance.
    root=math.exp(-((t-4.54)/.562)**2-((u-.691)/.197)**2)
    d+=root*(.00091*sin(25*t-27*u+.913*sin(t*13+u*31))+.00044*sin(t*41-28*u))
    slope=(t-2.3)*.31
    k=1.-sqrt(max(0.,1.-u**1.87))
    return V((s*w,h+drop*(k*.68+.32*u**1.75)+d*sin(slope),z+recede*k-d*cos(slope)))

def grid(mat,rows,flip=False):
    n=len(rows[0])
    fs=[]
    for j in range(len(rows)-1):
        for i in range(n-1):
            k=j*n+i
            f=(k,k+1,k+1+n,k+n)
            fs.append(tuple(reversed(f)) if flip else f)
    geom(mat,[p for row in rows for p in row],fs,True)

def socket(s):
    # A single, continuous orbit. A lenticular cap closes the elliptical
    # aperture, joining both lids along their complete circumference.
    o=V((s*.0707,1.622,-.302))
    out=V((s*.584,.059,-.812)).normalized()
    right=V((s*.792,.392,.621)).normalized()
    right=(right-out*right.dot(out)).normalized()
    up=right.cross(out)*s
    def orbital(a,r,depth):
        x,y=cos(a),sin(a)
        h=.0196 if y>0 else .0202
        return o+right*(.0287*r*x)+up*(h*r*y*(1-.186*x*x-.093*x)+.0042*x*r)+out*(depth-.0023*x*x*r*r)
    # Close the cornea with a single pole and continuous rings. No UV
    # or normal seam crosses the glint. Both eyes use the same nasal
    # corner as the origin of the protective membrane's sweep.
    lens=[orbital(0.,0.,.01305)];disc=[(.5,.5)];faces=[]
    for j in range(1,23):
        r=j/22
        for k in range(60):
            a=k*tau/60
            i=len(lens);n=i+1 if k<59 else i-59
            lens.append(orbital(a,r,.002+.01105*(1-r*r)))
            disc.append((.5+.5*r*cos(a),.5+.5*r*sin(a)))
            f=(0,n,i) if j==1 else (i-60,n-60,n,i)
            faces.append(tuple(reversed(f)) if s<0 else f)
    geom(EYE,lens,faces,True,disc)
    rows=[]
    for j in range(21):
        u=j/20;row=[]
        for i in range(61):
            a=tau*i/60;x,y=cos(a),sin(a)
            # Heavy dorsal hood over a thin, flexible lower lid.
            slack=.316+.69*max(0.,y+.119*x)
            lip=.00138*sin(4*pi*u+.26*cos(4*a))*(.42+.58*slack)
            p=orbital(a,1+u*(.404+.287*slack+.08*cos(3*a)),.002+lip*min(1.,u*20))
            q=V((s*(.069+.063*x-.013*max(0,y)),1.609+.044*y+.034*x,
                 -.286+.062*x+.032*x*x-.017*y))
            p=p.lerp(q,u**1.38)
            p+=out*((.00312+.0072*slack)*sin(u*pi)+.00042*sin(26*a-u*10)*min(1.,u*20))
            row.append(p)
        rows.append(row)
    grid((31,'292426'),rows[:4],s<0)
    grid((29,'504432'),rows[3:8],s<0)
    grid((29,'92816c'),rows[7:],s<0)
    strand(MOUTH,rows[0],[.0011+.00046*sin(i*pi/30+.4) for i in range(61)],8)
    fold=[rows[4][i] for i in range(33)]
    strand((31,'312826'),fold,[.00017+.00124*sin(i*pi/32)**.61 for i in range(33)],7)
    for i in range(1,26,4):
        strand((29,'6d6050'),[r[i] for r in rows[8:]],
               [.00011+.00081*sin(pi*k/12) for k in range(13)],4)
    # Grow the orbital hood into the brow. The whole cornea is one lens.
    # Its iris and the reflected break in the clouds are shaded separately.
    lids=[]
    for k in range(31):
        a=pi*k/30
        t=3.831+.844*cos(a)
        p=rows[12][k]
        q=surface(t,s*(.787+.062*cos(2*a)))
        line=[]
        for j in range(11):
            u=j/10
            v=p.lerp(q,u)
            v+=out*(sin(pi*u)*(.00538+.00093*cos(21*a+u*3)))
            line.append(v)
        lids.append(line)
    grid((29,'a89781'),lids,s>0)


def mandible(s):
    """The jaw, lower cheek and return to the neck form a closed arch."""
    upper=[(.0,1.519,-.341),(.022,1.564,-.346),(.046,1.584,-.317),
           (.081,1.606,-.275),(.113,1.639,-.224),(.114,1.632,-.118)]
    edge=[(.0,1.514,-.339),(.03,1.527,-.333),(.058,1.548,-.308),
          (.086,1.569,-.278),(.12,1.593,-.201),(.105,1.548,-.128)]
    inner=[(.0,1.514,-.337),(.0,1.509,-.304),(.0,1.504,-.281),
           (.0,1.503,-.244),(.0,1.499,-.207),(.0,1.509,-.143)]
    rows=[]
    for i in range(51):
        t=i/10
        a,b,h=[V(path_sample(row,t))for row in (upper,edge,inner)]
        w=sin(pi*i/50)**.71
        row=[]
        for j in range(31):
            v=j/18
            r=min(1.,v)
            p=a.lerp(b,r)
            if j>18:
                u=(j-18)/12
                p=b.lerp(h,1.-cos(pi*u*.5))
                p.y-=(.0151+.0021*cos(13*u+sin(8*t)))*sin(pi*u)*w
                p.z-=.0063*sin(pi*u)*w
            else:
                bead=sin(pi*v)**.7
                g=(.0075*sin(pi*v)+.00073*sin(5*pi*v+.71*sin(t*2))+
                   .00054*sin(t*11+v*29)-.0018*math.exp(-((v-.552)*16.)**2))
                p.x+=g*w
                p.z-=(g*.79+.0034)*w*bead
            p.x*=s
            row.append(p)
        rows.append(row)
    grid((29,'94816d'),[r[:19]for r in rows],s>0)
    grid((31,'503427'),[r[18:]for r in rows],s>0)
    for k in (11,19):
        strand(MOUTH if k==11 else ROOT,[r[k]for r in rows],
               [.00009+(.00068 if k==11 else .00019)*sin(pi*i/50)**1.12 for i in range(51)],6)
    strand((31,'2d1716'),[r[0]for r in rows[:26]],
           [.00033+.00133*sin(pi*i/25)for i in range(26)],7)
    # The medial lip runs to the lower point. Both halves use the same
    # centreline, including when the upper neck flexes.
    if s>0:
        strand((31,'2e1813'),rows[0][:20],.00133,6)


def crown_shell():
    # Cut both vents through the crown mesh. The edge rolls out, goes
    # back into the aperture, then closes on a recessed dark lining.
    rows=[]
    for i in range(100):
        t=i/9
        f=max(0.,min(1.,(i-10)/11))
        center=.142+.027*sin(f*pi*.814)+.188*f
        span=.005+.113*sin(pi*f)**.632*(.54+.65*f)
        def lateral(j):
            a=abs(j)
            low=center-span
            high=center+span
            u=low*a/12 if a<=12 else low+(a-12)*span/5 if a<=22 else high+(1-high)*(a-22)/24
            return math.copysign(u,j)
        rows.append([surface(t,lateral(j))for j in range(-46,47)])
    grid(NACRE,rows[:11],True)
    grid(NACRE,rows[21:],True)
    for a,b in [(0,24),(34,58),(68,92)]:
        grid(NACRE,[r[a:b+1]for r in rows[10:22]],True)
    for start,s in [(24,-1),(58,1)]:
        end=start+10
        rim=rows[10][start:end]+[rows[i][end]for i in range(10,21)]
        rim+=rows[21][start+1:end+1][::-1]+[rows[i][start]for i in range(21,10,-1)]
        line=[]
        for i,p in enumerate(rim):
            if i<10:mate=rows[10][start+5]
            elif i<21:mate=rows[i][start+5]
            elif i<31:mate=rows[21][start+5]
            else:mate=rows[52-i][start+5]
            z=sin(pi*max(0,min(1,(p.y-1.561)/.063)))
            axis=V((.397*s,-.117,-1.)).normalized()
            line.append([p,p.lerp(mate,.126)+axis*(.00057+.00205*z),
                         p.lerp(mate,.292)+axis*(.00033+.00145*z),
                         p.lerp(mate,.443)-axis*.00232,
                         p.lerp(mate,.647)-axis*.0082,mate-axis*.0092])
        line.append(line[0])
        grid((29,'86755f'),[r[:3]for r in line])
        grid((31,'422927'),[r[2:4]for r in line])
        grid((31,'100d0e'),[r[3:]for r in line])
    return rows


def casque():
    rows=crown_shell()
    bead((55,'6b6056'),surface(0.,.18),.00236,.0096)
    drops=Random(17425)
    for i in range(46):
        t=drops.uniform(3.4,7.4)
        s=drops.uniform(-.91,.91)
        p=surface(t,s)
        r=.00056+.00186*drops.random()**2.43
        ellipsoid((55,'968876'),p,(r,r*(1.22-.35*s*s),r),9,6)
    for s in (-1,1):
        border=[r[-1 if s>0 else 0] for r in rows]
        bottom=[]
        for p in border:
            factor=min(1.,abs(p.x)/.052)
            d=V((-.026*s,-.019,.018))*factor
            bottom.append([p,p+d*.24,p+d,p+d+V((-.009*s,-.016,.029))*factor])
        grid(ROOT,bottom[:27],s<0)
        grid(OLD,bottom[26:],s<0)
        strand((29,'87796b'),border,.00131,8)
        # A few broken accretion lines follow the curve of the shell.
        rand=Random(414+s)
        for j in range(19):
            u=rand.uniform(.13,.963);a=rand.uniform(3.+u,8.1)
            long=rand.uniform(.43,2.09)
            path=[]
            for i in range(18):
                v=i/17
                t=a+long*v
                pt=surface(t,s*(u+.012*sin(3*v+j)+.009*cos(7*v+j*3)))
                path.append(pt+V((s*.00033*u,.00028,-.00022)))
            strand(RIDGE if j%3 else OLD,path,[.00012+.00042*sin(pi*i/17)**.83 for i in range(18)],4)
        socket(s)
        mandible(s)
