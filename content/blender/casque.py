"""Mantle's continuous nacre crown, sockets, throat and swept gill arches."""
from geometry import *
from anatomy import strand

NACRE=(29,'a49581')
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
crown=[(1.526,-.333,.006,.006,.004),(1.560,-.350,.025,.025,.019),
       (1.602,-.351,.042,.05,.035),(1.643,-.343,.083,.028,.055),
       (1.697,-.318,.119,-.042,.094),(1.756,-.255,.136,-.095,.097),
       (1.806,-.177,.132,-.118,.082),(1.824,-.094,.119,-.12,.065),
       (1.814,-.021,.098,-.112,.06),(1.775,.062,.075,-.081,.038),
       (1.703,.105,.049,-.059,.016),(1.617,.125,.019,-.026,.006)]

def surface(t,s):
    h,z,w,drop,recede=path_sample(crown,t)
    u=abs(s)
    rise=sin(min(1.,t/3)*pi*.5)
    undulate=.00093*sin(34*u+1.56*sin(5*t))+.00076*sin(t*33+16*u)+.00072*sin(u*112+t*5+s*8)
    crest=.0058*math.exp(-u*16.)-.0017*math.exp(-((u-.132)*33)**2)
    d=(undulate+crest)*rise
    slope=(t-2.3)*.31
    k=1.-sqrt(max(0.,1.-u**1.93))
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
    o=V((s*.073,1.618,-.299))
    out=V((s*.609,.04,-.794)).normalized()
    right=V((s*.792,.25,.621)).normalized()
    right=(right-out*right.dot(out)).normalized()
    up=right.cross(out)*s
    def orbital(a,r,depth):
        x,y=cos(a),sin(a)
        h=(.0178 if y>0 else .0159)
        return o+right*(.0296*r*x)+up*(h*r*y*(1-.26*x*x)+.006*x)+out*(depth-.0031*x*x)
    def loop(r,depth):
        return [orbital(k*tau/60,r,depth) for k in range(61)]
    grid(EYE,[loop(.001+.999*u/13,.002+.0133*(1-(u/13)**2)) for u in range(14)])
    rows=[]
    for j in range(21):
        u=j/20;row=[]
        for i in range(61):
            a=tau*i/60;x,y=cos(a),sin(a)
            p=orbital(a,1+u*.57,.0024+.0027*sin(6*pi*u+.57*cos(5*a)))
            q=V((s*(.069+.063*x-.013*max(0,y)),1.609+.044*y+.034*x,
                 -.286+.062*x+.032*x*x-.017*y))
            p=p.lerp(q,u**1.38)
            p+=out*(.0075*sin(u*pi)+.00081*sin(26*a-u*10))
            row.append(p)
        rows.append(row)
    grid((31,'201e20'),rows[:5])
    grid((31,'3f352f'),rows[4:9])
    grid(OLD,rows[8:])
    for j in (0,4,9):
        strand(MOUTH if j!=9 else FLESH,rows[j],.0011 if j==0 else .0008,6)
    for i in range(1,26,4):
        strand((29,'6d6050'),[r[i] for r in rows[8:]],
               [.00011+.00081*sin(pi*k/12) for k in range(13)],4)
    # A dim bronze annulus behind a much darker pupil.
    iris=[]
    for j in range(12):
        u=j/11
        iris.append([o+out*(.01579-.0043*u*u)+right*(.0117*u*cos(k*tau/36)-.0017)
                  +up*(.0129*u*sin(k*tau/36)-.0016) for k in range(37)])
    grid((27,'09080a'),iris[:8])
    grid((27,'59412b'),iris[7:10])
    grid((27,'2b2118'),iris[9:])
    ellipsoid((28,'b7c1b6'),o+out*.0151+right*(-.006)+up*.0036,(.0026,.00155,.0017),14,8)
    ellipsoid((28,'807b76'),o+out*.0148+right*(-.0021)+up*.0036,(.0008,.00073,.00093),9,5)


def mandible(s):
    # Join the chin to the cheek and return beneath the jaw. Flutes flare
    # from the hinge, with one compressed fold beneath the eye.
    upper=[(.001,1.527,-.335),(.019,1.56,-.34),(.051,1.586,-.311),
           (.079,1.607,-.278),(.116,1.630,-.218),(.113,1.625,-.118)]
    edge=[(.003,1.516,-.336),(.028,1.536,-.326),(.056,1.550,-.302),
          (.081,1.569,-.274),(.12,1.587,-.200),(.108,1.537,-.137)]
    rows=[]
    for i in range(51):
        t=i/10
        a,b=V(path_sample(upper,t)),V(path_sample(edge,t))
        chin=V((.001,1.511,-.313)).lerp(V((.04,1.474,-.116)),i/50)
        row=[]
        for j in range(25):
            v=j/16
            p=a.lerp(b,v) if j<17 else b.lerp(chin,((j-16)/8)**1.7)
            smooth=sin(i*pi/50)**.68
            sag=.008*sin(pi*v)+.0026*sin(4*pi*v+.7*sin(3*t))+.001*sin(13*t+23*v)
            p.x=s*(p.x+smooth*sag)
            p.z-=sag*.7
            row.append(p)
        rows.append(row)
    grid((29,'76695c'),[r[:18]for r in rows],s<0)
    grid((31,'382423'),[r[17:]for r in rows],s<0)
    for k in (11,15,17,18):
        strand(MOUTH if k!=18 else ROOT,[r[k]for r in rows],
               [.0008+.0021*sin(pi*i/50) for i in range(51)],6)
    # Striated muscle extends into the throat under the gular pouch.
    for i in range(6):
        t=i/5
        keys=[(.009+.087*t,1.553+.024*t,-.309+.121*t),
              (.015+.066*t,1.509+.033*t,-.260+.057*t),
              (.008+.068*t,1.425,-.227+.04*t),(.023+.058*t,1.339,-.202+.011*t)]
        points=[V(path_sample(keys,i/6))for i in range(19)]
        strand((31,'422b26' if i%2 else '392823'),[(s*p.x,p.y,p.z)for p in points],
               [.004+.01*sin(pi*k/18)for k in range(19)],9)


def casque():
    rows=[[surface(i/9,j/46) for j in range(-46,47)] for i in range(100)]
    grid(NACRE,rows)
    for s in (-1,1):
        border=[r[-1 if s>0 else 0] for r in rows]
        bottom=[]
        for p in border:
            d=V((-.026*s,-.019,.018))
            bottom.append([p,p+d*.24,p+d,p+d+V((-.009*s,-.016,.029))])
        grid(ROOT,bottom[:27],s<0)
        grid(OLD,bottom[26:],s<0)
        strand((29,'87796b'),border,.00254,7)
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
            strand(RIDGE if j%3 else OLD,path,[.00012+.00069*sin(pi*i/17)**.83 for i in range(18)],4)
        nare=[]
        for i in range(24):
            u=i/23;p=surface(.91+1.24*u,s*(.49+.071*sin(pi*u)))
            nare.append(p+V((s*.00021,0,-.00132)))
        strand((29,'6a5341'),nare,[.0006+.0052*sin(k*pi/23)**.73 for k in range(24)],9)
        strand((31,'140e0b'),[p+V((s*.00075,0,-.00231))for p in nare],
               [.00028+.0039*sin(k*pi/23)**.74 for k in range(24)],8)
        socket(s)
        mandible(s)


def lamellae(s):
    # Curved, overlapping lateral plates wrap the chest and meet the sternum.
    for j in range(7):
        y=1.444-j*.057
        scale=1.-.25*(j/6)**1.6
        rows=[]
        for k in range(24):
            t=k/23
            root=V((.018+.215*t,y+.066*sin(t*1.8),-.212+.092*t*t+.011*j))
            edge=V((.024+.188*t,y-.073-.043*sin(pi*t)+.032*t,-.244+.112*t*t+.014*j))
            row=[]
            for i in range(12):
                u=i/11
                p=root.lerp(edge,u)
                p.x*=scale*s
                p.z-=.012*sin(u*pi)+.0023*sin(t*17+u*6+j)
                p.y+=u**3*(.0034*sin(35*t+j)+.002*sin(74*t))
                row.append(p)
            rows.append(row)
        grid((30,'305b5e' if j%2 else '385858'),rows,s<0)
        strand(LINING,[r[-1]for r in rows],.0031)
        strand((29,'786854'),[r[-2]for r in rows],.0016,5)
        for k in range(2,23,5):
            strand((30,'446c68'),rows[k],.0017,5)
    for i in range(5):
        t=i/4
        strand((31,'493734'),[(s*(.013+.076*t),1.571,-.273+.056*t),
           (s*(.016+.055*t),1.511,-.243+.031*t),(s*(.022+.028*t),1.405,-.23+.014*t),
           (s*(.018+.018*t),1.313,-.208+.008*t)],[.009,.014,.009,.004],8)
