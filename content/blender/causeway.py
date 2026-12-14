"""Intertidal limestone, fluted gate, occupied cliff galleries and broken span."""
from geometry import *
from coast import fir, basalt
from anatomy import strand

LIMB=(35,'897c65')
PATINA=(35,'514e45')
SILL=(35,'696556')
BASIN=(4,'424343')
DARK=(22,'14130f')
HONEY=(38,'ffba6d')
SHADE=(37,'302b23')
MOSS=(36,'6b7035')
EDGE=(35,'a58862')
shore=Random(8728)
uniform=shore.uniform
center=6.6


def fabric(mat,rows,smooth=True):
    n=len(rows[0]); faces=[]
    for j in range(len(rows)-1):
        for i in range(n-1):
            k=n*j+i
            faces.append((k,k+1,k+1+n,k+n))
    geom(mat,[p for row in rows for p in row],faces,smooth)


def hanging(p,spread=.83):
    # Broken green curtains taper into short, irregular sprays.
    for i in range(shore.randint(4,9)):
        x=uniform(-.12,.12)
        z=uniform(-spread,spread)
        height=uniform(.17,1.6)*spread
        width=uniform(.024,.16)
        start=p+V((x,uniform(-.12,.04),z))
        rows=[]
        for j in range(6):
            t=j/5
            q=start+V((.18*sin(t*4)+.085,-height*t,.066*sin(t*8+i)))
            rows.append([q+V((.04*sin(k*2+t*7),0,k*width*(1.08-t)))for k in (-1,0,1)])
        fabric((36,shore.choice(('68692c','434820','5f6336','757442'))),rows,False)


def cliff(side):
    # Staggered fracture planes, split by two horizontal erosion bands.
    for i in range(41):
        d=4.4+i*.59
        z=center+side*d
        h=15.6-6.7*(d/28)+3.36*sin(d*.37+side)+uniform(-1.3,1.3)
        x=-48.7+1.51*cos(.6*d)+4.45*(d/27)**2
        basalt((x-2,h*.33,z),(3.87,.71*h,1.94),shore.randrange(990000))
        if i%2:
            fir(x-2.3,h-.94,z,uniform(3.63,8.35),True)
        for layer in range(3):
            y=.5+3.22*layer
            height=uniform(1.91,3.47)+.48*sin(i*1.18)
            x0=x+6.2-1.95*layer+.46*sin(i*1.7)+uniform(-.57,.55)
            if d<8:x0-=2.3
            basalt((x0,y,z),(uniform(1.62,2.63),height,uniform(.59,1.27)),shore.randrange(999000))
            if i%3==0:
                p=V((x0+1.55,y+.48*height,z))
                hanging(p,1.53)
        if i%2==0:
            basalt((x+7.63,0,z),(1.4,uniform(.51,1.7),1.2),shore.randrange(999000))
    # A tilted outcrop carrying the outer settlement wall above the high tide.
    for i in range(17):
        z=center+side*uniform(6.5,27)
        x=-37.74+uniform(-1.6,1.2)
        r=uniform(.33,1.55)
        basalt((x,.16,z),(r,uniform(.46,1.45),r*1.1),shore.randrange(999000))


def arch(x,y,z,width,height,length,soft=True):
    # A real vaulted recess with a barrel soffit and splayed stone lip.
    arc=[]
    for j in range(29):
        t=j/28*pi
        arc.append(V((x,y+height*(.32+.68*sin(t)**.82),z+width*cos(t))))
    arc=[V((x,y,z+width))]+arc+[V((x,y,z-width))]
    rows=[]
    for i in range(7):
        t=i/6
        rows.append([p+V((-length*t,-.11*t,.02*cos(t*4+j)))for j,p in enumerate(arc)])
    fabric(SHADE,rows)
    geom(DARK,rows[-1],[tuple(range(len(arc)))])
    for j,row in enumerate(rows):
        if j%2==0:strand(LIMB if j==0 else PATINA,row,.059*width if j else .106*width,7)
    if soft:
        strand(HONEY,[p+V((-.17,.013,0)) for p in arc[7:-7]],.026*width,5)
    for s in (-1,1):
        p=V((x+.03,y,z+width*s))
        tube(PATINA,p,p+V((0,.38*height,0)),width*.158,9,width*.1)


def lantern(p,size):
    top=p+V((0,.12*size,0))
    bottom=p+V((0,-.45*size,0))
    tube(PATINA,top,p,size*.029,7)
    tube(LIMB,p,p+V((0,-.09*size,0)),size*.18,9,.116*size)
    tube(HONEY,p+V((0,-.08*size,0)),bottom,size*.086,10,.064*size)
    tube(PATINA,bottom,bottom+V((0,-.053*size,0)),.104*size,8,.036*size)


def terrace(x,y,z,r,variant):
    # Shell fans grow out of the wall. Each cantilever has a gallery below it.
    for i in range(5):
        d=(i-2)*r*.48
        y0=y-uniform(.41,.86)*r
        basalt((x-.42*r,y0,z+d),(.78*r,y-y0+.24*r,.62*r),shore.randrange(999000))
    rows=[]
    for i in range(16):
        t=i/15
        row=[]
        for j in range(38):
            a=(j/37-.5)*pi*1.31
            u=(.21+1.21*t)*(1+.024*cos(16*a))
            h=y+r*(1.76-.93*t+.236*t**5+.076*sin(a*5.1+variant)+.023*sin(26*a))
            p=V((x+r*(-.41+u*cos(a)),h,z+1.07*r*u*sin(a)))
            row.append(p)
        rows.append(row)
    fabric(PATINA,rows)
    for j in range(0,38,3):
        strand(SILL,[row[j]for row in rows],.018*r,6)
    strand(LIMB,rows[-1],.039*r,7)
    strand(SHADE,[pt-V((0,.086*r,0))for pt in rows[-1]],.064*r,7)
    arch(x+.15*r,y,z,.73*r,1.19*r,r*1.6,variant%3!=1)
    for k in (-1,1):
        p=V((x+.21*r,y+.72*r,z+.645*r*k))
        if k>0 or variant%3==0:lantern(p,r*.66)
    for j in range(2,37,6):
        if j%4==2 or variant%3==0:hanging(rows[-1][j],r*.54)
    pts=[V((x+.78*r*cos(a*.112),y,z+1.27*r*sin(a*.112)))for a in range(-15,16)]
    strand(SILL,pts,.114*r,8)
    for k in range(0,29,6):
        hanging(pts[k],.69*r)
    for j in range(3):
        p=V((x+r*.37,y-.11*r,z+(j-1)*r*.8))
        tube(SILL,p,p+V((-1.22*r,-2.16*r,.15*r)),.21*r,8,.13*r)

def gate(side):
    def shell(t,u):
        y=4.03+15.81*t+.38*sin(7.8*t)*u
        gap=(3.86-.14*t+.26*sin(t*5))*(1.-t**2.1)+.12*t+.25*t**18
        flare=(4.85+1.31*sin(3*pi*t))*(1-t**2.71)
        z=center+side*(gap+u*flare)
        x=-39.18+.76*sin(t*5.55)-(u**1.46)*4.24+1.44*sin(pi*u)*(1-t*t)
        x+=.2*sin(10*pi*u+.67*pi*t)*(1.-.87*t)+.08*sin(37*u+7*t)
        return V((x,y,z))
    # Eight overlapping flutes sweep toward the split crown. Varying the
    # reveal keeps thin lines legible from both shores.
    for k in range(8):
        rows=[]
        for j in range(16):
            v=j/15
            row=[]
            for i in range(34):
                u=i/33
                t=max(0.,min(1.,(k+v*1.24-.034+.94*u+.18*sin(pi*u))/8.82))
                p=shell(t,u)
                p.x+=(.62*(1-v)**2+.027*sin(59*u))*(1.-t*t)
                p.y+=.061*cos(35*u+k)+.026*sin(87*u)
                p.z+=.096*side*(1-v)
                row.append(p)
            rows.append(row)
        fabric((35,('645c4d','565347','736653')[k%3]),rows)
        strand(PATINA,[p-V((.09,.05,0)) for p in rows[0]],.153,8)
        strand(LIMB,rows[0],.097,7)
        strand(SILL,rows[1],.037,6)
        for j in range(1,34,4):
            strand(PATINA,[row[j]for row in rows],.032,5)
        if k<6:
            for j in range(11,33,8):
                hanging(rows[0][j],.61)
    rows=[]
    for j in range(27):
        t=j/26
        row=[]
        for k in range(51):
            a=k/50
            p=shell(a,0)
            p.x-=15.45*t
            p.z=center+(p.z-center)*(1.-.62*t)+.105*side*sin(14*pi*t)-.515*side*t**.55*a**7
            p.y=4.+(p.y-4.)*(1.-.5*t)
            row.append(p)
        rows.append(row)
    fabric(SHADE,rows)
    for i in (0,1,3,6,10,14,19,24):
        row=rows[i]
        strand((35,'76664c') if i<6 else PATINA,row,.144 if i else .278,9)
        if i in (1,3,6,10,14,19):
            for j in range(0,10,4):
                if j==0 or i==1:
                    p=row[j]+V((0,1.4,-side*.32))
                    lantern(p,1.3 if j==0 else .84)
        if i<3:
            strand((35,'aa8e63'),[p+V((.12,.0,-side*.068))for p in row],.049,6)
    # Natural sockets into the limestone bank. Keep the entry itself clear.
    for j in range(15):
        p=shell(j/17,1.)
        basalt(p+V((-3.42,-1.8,side*1.8)),(3.91,3.22,2.),shore.randrange(999000))
    for j in range(4):
        z=center+side*(.84+.56*j)
        p=V((-54.3,4.8,z))
        tube(LIMB,p,p+V((.93,5.41,0)),.201,11,.051)
        lantern(p+V((.9,1.43,-side*.29)),.9)


def span():
    # A curving, broken stone viaduct with true arches between its piers.
    def point(t,s):
        return V((-43.1+18.5*t,4.34-3.09*t+.34*sin(t*pi),center+2.13*sin(t*pi)+s*1.85))
    for i in range(43):
        t=i/42
        p=point(t,0)
        box(SILL,p,(.52,.38,3.82),-.31*cos(pi*t))
        for s in (-1,1):
            rim=point(t,s)
            h=uniform(.26,.47)
            box(PATINA,rim+V((0,h*.45,0)),(.57,h,.35),-.31*cos(pi*t))
            if i%3==1:
                hanging(rim+V((.12,0,.16*s)),.63)
            if i%11==3:
                tube(LIMB,rim,rim+V((0,1.05,0)),.16,10,.096)
                lantern(rim+V((0,1.34,0)),.72)
    for s in (-1,1):
        for i in range(3):
            a=i/3
            p=point(a,s)
            tube(PATINA,p,p+V((0,-p.y-1,.18*s)),.37,10,.81)
            rows=[]
            for j in range(19):
                t=j/18
                u=a+t/3
                top=point(u,s)
                bottom=top-V((0,.61+(1.-sin(pi*t)**.62)*(1.16+top.y*.54),0))
                rows.append([top,bottom])
            fabric(PATINA,rows)
            strand(SILL,[r[-1]for r in rows],.176,8)
    for i in range(21):
        p=point(.84+.16*i/20,uniform(-1.14,1.14))
        basalt((p.x+.73,-.38,p.z),(.9,uniform(.65,1.67),.83),shore.randrange(999000))


def causeway():
    set_group('ROOST')
    for side in (-1,1):
        cliff(side)
        gate(side)
        # A rising processional walk separates the recessed inhabited tiers.
        for layer in range(2):
            path=[]
            for i in range(34):
                t=i/33
                p=V((-38.97-2.2*layer+1.11*sin(8*t+side),4.16+3.57*layer+2.03*t,
                     center+side*(3.7+16.37*t)))
                path.append(p)
                if i:
                    beam(SILL,path[-2],p,.29,1.08)
                if i%4==0:
                    tube(PATINA,p,p+V((-1.31,-2.41,0)),.23,7,.092)
                    hanging(p+V((.24,0,0)),.84)
                    if i%8==0:lantern(p+V((.14,.64,0)),.62)
            strand(LIMB,[p+V((.46,.19,0))for p in path],.086,6)
        for i,(d,y,r) in enumerate(((8.32,3.84,2.01),(13.46,4.78,2.35),(18.3,4.68,2.05),
                (6.94,8.17,1.54),(11.4,8.74,1.92),(16.21,9.76,1.68),(14.3,12.86,1.5))):
            x=-38.41-1.68*(y>7)-2.15*(y>11)+uniform(-.55,.55)
            terrace(x,y+uniform(-.46,.42),center+side*(d+uniform(-.61,.57)),r,i)
    # A narrowing inner sanctum replaces an abrupt rectangular back wall.
    tube(DARK,(-56,7.6,center),(-55,7.6,center),8.6,29,8.23)
    box(SHADE,(-49,3.91,center),(15.,.62,7.55))
    for i in range(16):
        t=i/15
        box(PATINA,(-43.-t*10.15,4.17+t*.73,center),(.77,.38,4.67-t*1.56))
    arch(-52,4.77,center,1.39,5.16,3.76,False)
    span()
