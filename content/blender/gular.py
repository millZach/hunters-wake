"""Mantle's sternum, mobile throat and the side fans of the rib cage."""
from geometry import *
from anatomy import strand
from casque import path_sample,grid
from sinew import tissue,wrap,weight
from shell import recess

CHEST=[
    (.743,0,.063,.115,.106),(.839,0,.075,.196,.144),(.929,0,.078,.174,.135),
    (1.015,0,.057,.149,.124),(1.107,0,.027,.146,.134),(1.194,0,-.005,.174,.141),
    (1.285,0,-.031,.211,.163),(1.367,0,-.031,.231,.163),(1.43,0,-.027,.229,.148),
    (1.477,0,-.025,.202,.128),(1.503,0,-.027,.151,.119),(1.565,0,-.068,.111,.114),
    (1.631,0,-.111,.099,.121),(1.693,0,-.123,.075,.094)]
MUSCLE=[(1.401,.113,.0,.062,-.005,.02),(1.205,.216,pi,.11,-.014,.05)]
for side in (-1,1):
    MUSCLE.extend([(1.354,.086,side*.419,.334,.025,side*.092),
                   (1.29,.169,side*1.96,.56,.027,.041),
                   (1.4,.119,pi+.65*side,.517,.029,-side*.159),
                   (1.23,.188,side*.498,.19,-.009,.09),
                   (1.119,.153,side*.707,.258,.013,side*.43),
                   (1.49,.14,side*.148,.119,.012,side*.069)])
    for i in range(4):
        MUSCLE.append((1.253-.068*i,.034,.213*side,.189,.0125,-side*.058))

def trunk_site(a,y):
    p=tissue(a,y,CHEST,MUSCLE,1)
    # Compressed folds about the narrowest part of the waist.
    p.z-=.0027*weight((y-1.045)/.16)*cos(116*y+.69*sin(6*a)-1.41*cos(3*a))
    return p


def trunk():
    wrap(trunk_site,CHEST,84,94)
    # The two lateral tendon beds converge in a single, ridged gular pouch.
    # Feather it into the sternum, instead of terminating with a cut edge.
    set_group("ALI_gular")
    rows=[]
    guides=[(1.321,.006,-.203),(1.366,.036,-.211),(1.411,.062,-.214),
            (1.476,.079,-.218),(1.523,.091,-.234),(1.557,.095,-.265),
            (1.581,.095,-.294),(1.619,.095,-.308),(1.649,.077,-.304)]
    for k in range(81):
        t=k/80
        y,w,z=path_sample(guides,t*8)
        row=[]
        for j in range(-32,33):
            u=j/32
            a=abs(u)
            f=sin(pi*t)**.53
            ridge=.0022*sin(23*u+3.1*t)+.0012*sin(44*u-3*t)+.0012*sin(81*u+2*t)
            pleat=(.0046*sin(275*y-7.7*a+1.28*sin(38*y))+.0026*sin(508*y-17*a))
            notch=.013*weight(u/.061)
            depth=z+(.066+.071*t)*a**1.81+f*(ridge+pleat*(1-a)**2+notch)
            row.append(V((u*w,y+.038*a**1.67*f,depth)))
        rows.append(row)
    grid((31,'704233'),rows,True)
    # Roll the throat wall into the neck on each side. A cut edge here
    # showed daylight behind the pouch as soon as the head turned.
    for side in (-1,1):
        seam=[]
        for k,row in enumerate(rows):
            rim=row[0 if side<0 else -1]
            t=k/80
            seat=trunk_site(side*(.39+.82*t),min(1.662,rim.y))
            seat.x*=.67
            seat.z+=.051
            fold=[]
            for i in range(15):
                u=i/14
                p=rim.lerp(seat,u)
                shape=sin(pi*u)*sin(pi*t)**.51
                p.x+=side*shape*(.016+.0037*sin(11*u+8*t))
                p.z+=shape*(-.009+.0031*sin(26*u+2*t)+.0017*cos(47*u-7*t))
                p.y-=.019*shape
                fold.append(p)
            seam.append(fold)
        grid((31,'533531'),seam,side>0)
        for i in (2,6,10):
            strand((31,'744535'),[r[i]for r in seam],
                   [.00009+.0024*sin(k*pi/80)**.84 for k in range(81)],7)
    for j in (-1,1):
        for i in range(4):
            k=32+j*(6+6*i)
            strand((31,'55332b' if i in (0,2) else '784633'),[r[k]for r in rows],
               [.00009+(.0022+.00128*i)*sin(k*pi/80)**.77 for k in range(81)],7)
    for j in range(13):
        k=16+4*j
        path=[rows[min(80,k+int(.044*n*n))][32+n]for n in range(-13,14)]
        strand((31,'633a2e'),path,[.00022+.00081*sin(i*pi/26)for i in range(27)],5)
    set_group('ALI_body')


def lamellae(s):
    """Concentric pleats sharing the same hilum under the arm."""
    rng=Random(5700+s)
    n=57;m=43
    rows=[];fs=[];tears=set()
    for _ in range(29):
        i=rng.randrange(2,n-1)
        j=rng.randrange(m-7,m)
        tears.add((i,j))
    for j in range(m):
        v=j/(m-1);row=[]
        for i in range(n):
            t=i/(n-1)
            bay=sin(pi*(i%8)/8)
            spread=sin(pi*v)
            y=1.447-.038*t-.083*v-.212*t*v-.052*t*t*v
            y+=.023*spread+.015*cos(pi*t)-.027*sin(pi*t*v)
            # The low rays sweep down and out from the upper ribs. At their
            # tips individual pleats part from the side of the torso.
            a=(1-v)*(1.218+.834*t)+v*(.163+1.086*t-.097*sin(pi*t))
            y+=.038*(bay-.5)*v**3+.0031*sin(64*t+2*v)+.005*sin(26*t+s)
            height=.009+.024*spread+.045*v*t+.018*v*sin(pi*t)
            height+=.0062*cos(t*14*pi)*(.34+.66*v)+.003*cos(t*30*pi+1.87*v)
            p=trunk_site(a*s,y)
            p+=V((s*sin(a),0,-cos(a)))*height
            p.z-=.066*v*t+.009*spread
            row.append(p)
            if i and j and (i,j) not in tears:
                k=(j-1)*n+i
                fs.append((k-1,k,k+n,k+n-1))
        rows.append(row)
    geom((30,'355452'),[p for r in rows for p in r],fs,True)
    for i,j in sorted(tears):
        recess([rows[j-1][i-1],rows[j-1][i],rows[j][i],rows[j][i-1]],rng,True)
    for k in range(0,n,8):
        path=[r[k]for r in rows]
        span=rng.uniform(.012,.041)
        tip=path[-1]+V((s*.003,-span,-.004))
        if k<=24:tip=path[-1]
        strand((30,'796149'),path,[.00067+.0056*(1-i/m)**.83 for i in range(m)],8)
        if k>24:
            strand((30,'974933'),path[-5:]+[tip],[.0027,.0029,.003,.0029,.0021,.00022],7)
        if k+6>=n:break
        for h in (2,4,6):
            strand((30,'435d54' if h==4 else '4d5141'),[r[k+h]for r in rows[5:]],.00093,4)
    edge=rows[-1]
    strand((30,'83462f'),edge,[.0006+.002*(i/(n-1))**.39 for i in range(n)],5)
