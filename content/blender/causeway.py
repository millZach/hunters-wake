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
        # Use a local sequence for the fronds. Redressing one eave must
        # not move the next cliff or a tree on the other side of the map.
        tone=(36,shore.choice(('68692c','434820','5f6336','757442')))
        rand=Random(int(start.x*7137+start.z*391+start.y*1981))
        r=rand.uniform
        phase=r(0,tau)
        swing=r(-1.,1.)
        down=r(.52,1.15)
        spine=[];rows=[]
        n=10 if height>.67 else 7
        leaf=width*r(.34,.87)
        split=height>.44 and width>.052 and (i%2 or p.x>-37.)
        for j in range(n+1):
            t=j/n
            a=phase+4.2*t
            q=start+V((.036+(.07+.063*height)*sin(t*2.71)+.037*sin(a*1.3),
                       -height*t*down,
                       .127*swing*t+.038*sin(a)))
            twist=.36*sin(a)+.54*swing
            across=V((sin(twist),0,cos(twist)))
            face=V((cos(twist),0,-sin(twist)))
            spine.append((q,across,face))
            rr=leaf*(.059+.941*sin(.236+t*2.857)**.67)*(.19 if split else 1.)
            rows.append([q+across*(k*rr)+face*(rr*(.34*(1.-abs(k))+.14*sin(a*4+k)))
                         for k in (-1,0,1)])
        fabric(tone,rows)
        if split:
            leaves=[];faces=[]
            for j in range(1,n):
                q,across,face=spine[j]
                t=j/n
                for s in (-1,1):
                    if rand.random()<.125:continue
                    base=q+V((0,.014*s,0))
                    tip=base+across*(s*width*r(.56,1.38)*(1.25-.76*t))
                    tip+=face*r(-.054,.098)-V((0,r(.029,.109),0))
                    middle=base.lerp(tip,.44)+face*.016
                    edge=V((0,r(.011,.032)*(1.-.43*t),0))
                    root=len(leaves)
                    leaves.extend((base,middle-edge,middle+face*.013,middle+edge,tip))
                    for f in ((0,1,2),(0,2,3),(1,4,2),(2,4,3)):
                        faces.append(tuple(root+k for k in (f if s<0 else reversed(f))))
            if faces:geom(tone,leaves,faces,True)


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


# Share one mesh for the lantern skin. The circular seam is split only
# in the UVs so the normals remain continuous across the silhouette.
membrane_points=[]
membrane_faces=[]
membrane_uv=[]


def chamber(rows):
    n=len(rows[0])-1
    start=len(membrane_points)
    for j,row in enumerate(rows):
        membrane_points.extend(blender(p)for p in row[:-1])
        if j==0:continue
        for k in range(n):
            a=start+(j-1)*n+k
            b=start+(j-1)*n+(k+1)%n
            membrane_faces.append((a,b,b+n,a+n))
            for s,t in ((k,j-1),(k+1,j-1),(k+1,j),(k,j)):
                membrane_uv.extend((s/n,1.-t/(len(rows)-1)))


def finish_lamps():
    ob=mesh('ROOST_membranes',membrane_points,membrane_faces,(38,'ffd991'),[True]*len(membrane_faces))
    layer=ob.data.uv_layers.new(name='Shell')
    layer.data.foreach_set('uv',membrane_uv)
    ob.data.update()
    membrane_points.clear();membrane_faces.clear();membrane_uv.clear()


def lantern(p,size,anchor=None,fan=False):
    """A translucent organ suspended from the same ribs as the gallery."""
    # Close the supporting stalk onto a real attachment, even where the
    # limestone arch angles away from the canopy at its springing point.
    seed=sin(p.x*7.13+p.y*.92+p.z*19.16)
    top=p+V((0,.015*size,0))
    if anchor is not None:
        d=anchor-top
        strand(PATINA,[anchor,anchor-d*.28+V((0,.079*size,0)),
                       top+d*.19+V((0,.042*size,0)),top],
               [.084*size,.058*size,.031*size,.032*size],7)
    else:
        top=p+V((0,-.413*size,0))
        tube(PATINA,top,top+V((0,-.18*size,0)),.035*size,9,.07*size)
    count=9 if fan else 6
    n=count*3
    phase=seed*.95
    def radial(t,a,pad=0.):
        amplitude=sin(pi*t)**.75
        r=(.022+.106*amplitude*(1.38-.97*t))*(1.-.068*cos(a*count-phase)+.031*sin(3*a))
        u=a+.142*(t-.7)*(1+seed)
        f=(1.76 if fan else 1.)*(1.-.36*t if fan else .97)
        return p+V(((r+pad)*cos(u)+.016*t*t*seed,
                    -.046-.395*t+.0054*amplitude*cos(count*a-phase),
                    (r+pad)*f*sin(u)))*size
    def lathe(mat,profile):
        fabric(mat,[[p+V((r*cos(a),h+.004*cos(a*count),r*sin(a)))*size
                     for a in [j*tau/n for j in range(n+1)]]for h,r in profile])
    lathe(SHADE,[(.042,.015),(.009,.047),(-.034,.082),(-.068,.095)])
    lathe(EDGE,[(-.025,.076),(-.038,.091),(-.049,.088)])
    lathe(PATINA,[(-.396,.054),(-.429,.05),(-.466,.021),(-.473,.002)])
    rows=[[radial(j/10,k*tau/n)for k in range(n+1)]for j in range(11)]
    chamber(rows)
    # An irregular dark keel divides the amber membrane into gores.
    for k in range(count):
        a=(k*tau+phase)/count
        angles=[a+(.074*sin(pi*j/8)*(-1 if k%2 else 1))for j in range(9)]
        path=[radial(j/8,u,.0017)for j,u in enumerate(angles)]
        strand(SHADE,path,[size*r for r in (.027,.016,.011,.008,.007,.006,.006,.008,.013)],5)
        if k%2==0:
            path=[radial(t,a+.42*t,.003)for t in (.41,.57,.68,.79)]
            strand(PATINA,path,[size*r for r in (.003,.005,.005,.003)],4)
    # The larger inhabited bays have a rain hood that flares over the lamp.
    if fan:
        hood=[]
        for t in (0,.39,.73,.92,1):
            row=[]
            for k in range(33):
                a=k*tau/32
                r=.067+.19*t
                row.append(p+size*V((r*cos(a),.034-.098*t**.62+.026*t**4+.008*t*cos(8*a),
                                     r*(1.19+.06*sin(a*7))*sin(a))))
            hood.append(row)
        fabric(PATINA,hood)
        strand(LIMB,hood[-1],size*.012,6)
        for k in range(0,32,4):
            strand(EDGE,[row[k]for row in hood],size*.008,5)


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
        if k>0 or variant%3==0:
            lantern(p,r*.74,p+V((-.112*r,.036*r,k*.109*r)))
    if variant in (0,2,4):
        # A broad lantern under the eave, visible across the flooded inlet.
        mount=rows[12][19]
        lantern(mount+V((.067*r,-.085*r,0)),1.49*r,mount,True)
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
                    anchor=row[j+4]+V((0,.16,0))
                    lantern(p,1.3 if j==0 else .84,anchor)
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
        lantern(p+V((.9,1.43,-side*.29)),.9,p+V((.26,1.51,0)))


def paver(p,length,width,height,yaw,rand,shade=False):
    # Cut and bevel the top course. Adjacent stones chip independently.
    a=length*.5;b=width*.5
    r=rand.uniform
    bevel=min(r(.023,.059),a*.28,b*.27)
    cuts=[r(.43,1.67)*bevel for _ in range(8)]
    outline=((-a+cuts[0],-b),(a-cuts[1],-b),(a,-b+cuts[2]),(a,b-cuts[3]),
             (a-cuts[4],b),(-a+cuts[5],b),(-a,b-cuts[6]),(-a,-b+cuts[7]))
    vertices=[];sides=[]
    for layer,(scale,y) in enumerate(((.957,-height),(.998,-bevel),(.93,-.004))):
        for j,(u,v) in enumerate(outline):
            x=u*scale;z=v*scale
            k=layer*8+j
            vertices.append(p+V((cos(yaw)*x-sin(yaw)*z,y+r(-.008,.008),sin(yaw)*x+cos(yaw)*z)))
            if layer:
                l=layer*8+(j+1)%8
                sides.append((k-8,k,l,l-8))
    code=(35,rand.choice(('70654e','514e45','4b493f') if shade else ('676656','726f61','817a67')))
    geom(code,vertices,sides+[tuple(range(8)),tuple(range(23,15,-1))])


def span():
    stone=Random(3417)
    # A curving, broken stone viaduct with true arches between its piers.
    def point(t,s):
        return V((-43.1+18.5*t,4.34-3.09*t+.34*sin(t*pi),center+2.13*sin(t*pi)+s*1.85))
    for i in range(43):
        t=i/42
        p=point(t,0)
        # Follow the centreline tangent. The capstones used to rotate
        # away from the bend, leaving a serrated edge above the arch.
        angle=math.atan2(2.13*pi*cos(pi*t),18.5)
        step=.444/cos(angle)
        rise=V((0,.19,0))
        base=p+rise
        if i<42:
            box(SHADE,p-V((0,.116,0)),(step+.067,.305,3.61),angle)
        if i>=40:
            for h0 in range(-2,3):
                basalt((p.x-.177,p.y-.739,p.z+h0*.747),(.545,.687,.512),414+h0*7+i*251)
        n=stone.choice((3,4,5))
        cuts=[-1.92]+[-1.92+3.84*j/n+stone.uniform(-.19,.19)for j in range(1,n)]+[1.92]
        for lo,hi in zip(cuts,cuts[1:]):
            q=base+V((-sin(angle),0,cos(angle)))*(.5*(lo+hi))
            # A little overlap on the inside edge follows the curvature.
            paver(q,step+.019,hi-lo,.338,angle,stone)
        for s in (-1,1):
            rim=point(t,s)
            h=uniform(.26,.47)
            q=base+V((-sin(angle),0,cos(angle)))*(s*1.79)
            h*=.55 if i%9 in (0,8) else 1.
            paver(q+V((0,h*.69,0)),step+.026,.358,h+.112,angle,stone,True)
            if (i*7+s*3)%13 in (1,2,5,7):
                seed=q+V((0,h*.638,0))
                local=Random(i*39+s)
                for j in range(local.randrange(5,13)):
                    a=2.4*j+local.random()
                    d=V((cos(a),0,sin(a)))
                    leaf=V((-sin(a),0,cos(a)))
                    tip=local.uniform(.111,.38)
                    lean=local.uniform(.056,.204)
                    tangle=local.random()
                    rows=[]
                    for section in range(8):
                        t=section/7
                        point_on_leaf=seed+d*(tip*t)+V((0,lean*(sin(t*2.78)+.32*t),0))
                        width=.031*sin(.15+t*2.98)**.68
                        rows.append([point_on_leaf+leaf*(k*width)+V((0,width*(.45*(1-abs(k))+
                                     .46*k*cos(t*8+tangle)),0))for k in (-1,0,1)])
                    fabric((36,local.choice(('7a7839','626328','485426','566234'))),rows)
            if i%3==1:
                hanging(rim+V((.12,0,.16*s)),.63)
            if i%11==3:
                plinth=q-rise
                track=[plinth+V((0,y,0))for y in (.012,.33,.471,.64,.829,.916,1.026)]
                strand(SILL,track,[.164,.15,.12,.106,.094,.113,.079],16)
                for a in range(7):
                    d=V((cos(tau*a/7),0,sin(tau*a/7)))
                    strand(LIMB,[pt+d*r for pt,r in zip(track,(.164,.15,.12,.106,.094,.113,.079))],
                           [.011,.018,.019,.013,.009,.007,.006],5)
                for y in (.426,.853,.911,.951):
                    tube(PATINA,plinth+V((0,y,0)),plinth+V((0,y+.023,0)),.138 if y<.55 else .118,18)
                lantern(plinth+V((0,1.34,0)),.72)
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
                    if i%8==0:
                        tube(SILL,p,p+V((.14,.372,0)),.078,8,.047)
                        lantern(p+V((.14,.64,0)),.62)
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
    finish_lamps()
