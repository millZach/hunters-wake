"""Mantle's continuous nacre crown, sockets, throat and swept gill arches."""
from geometry import *
from anatomy import strand

NACRE=(29,'b6ad9d')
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
    undulate=.0016*sin(56*u+.4*sin(5*t))+.00074*sin(t*31+16*u)+.001*sin(u*112)
    crest=.0115*math.exp(-u*16.)-.0032*math.exp(-((u-.12)*41)**2)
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

def casque():
    rows=[[surface(i/8,j/40) for j in range(-40,41)] for i in range(89)]
    grid(NACRE,rows)
    # Rolled dark underside and small translucent lip disappear under the gills.
    for s in (-1,1):
        border=[r[-1 if s>0 else 0] for r in rows]
        bottom=[]
        for p in border:
            d=V((-.026*s,-.019,.018))
            bottom.append([p,p+d*.24,p+d,p+d+V((-.009*s,-.016,.029))])
        grid(OLD,bottom,s<0)
        strand(RIDGE,border,.0025,6)
        for j in range(8):
            u=.059+.115*j
            path=[]
            for i in range(42):
                v=i/41
                t=1.51+u*1.82+(8.35-u*1.2)*v
                pt=surface(t,s*(u+.017*sin(4*v+j)))
                path.append(pt+V((s*.00052*u,.0006,-.00066)))
            strand(RIDGE if j%3 else OLD,path,[.00014+.00154*sin(pi*i/41)**.62 for i in range(42)],5)
        # Recessed orbital bed. The upper ridge projects past the glassy eye.
        outer=[(.019,1.587,-.328),(.039,1.616,-.323),(.064,1.645,-.305),
               (.084,1.657,-.284),(.118,1.663,-.236),(.135,1.645,-.181)]
        cheek=[(.011,1.532,-.33),(.042,1.550,-.314),(.070,1.569,-.285),
               (.092,1.584,-.255),(.110,1.596,-.222),(.116,1.6,-.195)]
        bed=[]
        for j in range(29):
            t=j/28
            a,b=V(path_sample(outer,t*5)),V(path_sample(cheek,t*5))
            row=[]
            for i in range(17):
                v=i/16
                p=a.lerp(b,v)
                p.z+=.015*sin(v*pi)*sin(t*pi)
                row.append(V((s*p.x,p.y,p.z)))
            bed.append(row)
        grid(ROOT,bed)
        for band in range(3):
            line=[r[14-band*3]+V((s*.004*band,0,-.002)) for r in bed]
            radii=[.0013+(.008-.0019*band)*sin(j*pi/28)**.6 for j in range(29)]
            strand(OLD if band==0 else FLESH,line,radii,8)
        strand(OLD,[r[1] for r in bed],[.0006+.012*sin(pi*i/28) for i in range(29)],9)
        strand(MOUTH,[r[5] for r in bed],.0035,7)
        # Cornea and limbus. The iris is recessed behind the outer eyelids.
        eye=V((s*.065,1.623,-.301))
        ellipsoid(EYE,eye,(.021,.013,.012),28,14)
        ellipsoid((27,'80582b'),eye+V((s*.003,.001,-.011)),(.007,.006,.0028),20,10)
        ellipsoid((27,'100c09'),eye+V((s*.003,.001,-.013)),(.0024,.0054,.0014),16,8)
        ellipsoid((28,'dac6a1'),eye+V((s*.0003,.0036,-.0137)),(.0015,.0011,.0008),10,6)
        for j in (-1,1):
            lid=[]
            for k in range(17):
                t=k/16
                lid.append(eye+V((s*(t-.5)*.044,.018*(t-.5)+j*.009*sin(pi*t),
                                -.011*sin(t*pi)+.022*(t-.5))))
            strand(FLESH if j<0 else OLD,lid,[.001+.0049*sin(pi*i/16) for i in range(17)],8)
        for k in range(4):
            # The lower mandible follows the same swept line into the hood.
            path=[]
            for j in range(15):
                t=j/14
                pt=V(path_sample(cheek,t*5))
                path.append(V((s*pt.x*(1-.036*k),pt.y-.013*k+.019*k*t,pt.z+.006*k)))
            strand(OLD if k==0 else LINING if k==1 else ROOT,path,
                   [.0011+(.0084-.0008*k)*sin(i*pi/14) for i in range(15)],8)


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
