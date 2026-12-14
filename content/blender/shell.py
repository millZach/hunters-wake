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
    n,m=(83,30) if large else (49,24)
    rand=Random(16337+seed*70+side)
    scars=[]
    for k in range(38 if large else 6):
        i=rand.uniform(2,n-2)
        scars.append((i,rand.uniform(m-5.78,m-1.03),rand.uniform(.48,1.73),rand.uniform(.46,1.92)))
    rows=[];fs=[];rim=[];uv=[]
    holes=set()
    for j in range(m):
        u=j/(m-1);row=[]
        for i in range(n):
            v=i/(n-1)*2-1
            wave=cos(12.7*v+.58*sin(12*v)+seed)+.56*sin(29*v-seed*2)+.43*cos(57*v+seed)
            lip=.061*wave+.018*sin(52*v+seed)+.016*sin(76*v+2*seed)+rand.uniform(-.018,.018)
            # Growth follows each plate from its own root, including
            # the ripples in its outer edge. Preserve that coordinate for
            # the finer mineral bands in the renderer.
            band=.736*u+.148*v*v+.019*wave+.009*sin(19*v+4*u)+.025*cos(seed)
            stria=.00081*cos(tau*6*band)+.00093*cos(73*v+u+seed)
            uv.append((.52+.465*v,.12+.84*band))
            p=site(v,u+lip*u**7,stria+.0012*wave*u)
            row.append(p)
            if not i or not j:continue
            if j>=m-7 and any(((i-a)/w)**2+((j-b)/h)**2<1 for a,b,w,h in scars):
                holes.add((i,j))
                continue
            z=j*n+i
            face=(z-n-1,z-n,z,z-1)
            (rim if j==m-1 else fs).append(face)
        rows.append(row)
    # Relax the outer crest without blurring the fluted surface beneath it.
    for j in (m-2,m-1):
        edge=rows[j]
        rows[j]=[edge[0]]+[edge[i]*.56+.22*(edge[i-1]+edge[i+1]) for i in range(1,n-1)]+[edge[-1]]
    def faceset(code,faces):
        if not faces:return
        # Keep the shared vertices only once per material island.
        stream=[p for r in rows for p in r]
        used=sorted({p for f in faces for p in f})
        idx={p:j for j,p in enumerate(used)}
        triangles=[tuple(idx[k] for k in f) for f in faces]
        ob=mesh(f"{geometry.prefix}_29_Scutum",[blender(stream[p]) for p in used],
                triangles,code,[True]*len(faces))
        layer=ob.data.uv_layers.new(name="Growth")
        for l in ob.data.loops:
            u,v=uv[used[l.vertex_index]]
            layer.data[l.index].uv=(u,1.-v)
    faceset((29,['b6a897','afa08e','aa9988','beae9d'][seed%4]),fs)
    faceset((29,'c4b3a1'),rim)
    # Hairline crystalline growth bands, worn away on alternating sectors.
    for j in (m-1,m-3,m-5):
        start=0
        for i in range(1,n+1):
            if i==n or (j<m-1 and sin(i*.33+j+seed)>.52):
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
        y=1.526-layer*.066-u*(.082+.003*layer-.016*v*v)
        y+=.009*sin(pi*u)-.032*abs(sin(a-pi*.5))**2+.004*sin(8*v+layer)
        y-=.012*sin(a)*(1.+.44*layer)*u**2
        skin_y=min(1.474,y)
        p=skin(a,skin_y)
        # The uppermost crown grows from the clavicle, above the shoulder.
        p.y=y+worn
        d=max(0.,min(1.,(y-1.473)/.072))
        outward=V((s*sin(a),0,-cos(a)))
        flare=.0011+.049*u**1.33+.004*(2-layer)+worn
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
    skin=forelimb(s)
    for i in range(3):shoulder(s,i,skin)
    for i in range(4):ulnar(s,i,skin)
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
    # Bring the pads together around the bone. Only the dorsal half has
    # a hard nail. The end slopes down to a blunt point on the ground.
    d=(line[-1]-line[-3]).normalized()
    norm=V((0,1,0) if toe else (s*.39,-.15,-.89))
    norm=(norm-d*norm.dot(d)).normalized()
    side=norm.cross(d).normalized()
    r=radii[-1]
    tip=line[-1]+d*(.034 if toe else .019)+norm*.004
    if toe:tip.y=.009
    cap=[];pad=[]
    for j in range(12):
        u=j/11
        center=line[-3].lerp(tip,u)
        scale=.85+.18*sin(1.3*pi*u)-.52*u**2
        center+=norm*r*(.27*sin(pi*u)+.29)
        nails=[];inside=[]
        for k in range(18):
            v=pi*(k/17-.5)
            width=r*(.969 if toe else .892)*scale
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
        ext=V((0,1,0) if toe else (s*.83,0,-.53))
        ext=(ext-ext.dot(tangent)*tangent).normalized()
        cross=ext.cross(tangent).normalized()
        for j in (-1,0,1):
            path=[]
            for i in range(10):
                a=(i-4.5)*.237
                radius=r*(1.046 if j==0 else 1.013)
                path.append(p+tangent*(.33*r*j)+radius*(ext*cos(a)+cross*sin(a)))
            strand((31,'3e342e' if j else '50413b'),path,.00096,5)


def grasp(s):
    # Palm with an opposed thumb and long offset knuckles. The outside
    # digits close further towards the palm in the relaxed pose.
    rows=[]
    keys=[(.57,.407,-.069,.029,.052),(.59,.407,-.072,.034,.07),
          (.618,.405,-.067,.037,.069),(.648,.404,-.066,.039,.059),
          (.676,.405,-.064,.041,.05),(.713,.402,-.056,.041,.046)]
    for k in range(26):
        y,x,z,w,d=path_sample(keys,k/5)
        row=[]
        for i in range(35):
            a=tau*i/34
            h=.0026*cos(9*a+6*y)+.0014*sin(16*a+3*y)
            row.append((s*(x+(w+h)*cos(a)+.012*sin(a)),y+.008*sin(a),z+(d+h)*sin(a)))
        rows.append(row)
    grid((31,'4c4042'),rows)
    for i in range(4):
        x=.376+.0215*i
        z=-.126+.0325*i
        length=(.939,1.,.962,.796)[i]
        size=(.963,1.,.934,.874)[i]
        flex=(.027,.041,.059,.067)[i]
        spread=(i-1.5)*.0098
        digit(s,[(x,.639,z,.0236*size),(x+spread,.588,z-.007,.0208*size),
                 (x+.005+spread,.596-.102*length,z-.032,.0181*size),
                 (x-.002+spread,.59-.153*length,z-.046,.016*size),
                 (x-flex*.61+spread,.591-.199*length,z-.049,.0124*size),
                 (x-flex+spread,.59-.208*length,z-.037,.0091*size)])
        for j in (-1,1):
            strand((31,'634e43' if j==1 else '514038'),[(s*.397,.767,-.094+.018*i),
                   (s*(.403+.004*i),.681,-.109+.032*i),
                   (s*(x+.011),.635,z-.01+j*.006),(s*(x+spread+.013),.591,z-.011+j*.005)],
                   [.0022,.0071,.0042,.0016],7)
    digit(s,[(.404,.655,-.091,.033),(.36,.627,-.119,.028),(.327,.567,-.146,.022),
             (.32,.533,-.162,.017),(.328,.511,-.168,.014)],thumb=True)


def soles(s):
    # The inner toe meets the ground slightly ahead of the three outer toes.
    # Knuckle widths overlap only at their bases.
    ellipsoid((31,'46373a'),(s*.221,.055,-.041),(.084,.051,.109),26,15)
    for j in range(4):
        t=j-1.5
        off=(.048,0.,.026,.087)[j]
        base=.204+.014*j
        digit(s,[(base+.011*t,.127,.019,.023),
                 (base+.021*t,.076,-.059+.32*off,.033),
                 (base+.039*t,.048,-.132+.83*off,.031),
                 (base+.054*t,.033,-.193+off,.026),
                 (base+.067*t,.025,-.226+off,.0215)],toe=True)
        for k in (-1,1):
            stride=[(s*(.193+.019*t),.231,.102),
                    (s*(.218+.022*t),.122,.003),
                    (s*(base+.021*t+k*.009),.097,-.042+.3*off),
                    (s*(base+.039*t+k*.008),.076,-.118+.74*off)]
            strand((31,'67524a' if k>0 else '4c3f3c'),stride,[.0024,.0087,.0094,.0007])


def fan(s):
    # Radial cartilage rays carry a thin pleated membrane. Let the trailing
    # edge recede between rays, with scallops and tears interrupting the rim.
    m,n=46,141
    rows=[];fs=[];tears=set()
    rand=Random(618130+s)
    # Splits run back along the cartilage. Tear differently on each
    # side and keep an unbroken seam under the crown.
    wear=Random(182+s)
    splits=set()
    for k in (1,3,4,7,8,10,12):
        center=10*k+wear.randrange(4,8)
        depth=wear.randrange(2,7)
        taper=wear.uniform(.81,1.83)
        for d in range(depth):
            half=taper*(1.-d/depth)**1.45
            off=center+round(.84*sin(d*1.26+k))
            for i in range(off-2,off+3):
                if abs(i-off)<half and i%10 not in (0,1,2):splits.add((i,m-1-d))
    tears.update(splits)
    for _ in range(105):
        i=rand.randrange(2,n-1);j=rand.randrange(m-9,m)
        tears.add((i,j))
        if rand.random()>.91:tears.add((i,j-1))
    for j in range(m):
        u=j/(m-1);row=[]
        for i in range(n):
            t=i/(n-1)
            a=(i%10)/10
            arch=sin(pi*t)**.91
            # Each ray starts on the orbital keel. The outer rays bridge
            # the shoulder with a single slope, ending in independent tips.
            start=surface(3.42+7.18*t,.951*s)+V((-.0031*s,-.004,.0018))
            endX=.092+.264*arch+.017*sin(t*8.)+.014*t
            endY=1.294+.159*arch+.067*t+.021*sin(t*13+.8*s)
            endZ=-.331+.597*t+.022*sin(t*9+.51)
            fraction=sin(pi*a)**1.42
            endY+=(.025+.013*sin(24*t+2*s))*fraction-.009*sin(64*t+s)-.006*cos(107*t)
            endY+=.0025*sin(251*t+3*s)+.0021*cos(146*t-2*s)
            endZ+=.0081*fraction*cos(pi*t)
            endX-=(.0084+.0024*cos(11*t))*fraction
            phase=cos(tau*a+.12*sin(6*u+14*t))
            billow=sin(pi*u)
            flow=cos(2.1*pi*t+1.2*s)
            x=abs(start.x)+(endX-abs(start.x))*u
            x+=(.005+.0059*phase+.018*flow)*billow
            x+=.0037*sin(46*t+u*9)*u
            y=start.y*(1-u)+endY*u+.0076*phase*billow
            y+=.009*sin(5*u+4*t)*billow
            z=start.z*(1-u)+endZ*u+.0056*sin(tau*a)*billow
            z+=(-.013*cos(t*pi)+.0103*flow)*billow
            p=V((s*x,y,z))
            # Turn the first cartilage ribs out of the brow, over the ear
            # and down into the free web. Here the direction of growth is
            # nearly tangential to the shell rather than perpendicular.
            if u<.64:
                crest=min(1.,max(0.,(u-.012)/.628))
                crest=crest*crest*(3.-2.*crest)
                root_t=3.76+t*6.77+.061*sin(17*t)
                meridian=s*(.793+.093*t+.032*cos(t*12))
                sut=surface(root_t,meridian)
                along=surface(root_t+.013,meridian)-surface(root_t-.013,meridian)
                across=surface(root_t,meridian+.011)-surface(root_t,meridian-.011)
                r=along.cross(across).normalized()
                if r.dot(sut-V((0,1.637,-.132)))<0:r=-r
                bud=sut-r*.0046
                # The front rays turn around the outside of the lens. The
                # leading one emerges from below the jaw, behind the rim.
                cheek=V((s*(.071+.028*sin(t*9.)),1.58+.54*t,-.247+.184*t))
                throat=1.-min(1.,t/.259)
                throat=throat*throat*(3.-2.*throat)
                bud=bud.lerp(cheek,throat)
                r=r.lerp(V((.77*s,.26,-.412)),throat).normalized()
                arch_height=(.011+.017*sin(t*pi)**.58+.004*sin(t*21+.7*s))*sin(pi*min(1.,u/.651))
                between=(.0051+.0018*phase)*sin(min(1.,u/.163)*pi*.5)
                curl=(.006+.025*arch)*sin(pi*min(1.,u/.618))
                bend=V((s*(.106+.22*arch)*u,arch_height-(.082+.084*arch)*u,
                        (.021-.117*t)*u-curl*.42))
                p=(bud+bend+r*between).lerp(p,crest)
            row.append(p)
            if i and j and (i,j) not in tears:
                k=(j-1)*n+i
                fs.append((k-1,k,k+n,k+n-1))
        rows.append(row)
    for i,j in sorted(tears-splits):
        recess([rows[j-1][i-1],rows[j-1][i],rows[j][i],rows[j][i-1]],rand,True)
    points=[blender(p)for row in rows for p in row]
    ob=mesh('ALI_cape_30_Lamella',points,fs,GILL,[True]*len(fs))
    uv=ob.data.uv_layers.new(name='Rays')
    for poly in ob.data.polygons:
        for l in poly.loop_indices:
            k=ob.data.loops[l].vertex_index
            uv.data[l].uv=(.04+.94*(k%n)/(n-1),1.-(k//n)/(m-1))
    for i in range(0,n,10):
        path=[row[i]+V((s*.00138,0,0)) for row in rows]
        r=.00186 if i in (0,140) else rand.uniform(.00087,.00217)
        # A tapered cartilage ridge continues into the forehead. Its width
        # peaks at the arch then dwindles almost to the width of a vessel.
        strength=(1.-.46*i/(n-1))*(1.+.11*sin(i*1.79))
        width=[.00027+r*(1.-j/(m-1))**1.21*min(1.,j/6)+
               strength*.0021*math.exp(-((j-7)/7.16)**2)*min(1.,j/3) for j in range(m)]
        strand((30,'806548') if i%3 else (30,'594533'),path,width,8)
        border=[p+V((s*.54,.74,-.39))*width[k]*.79 for k,p in enumerate(path[:20])]
        strand((30,'8e7453'),border,[.00012+.00062*sin(pi*j/19)**.71 for j in range(20)],5)
        for k in (1,3):
            if i+k>=n:break
            line=[row[i+k]for row in rows[3:-3]]
            strand((30,'3e4b40'),line,.00045,4)
        if i+10<n:
            # Branching fine vessels follow the folds through the gilded
            # edge. They are part of the same moving membrane.
            for j in range(13,m-6,4):
                span=rand.randrange(3,9)
                b=min(m-j-1,span)
                track=[rows[j+q][i+min(9,int(q*1.18))]+V((s*.00021,0,0)) for q in range(b+1)]
                strand((30,'94664e'),track,[.00036-.00031*q/b for q in range(b+1)],3)
        tip=path[-1]+(path[-1]-path[-2]).normalized()*rand.uniform(.002,.016)
        strand((30,'784429'),path[-8:]+[tip],[.00092,.00126,.00143,.00162,.0016,.00147,.00131,.00097,.00016],6)
        if rand.random()<.74:
            bead((56,'84412a'),tip,rand.uniform(.00142,.00285),rand.uniform(.004,.0094))
    for i in range(n-1):
        if (i+1,m-1) not in tears:
            strand((30,'995636'),[rows[-1][i],rows[-1][i+1]],.00071,5)
    # Return a fine lip down the two sides of each split, leaving the
    # background visible through the gap even when the fins turn edge-on.
    for i,j in sorted(splits):
        for a,b in ((i-1,i-1),(i,i+1)):
            if (b,j) not in tears:
                strand((30,'a8633c'),[rows[j-1][a],rows[j][a]],.00054,4)
        if (i,j-1) not in tears:
            strand((30,'8f4d31'),rows[j-1][i-1:i+1],.00044,4)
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
