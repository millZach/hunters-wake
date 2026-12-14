"""Mantle. Layered shell growth, gill fans, leathery joints and woven harness."""
import geometry
from geometry import *
from anatomy import strand
from casque import path_sample,grid,surface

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

def recess(corners,rand,membrane=False):
    """Inset a chipped, curved oval into a worn quadrilateral."""
    a,b,c,d=corners
    w=min((a-b).length,(d-c).length)
    h=min((a-d).length,(b-c).length)
    r=min(w,h)*rand.uniform(.25,.46)
    if r<.0006:return grid(RIM if membrane else OLD,[[a,b],[d,c]])
    x=rand.uniform(.462,.535);y=rand.uniform(.432,.565)
    width=min(.421,1.08*r/w);height=min(.412,r/h)
    points=list(corners);faces=[]
    count=12
    for i in range(count):
        angle=tau*i/count+pi*1.25
        p=x+width*cos(angle)*rand.uniform(.87,1.13)
        q=y+height*sin(angle)*rand.uniform(.87,1.13)
        points.append(a.lerp(b,p).lerp(d.lerp(c,p),q))
    for j in range(4):
        ring=[4+(j*3+i)%count for i in range(4)]
        t=(j+1)%4
        faces.extend(((j,ring[1],ring[0]),(j,t,ring[1]),
                      (t,ring[2],ring[1]),(t,ring[3],ring[2])))
    geom(RIM if membrane else OLD,points,faces,True)
    # Return a single bevel into each aperture. A full tube repeated
    # around every pore spent most of its triangles hidden in the plate.
    ring=points[4:]
    center=sum(ring,V((0.,0.,0.)))/count
    inward=(b-a).cross(d-a).normalized()*min(.0013,r*.34)
    bevel=[v.lerp(center,.186 if membrane else .224)-inward for v in ring]
    lip=[(i,(i+1)%count,count+(i+1)%count,count+i)for i in range(count)]
    geom(RIM if membrane else EDGE,ring+bevel,lip,True)


def shell_leaf(site,side,seed,large):
    # Grow each shell layer radially. A few eroded cells near the lip open
    # into the dark surface below. Rim the openings with fresh nacre.
    n,m=(97,34) if large else (49,24)
    rand=Random(16337+seed*70+side)
    scars=[]
    for k in range(38 if large else 6):
        i=rand.uniform(2,n-2)
        scars.append((i,rand.uniform(m-5.78,m-1.03),rand.uniform(.48,1.73),rand.uniform(.46,1.92)))
    rows=[];uv=[];pores=[]
    holes=set();openings=set()
    if large:
        # Holes of different ages. Each spans a patch of the lip instead
        # of following the spacing of the surface grid.
        for j in range(31):
            rx,ry=rand.choice(((1,2),(1,2),(2,3),(1,3))) if j<8 else (1,1)
            x=rand.randrange(1,n-1-2*rx)
            y=m-2-ry*2-int(rand.random()**1.97*6)
            cells={(i,k) for i in range(x+1,x+2*rx+1) for k in range(y+1,y+2*ry+1)}
            if cells & openings:continue
            pores.append((x,y,rx,ry,rand.uniform(0,tau)))
            openings.update(cells)
    for j in range(m):
        u=j/(m-1);row=[]
        for i in range(n):
            v=i/(n-1)*2-1
            wave=cos(12.7*v+.58*sin(12*v)+seed)+.56*sin(29*v-seed*2)+.43*cos(57*v+seed)
            lip=.048*wave+.022*sin(43*v+seed)+.023*sin(66*v+2*seed)+rand.uniform(-.012,.012)
            # Growth follows each plate from its own root, including
            # the ripples in its outer edge. Preserve that coordinate for
            # the finer mineral bands in the renderer.
            band=.736*u+.148*v*v+.019*wave+.009*sin(19*v+4*u)+.025*cos(seed)
            stria=.00081*cos(tau*6*band)+.00093*cos(73*v+u+seed)
            uv.append((.52+.465*v,.12+.84*band))
            p=site(v,u+lip*u**7,stria+.0012*wave*u)
            row.append(p)
            if not i or not j or (i,j) in openings:continue
            if j>=m-7 and any(((i-a)/w)**2+((j-b)/h)**2<1 for a,b,w,h in scars):
                holes.add((i,j))
        rows.append(row)
    # Relax the outer crest without blurring the fluted surface beneath it.
    for j in (m-2,m-1):
        edge=rows[j]
        rows[j]=[edge[0]]+[edge[i]*.56+.22*(edge[i-1]+edge[i+1]) for i in range(1,n-1)]+[edge[-1]]
    mineral=(29,['a19285','b1a392','a49689','b5ab9e'][seed%4])
    lace(rows,pores,side if seed<12 else -side,mineral,uv,holes)
    # Hairline crystalline growth bands, worn away on alternating sectors.
    for j in (m-1,m-3,m-5):
        start=0
        for i in range(1,n+1):
            if i==n or (j<m-1 and (sin(i*.33+j+seed)>.52 or (i,j) in openings)):
                if i-start>=2:
                    strand(EDGE if j==m-1 else OLD,rows[j][start:i],
                           .00104 if j==m-1 and large else .00059,5)
                start=i
    for i,j in sorted(holes):
        p,q,r,t=rows[j-1][i-1],rows[j-1][i],rows[j][i],rows[j][i-1]
        recess([p,q,r,t],rand)
    for k in range(7 if large else 4):
        i=rand.randrange(3,n-3)
        j=rand.randrange(2,9)
        # Fractures branch across the growth direction in shorter segments.
        # A long radial line would read as a joint between manufactured panels.
        line=[]
        for h,row in enumerate(rows[j:min(j+9+k,m-3)]):
            u=.27+.24*sin(2.18*h+seed+k)
            line.append(row[i].lerp(row[i+1],u))
        if len(line)<3:continue
        strand(EDGE if k%2 else OLD,line,[.000071+.00037*sin(pi*x/(len(line)-1))for x in range(len(line))],4)

    if large:
        for i in range(5,n-4):
            if (i,m-1) in holes:continue
            p=rows[-1][i]
            if p.y<min(rows[-1][i-1].y,rows[-1][i+1].y) and rand.random()<.67:
                bead((55,'95816c'),p,rand.uniform(.00115,.00264),rand.uniform(.0031,.0074))


def shoulder(s,layer,skin):
    """A growing lip over the actual deltoid. The leading edge is inset,
    the free edge stands proud of the next row, even through a reach."""
    def site(v,u,worn):
        a=1.556+v*(1.86+.093*layer)+.103*sin(pi*u)
        y=1.525-layer*.062-u*(.079+.008*layer-.016*v*v)
        y+=.009*sin(pi*u)-.032*abs(sin(a-pi*.5))**2+.004*sin(8*v+layer)
        y-=.012*sin(a)*(1.+.44*layer)*u**2
        skin_y=min(1.474,y)
        p=skin(a,skin_y)
        # The uppermost crown grows from the clavicle, above the shoulder.
        p.y=y+worn
        d=max(0.,min(1.,(y-1.473)/.072))
        outward=V((s*sin(a),0,-cos(a)))
        flare=.0011+.044*u**1.37+.007*layer+.005*sin(a*3.17+layer*.89)*u+worn
        p+=outward*(flare+.017*d)
        p.x-=s*(.036*d+.031*max(0.,1.-u)**1.76)
        return p
    shell_leaf(site,s,layer,True)


def ulnar(s,layer,skin):
    def site(v,u,worn):
        a=1.448+v*1.427+.171*u-.032*layer
        y=1.07-.081*layer-u*(.113-layer*.003-.033*v*v)+.017*sin(pi*u)
        y+=.007*sin(v*6+.81*layer)+.024*v
        p=skin(a,y)
        p.y+=worn-.009*u*(1.-v*v)
        # Roll each free edge outward, then pull the following root back
        # toward the forearm. Keep the stack visible in profile.
        flare=-.002+.035*u**1.42+.0058*sin(pi*u)+worn
        return p+V((s*sin(a),0,-cos(a)))*flare
    shell_leaf(site,s,layer+7,False)


def backplate(s,k):
    def site(v,u,worn):
        a=v*.5+.5
        x=.013+.197*a+.042*u*a-.029*k*a
        x+=.012*sin(pi*u)+.011*(a-.5)*u
        y=1.561-.068*k-.113*u+.047*abs(v)**1.65-.055*a
        z=.116+.075*u+.031*sin(pi*u)+.016*k*.28-.071*a*a+.014*(1-v*v)
        return V((s*(x+worn),y+worn,z+worn+.0021*cos(v*19+k)))
    shell_leaf(site,s,k+12,True)


def mantle_arm(s):
    from sinew import forelimb
    from palms import grasp
    skin=forelimb(s)
    for i in range(3):shoulder(s,i,skin)
    for i in range(4):ulnar(s,i,skin)
    grasp(s)


def toe(s,knots):
    """Variable elliptical sections around the joint line, closed by the nail."""
    def mirror(p):
        return V((s*p[0],p[1],p[2]))
    count=len(knots)-1
    pts=[path_sample(knots,i/6)for i in range(count*6+1)]
    line=[mirror(k)for k in pts]
    radii=[p[3] for p in pts]
    strand((31,'494046'),line,radii,13)
    # Bring the pads together around the bone. Only the dorsal half has
    # a hard nail. The end slopes down to a blunt point on the ground.
    d=(line[-1]-line[-3]).normalized()
    norm=V((0,1,0))
    norm=(norm-d*norm.dot(d)).normalized()
    side=norm.cross(d).normalized()
    r=radii[-1]
    tip=line[-1]+d*.034+norm*.004
    tip.y=.009
    cap=[];pad=[]
    for j in range(12):
        u=j/11
        center=line[-3].lerp(tip,u)
        scale=.85+.18*sin(1.3*pi*u)-.52*u**2
        center+=norm*r*(.27*sin(pi*u)+.29)
        nails=[];inside=[]
        for k in range(18):
            v=pi*(k/17-.5)
            width=r*.969*scale
            p=center+side*(width*sin(v))
            p.y=max(.003,p.y)
            nails.append(p+norm*r*cos(v)*scale*(.86+.038*cos(12*v)))
            q=p-norm*r*cos(v)*scale*.87
            q.y=max(.002,q.y)
            inside.append(q)
        cap.append(nails);pad.append(inside)
    grid((29,'826344'),cap)
    grid((31,'5e4638'),pad,True)
    grid((29,'5d4939'),[cap[-1],pad[-1]])
    strand((31,'4d352d'),cap[1],.00132,5)
    for k in range(1,count):
        p=line[k*6]
        r=radii[k*6]
        ellipsoid((31,'504343'),p,(r*1.018,r*1.041,r*1.073),12,8)
        # The folds wrap across each joint rather than intersecting the fingers.
        tangent=(line[k*6+1]-line[k*6-1]).normalized()
        ext=V((0,1,0))
        ext=(ext-ext.dot(tangent)*tangent).normalized()
        cross=ext.cross(tangent).normalized()
        for j in (-1,0,1):
            path=[]
            for i in range(10):
                a=(i-4.5)*.237
                radius=r*(1.046 if j==0 else 1.013)
                path.append(p+tangent*(.33*r*j)+radius*(ext*cos(a)+cross*sin(a)))
            strand((31,'3e342e' if j else '50413b'),path,.00096,5)


def soles(s):
    # The inner toe meets the ground slightly ahead of the three outer toes.
    # Knuckle widths overlap only at their bases.
    ellipsoid((31,'46373a'),(s*.221,.055,-.041),(.084,.051,.109),26,15)
    for j in range(4):
        t=j-1.5
        off=(.048,0.,.026,.087)[j]
        base=.204+.014*j
        toe(s,[(base+.011*t,.127,.019,.023),
                 (base+.021*t,.076,-.059+.32*off,.033),
                 (base+.039*t,.048,-.132+.83*off,.031),
                 (base+.054*t,.033,-.193+off,.026),
                 (base+.067*t,.025,-.226+off,.0215)])
        for k in (-1,1):
            stride=[(s*(.193+.019*t),.231,.102),
                    (s*(.218+.022*t),.122,.003),
                    (s*(base+.021*t+k*.009),.097,-.042+.3*off),
                    (s*(base+.039*t+k*.008),.076,-.118+.74*off)]
            strand((31,'67524a' if k>0 else '4c3f3c'),stride,[.0024,.0087,.0094,.0007])


def lace(rows,pores,s,material=GILL,growth=None,pits=()):
    """Preserve the continuous ribs and growth lines around a worn opening."""
    n=len(rows[0]);m=len(rows)
    points=[blender(p)for row in rows for p in row]
    coords=[(i,j) for j in range(m)for i in range(n)]
    missing={(i-1,j-1) for i,j in pits};faces=[]

    def surface_at(x,y):
        i,j=int(x),int(y)
        u=x-i;v=y-j
        a=rows[j][i].lerp(rows[j][i+1],u)
        b=rows[j+1][i].lerp(rows[j+1][i+1],u)
        return a.lerp(b,v)

    for x,y,rx,ry,phase in pores:
        w,h=2*rx,2*ry
        missing.update((i,j)for j in range(y,y+h)for i in range(x,x+w))
        # Join a rectangular patch of the existing web to a distorted
        # ellipse. Preserve the same continuous UVs on both sides of a pore.
        outline=[(x+i,y)for i in range(w)]+[(x+w,y+j)for j in range(h)]
        outline+=[(x+w-i,y+h)for i in range(w)]+[(x,y+h-j)for j in range(h)]
        outer=[j*n+i for i,j in outline]
        ring=[];rim=[]
        stretch=(.651 if growth else .523)+.131*cos(phase)
        for i,j in outline:
            a=math.atan2((j-y-ry)/ry,(i-x-rx)/rx)
            r=stretch+.087*sin(3*a+phase)+.044*cos(5*a-2*phase)
            u=x+rx*(1.+r*cos(a))
            v=y+ry*(1.+.966*r*sin(a))
            p=surface_at(u,v)
            coords.append((u,v));ring.append(len(points));points.append(blender(p))
            rim.append(p)
        for i in range(len(ring)):
            faces.append((outer[i-1],outer[i],ring[i],ring[i-1]))
        if growth or rx+ry>=3:
            strand(EDGE if growth else (30,'a46243'),rim+[rim[0]],.00057 if growth else .00036,5)

    for j in range(m-1):
        for i in range(n-1):
            if (i,j) in missing:continue
            k=j*n+i
            faces.append((k,k+1,k+1+n,k+n))
    # Interior samples of the openings no longer belong to the skin.
    used=sorted({i for face in faces for i in face})
    remap={i:j for j,i in enumerate(used)}
    coords=[coords[i]for i in used]
    faces=[tuple(remap[i]for i in (reversed(face) if s<0 else face))for face in faces]
    label=f'{geometry.prefix}_29_Scutum' if growth else 'ALI_cape_30_Lamella'
    ob=mesh(label,[points[i]for i in used],faces,material,[True]*len(faces))
    uv=ob.data.uv_layers.new(name='Growth' if growth else 'Rays')
    def mapping(x,y):
        if not growth:return (.04+.94*x/(n-1),1.-y/(m-1))
        i,j=min(n-2,int(x)),min(m-2,int(y))
        u,v=x-i,y-j
        first=j*n+i
        a,b=growth[first:first+2];c,d=growth[first+n:first+n+2]
        def at(k):
            return ((1-u)*a[k]+u*b[k])*(1-v)+((1-u)*c[k]+u*d[k])*v
        return (at(0),1.-at(1))
    mapped=[mapping(*p) for p in coords]
    for loop in ob.data.loops:
        uv.data[loop.index].uv=mapped[loop.vertex_index]


def fan(s):
    # The cartilage rays emerge from the brow and fan out over the
    # shoulder. Each has its own length and supports a curved free edge.
    step=14
    m,n=48,14*step+1
    rows=[];rand=Random(618130+s)
    wear=Random(182+s)
    pores=[];occupied=set()
    for bay in range(14):
        # Clusters of perforations follow the soft portions of the margin.
        # Leave a strip of intact film at the seam and around each rib.
        for j in range(32):
            rx,ry=wear.choice(((2,2),(2,2),(2,1)))if j<1 else (1,1)
            x=bay*step+wear.randrange(1,step-2*rx)
            y=m-2-ry*2-int(wear.random()**2.1*6)
            cells={(u,v)for u in range(x,x+2*rx)for v in range(y,y+2*ry)}
            if cells&occupied:continue
            pores.append((x,y,rx,ry,wear.uniform(0,tau)))
            occupied.update((u,v)for u in range(x-1,x+2*rx+1)for v in range(y-1,y+2*ry+1))
    lengths=[.012*sin(2.14*j+.82*s)+.0093*cos(j*3.1-.6*s)for j in range(15)]
    tension=[wear.uniform(.009,.026)for j in range(15)]
    for j in range(m):
        u=j/(m-1);row=[]
        for i in range(n):
            t=i/(n-1)
            a=(i%step)/step
            bay=i//step
            # Adjacent rays diverge at different angles. A single common
            # parameter keeps the structure and vessel paths continuous.
            t+=.0081*sin(t*22+.71*s)*sin(t*pi)
            arch=sin(pi*t)**.91
            # Each ray starts on the orbital keel. The outer rays bridge
            # the shoulder with a single slope, ending in independent tips.
            start=surface(3.42+7.18*t,.951*s)+V((-.0031*s,-.004,.0018))
            # The leading edge drapes toward the breastbone. Broader rays
            # lift over the shoulder and curl behind it at the rear.
            front=(1.-t)**4
            endX=.103+.263*arch+.016*sin(t*8.)+.023*t
            endX+=.013*sin(9.7*t+1.8*s)+.006*sin(19*t-1.116*s)
            endY=1.323+.144*arch+.084*t+.012*sin(t*12+.97*s)-.031*front
            endZ=-.321+.61*t+.014*sin(t*8+.812*s)-.012*front
            # A curved film between two rays. Tips finish in a small rounded
            # thickening, with just a few exposed ends extending past it.
            fraction=(sqrt(.021+4*a*(1-a))-.145)*1.155
            taut=tension[bay]*fraction*u**3
            endY+=taut+lengths[bay]*(1-a)+lengths[min(14,bay+1)]*a
            endY+=.0014*sin(251*t+3*s)+.0018*cos(146*t-2*s)
            endZ+=.41*taut*cos(pi*t)
            endX-=(.26+.13*cos(11*t))*taut
            phase=cos(tau*a+.12*sin(6*u+14*t))
            billow=sin(pi*u)
            flow=cos(2.1*pi*t+1.2*s)
            x=abs(start.x)+(endX-abs(start.x))*u
            x+=(-.012*arch+.0041*phase+.016*flow-.012*front)*billow
            x+=.0037*sin(46*t+u*9)*u
            y=start.y*(1-u)+endY*u+.0038*phase*billow
            y+=(.0091*sin(5*u+4*t)-.004*arch)*billow
            z=start.z*(1-u)+endZ*u+.0022*sin(tau*a)*billow
            z+=(-.011*cos(t*pi)+.0131*flow+.031*front)*billow
            # Gravity draws each unsupported end down. A gentle twist
            # uncouples the two sides without pinching neighbouring rays.
            fold=u**3*math.cos(pi*t)
            x-=.009*fold*(.62+.38*sin(t*20+1.492*s))
            y-=.009*fold
            z-=.016*fold*cos(.8*s+8*t)
            p=V((s*x,y,z))
            # Turn the first cartilage ribs out of the brow, over the ear
            # and down into the free web. Here the direction of growth is
            # nearly tangential to the shell rather than perpendicular.
            if u<.846:
                crest=min(1.,max(0.,(u+.031)/.877))
                crest=crest*crest*(3.-2.*crest)
                root_t=3.76+t*6.77+.061*sin(17*t)
                meridian=s*(.792+.081*t+.035*cos(t*12)+.031*sin(t*19+.56*s)-.057*phase)
                sut=surface(root_t,meridian)
                along=surface(root_t+.013,meridian)-surface(root_t-.013,meridian)
                across=surface(root_t,meridian+.011)-surface(root_t,meridian-.011)
                r=along.cross(across).normalized()
                if r.dot(sut-V((0,1.637,-.132)))<0:r=-r
                bud=sut-r*(.0046-.0021*phase)
                # The front rays turn around the outside of the lens. The
                # leading one emerges from below the jaw, behind the rim.
                cheek=V((s*(.071+.028*sin(t*9.)),1.58+.54*t,-.247+.184*t))
                throat=1.-min(1.,t/.259)
                throat=throat*throat*(3.-2.*throat)
                bud=bud.lerp(cheek,throat)
                r=r.lerp(V((.77*s,.26,-.412)),throat).normalized()
                arch_height=(.014+.018*sin(t*pi)**.58+.0036*sin(t*21+.7*s))*sin(pi*min(1.,u/.779))
                between=(.0051+.0038*phase)*sin(min(1.,u/.132)*pi*.5)
                curl=(.006+.023*arch)*sin(pi*min(1.,u/.805))
                bend=V((s*(.091+.129*arch)*u,arch_height-(.12+.059*arch)*u,
                        (.029-.141*t)*u-curl*.674))
                p=(bud+bend+r*between).lerp(p,crest)
            row.append(p)
        rows.append(row)
    lace(rows,pores,s)
    for i in range(0,n,step):
        path=[row[i]+V((s*.00138,0,0)) for row in rows]
        r=.00176 if i in (0,n-1) else rand.uniform(.00079,.00172)
        # A tapered cartilage ridge continues into the forehead. Its width
        # peaks at the arch then dwindles almost to the width of a vessel.
        strength=(1.-.46*i/(n-1))*(1.+.11*sin(i*1.79))
        width=[.00027+r*(1.-j/(m-1))**1.21*min(1.,j/6)+
               strength*.0021*math.exp(-((j-7)/7.16)**2)*min(1.,j/3) for j in range(m)]
        strand((30,'806548') if i%3 else (30,'594533'),path,width,8)
        border=[p+V((s*.54,.74,-.39))*width[k]*.79 for k,p in enumerate(path[:20])]
        strand((30,'8e7453'),border,[.00012+.00062*sin(pi*j/19)**.71 for j in range(20)],5)
        if step*3<=i<=step*12:
            # Ridged bony sockets root the rays in the same nacre as the
            # skull. Blend a growth fold on the crown into the soft ridge.
            t=i/(n-1)
            t+=.0081*sin(t*22+.71*s)*sin(t*pi)
            root_t=3.76+t*6.77+.061*sin(17*t)
            u=.792+.081*t+.035*cos(t*12)+.031*sin(t*19+.56*s)-.057
            socket=[]
            for k in range(14):
                v=k/13
                a=root_t-(1-v)*(.114+.239*t)
                b=u-(1-v)*(.109+.047*sin(t*29))
                p=surface(a,b*s)
                p+=V((.68*s,.69,.22*cos(12*t)))*(.0019*v-.0012)
                socket.append(p)
            socket+=path[1:8]
            radii=[.00012+.00234*sin(pi*j/(len(socket)-1))**1.38 for j in range(len(socket))]
            strand((29,'ad9677'),socket,radii,7)
        for k in (1,3):
            if i+k>=n:break
            line=[row[i+k]for row in rows[3:-13]]
            strand((30,'3e4b40'),line,.00045,4)
        if i+step<n:
            # Branching fine vessels follow the folds through the gilded
            # edge. They are part of the same moving membrane.
            for j in range(13,m-13,4):
                span=rand.randrange(3,9)
                b=min(m-j-13,span)
                track=[rows[j+q][i+min(step-1,int(q*1.18))]+V((s*.00021,0,0)) for q in range(b+1)]
                strand((30,'94664e'),track,[.00036-.00031*q/b for q in range(b+1)],3)
        tip=path[-1]+(path[-1]-path[-2]).normalized()*rand.uniform(.0006,.0064)
        strand((30,'784429'),path[-8:]+[tip],[.00092,.00126,.00143,.00162,.0016,.00147,.00131,.00097,.00016],6)
        if rand.random()<.74:
            bead((56,'84412a'),tip,rand.uniform(.00176,.0031),rand.uniform(.0054,.0102))
    # A fine continuous lip catches light even at grazing incidence.
    lip=[.00059+.00032*cos(pi*i/step)**4+.00016*sin(.86*i+s) for i in range(n)]
    strand((30,'985531'),rows[-1],lip,6)
    # Close the gap between the casque and the front of the gill slit.
    keys=[(.086,1.624,-.257),(.112,1.618,-.23),(.118,1.563,-.205),
          (.104,1.502,-.173),(.103,1.427,-.216),(.084,1.328,-.251)]
    root=[]
    for k in range(8,m):
        p=V(path_sample(keys,(k-8)*5/(m-9)));p.x*=s
        root.append([p.lerp(rows[k][0],u/7) for u in range(8)])
    for k in (1,3,6):
        strand((31,'55382f'),[r[k] for r in root],[.0001+.00236*sin(j*pi/(len(root)-1))for j in range(len(root))],6)
    grid((31,'422821'),root)


def dorsal_fan(s):
    """A smaller fan bridging the back of the ribs under the side plates."""
    rng=Random(5523+s)
    n,m=61,30
    rows=[];faces=[];holes=[]
    for j in range(m):
        v=j/(m-1)
        row=[]
        for i in range(n):
            t=i/(n-1)
            bay=sin(pi*(i%10)/10)**1.47
            x=.039+.149*t+.049*v*t+.0064*sin(14*t+3*v)
            y=1.362+.089*t-v*(.303-.025*t+.036*cos(pi*t))
            y+=.059*(1-t)**3+.033*bay*v**3+.014*sin(14*t+1.23*s)*v
            z=.156+.033*cos(1.92*t)+.024*sin(pi*v)-.067*t*t
            z+=.015*cos(pi*12*t+.45*sin(5*v))+.0036*sin(19*t+v)
            point=V((x*s,y,z))
            row.append(point)
            if i and j:
                k=(j-1)*n+i
                if j>m-6 and rng.random()<.14:holes.append((i,j))
                else:faces.append((k-1,k,k+n,k+n-1))
        rows.append(row)
    ob=mesh(f"{geometry.prefix}_30_Dorsal",[blender(p)for row in rows for p in row],
            faces,(30,'355452'),[True]*len(faces))
    uv=ob.data.uv_layers.new(name="Rays")
    for loop in ob.data.loops:
        k=loop.vertex_index
        uv.data[loop.index].uv=(.04+.94*(k%n)/140,1.-(k//n)/(m-1))
    for i,j in holes:
        recess([rows[j-1][i-1],rows[j-1][i],rows[j][i],rows[j][i-1]],rng,True)
    for i in range(0,n,10):
        path=[r[i]for r in rows]
        strand((30,'7d5d44'),path,[.00071+.00355*(1-q/m)**.77 for q in range(m)],7)
        p=path[-1]
        strand((30,'9a5839'),path[-3:]+[p+V((.009*s,-rng.uniform(.013,.036),.001))],
               [.0022,.0025,.0021,.00029],7)
    strand((30,'955534'),rows[-1],.00125,6)


def spinal():
    # The nape slides under the sagittal stripe. Carry each plate below
    # the root of the next. Only a few millimetres of gap show at the lip.
    rows=[]
    for j in range(37):
        t=j/36
        w=.018+.052*sin(pi*t)**.87
        z=.063+.084*t+.019*sin(pi*t)
        rows.append([V((w*v,1.758-.269*t,z-.066*v*v))for v in [i/18 for i in range(-18,19)]])
    grid((29,'9e8d76'),rows)
    for k in range(8):
        y=1.722-k*.069
        z=.078+.093*min(1.,k/3)+.008*(k-3)
        def site(v,u,worn):
            x=v*(.032+.042*u+.014*min(1.,k/2))
            ridge=.01*cos(v*3.6)
            return V((x,y-u*(.106-.033*v*v)+worn,z+.043*u+.019*sin(pi*u)-.018*v*v+worn+ridge))
        shell_leaf(site,1,23+k,False)
    for s in (-1,1):dorsal_fan(s)
