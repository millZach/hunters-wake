"""Mantle. Layered shell growth, gill fans, leathery joints and woven harness."""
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
    for i in range(16):
        angle=tau*i/16+pi*1.25
        p=x+width*cos(angle)*rand.uniform(.9,1.1)
        q=y+height*sin(angle)*rand.uniform(.92,1.09)
        points.append(a.lerp(b,p).lerp(d.lerp(c,p),q))
    for j in range(4):
        k=j*4
        ring=[4+(k+i)%16 for i in range(5)]
        for i in range(4):
            t=j if i<2 else (j+1)%4
            faces.append((t,ring[i+1],ring[i]))
        faces.append((j,(j+1)%4,ring[2]))
    geom(RIM if membrane else OLD,points,faces,True)
    strand(RIM if membrane else EDGE,points[4:]+points[4:5],min(.00076,r*.28),4)


def shell_leaf(site,side,seed,large):
    # Grow each shell layer radially. A few eroded cells near the lip open
    # into the dark surface below. Rim the openings with fresh nacre.
    n,m=(65,20) if large else (37,15)
    rand=Random(16337+seed*70+side)
    scars=[]
    for k in range(15 if large else 4):
        i=rand.uniform(2,n-2)
        scars.append((i,rand.uniform(m-4.17,m-1.23),rand.uniform(.45,1.01),rand.uniform(.53,.99)))
    rows=[];fs=[];rim=[]
    holes=set()
    for j in range(m):
        u=j/(m-1);row=[]
        for i in range(n):
            v=i/(n-1)*2-1
            wave=cos(12.7*v+.58*sin(12*v)+seed)+.56*sin(29*v-seed*2)+.43*cos(57*v+seed)
            lip=.053*wave+.013*sin(52*v+seed)+.0083*sin(76*v+2*seed)+rand.uniform(-.008,.008)
            stria=.0011*sin(22*u+1.52*sin(11*v)+.6*wave)+.00133*cos(73*v+u+seed)
            p=site(v,u+lip*u**7,stria+.0016*wave*u)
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
        geom(code,[stream[p] for p in used],[tuple(idx[k]for k in f)for f in faces],True)
    faceset((29,['aa9883','988776','90806d','b0a18c'][seed%4]),fs)
    faceset((29,'b5a38c'),rim)
    # Hairline crystalline growth bands, worn away on alternating sectors.
    for j in (m-1,m-3,m-5):
        start=0
        for i in range(1,n+1):
            if i==n or (j<m-1 and sin(i*.33+j+seed)>.52):
                if i-start>=2:
                    strand(EDGE if j==m-1 else OLD,rows[j][start:i],
                           .00155 if j==m-1 and large else .00084,5)
                start=i
    for i,j in sorted(holes):
        p,q,r,t=rows[j-1][i-1],rows[j-1][i],rows[j][i],rows[j][i-1]
        recess([p,q,r,t],rand)
    for k in range(7 if large else 4):
        i=rand.randrange(2,n-2)
        j=rand.randrange(2,9)
        line=[r[i]for r in rows[j:-3]]
        if len(line)<3:continue
        strand(EDGE if k%2 else OLD,line,[.00013+.00078*sin(pi*x/(len(line)-1))for x in range(len(line))],4)


def shoulder(s,layer,skin):
    """A growing lip over the actual deltoid. The leading edge is inset,
    the free edge stands proud of the next row, even through a reach."""
    def site(v,u,worn):
        a=1.556+v*(1.86+.093*layer)+.103*sin(pi*u)
        y=1.557-layer*.058-u*(.111+.011*layer-.032*v*v)
        y+=.021*sin(pi*u)-.031*abs(sin(a-pi*.5))**2+.003*sin(8*v+layer)
        skin_y=min(1.474,y)
        p=skin(a,skin_y)
        # The uppermost crown grows from the clavicle, above the shoulder.
        p.y=y+worn
        d=max(0.,min(1.,(y-1.473)/.072))
        outward=V((s*sin(a),0,-cos(a)))
        flare=.002+.028*u**1.3+.005*(2-layer)+worn
        p+=outward*(flare+.023*d)
        p.x-=s*.036*d
        return p
    shell_leaf(site,s,layer,True)


def ulnar(s,layer,skin):
    def site(v,u,worn):
        a=1.448+v*1.427+.171*u-.032*layer
        y=1.07-.078*layer-u*(.135-layer*.005-.036*v*v)+.022*sin(pi*u)
        y+=.007*sin(v*6+.81*layer)+.024*v
        p=skin(a,y)
        p.y+=worn
        return p+V((s*sin(a),0,-cos(a)))*(-.002+.027*u+.004*sin(pi*u)+worn)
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
    m,n=37,99
    rows=[];fs=[];tears=set()
    rand=Random(618130+s)
    for _ in range(43):
        i=rand.randrange(2,n-1);j=rand.randrange(m-6,m)
        tears.add((i,j))
        if rand.random()>.91:tears.add((i,j-1))
    for j in range(m):
        u=j/(m-1);row=[]
        for i in range(n):
            t=i/(n-1)
            a=(i%7)/7
            arch=sin(pi*t)**.81
            base=sin(pi*t*.95)
            rootX=.083+.039*base-.052*t*t
            rootY=1.662+.118*sin(pi*t*1.14)-.008*t
            rootZ=-.265+.373*t
            endX=.075+.208*arch+.012*sin(t*8.)+.022*t
            endY=1.288+.165*arch+.028*t+.012*sin(t*13+.8*s)
            endZ=-.276+.506*t
            # The margin is pleated around each rib at intervals that spread
            # out naturally over the shoulder. Only the frayed ends are ragged.
            endY+=.031*sin(pi*a)**.79-.010*sin(64*t+s)-.007*cos(107*t)
            phase=cos(tau*a)
            billow=sin(pi*u)
            x=rootX*(1-u)+endX*u+(.027+.0081*phase)*billow
            x+=.011*cos(t*46+6*u)*u+.0042*sin(t*57+9*u)
            y=rootY*(1-u)+endY*u+.049*billow+.005*phase*billow
            z=rootZ*(1-u)+endZ*u+.006*sin(tau*a)*billow+.011*cos(t*pi)*billow
            # Fan roots fold under the actual crown. Weaken the attachment
            # over the first third of each ray to preserve the free edge.
            start=surface(3.57+7.14*t,.948*s)
            start+=V((-.0021*s,-.0033,.0021))
            p=V((s*x,y,z))
            f=min(1.,u/.306)
            p=start.lerp(p,f*f*(3.-2.*f))
            row.append(p)
            if i and j and (i,j) not in tears:
                k=(j-1)*n+i
                fs.append((k-1,k,k+n,k+n-1))
        rows.append(row)
    for i,j in sorted(tears):
        recess([rows[j-1][i-1],rows[j-1][i],rows[j][i],rows[j][i-1]],rand,True)
    points=[blender(p)for row in rows for p in row]
    ob=mesh('ALI_cape_30_Lamella',points,fs,GILL,[True]*len(fs))
    uv=ob.data.uv_layers.new(name='Rays')
    for poly in ob.data.polygons:
        for l in poly.loop_indices:
            k=ob.data.loops[l].vertex_index
            uv.data[l].uv=(.04+.94*(k%n)/(n-1),1.-(k//n)/(m-1))
    for i in range(0,n,7):
        path=[row[i]+V((s*.00138,0,0)) for row in rows]
        r=.0037 if i in (0,98) else rand.uniform(.0018,.00336)
        strand((30,'78634f') if i%3 else (30,'402a24'),path,
               [.00044+r*(1.-j/(m-1))**1.21*min(1.,j/7) for j in range(m)],6)
        for k in (1,3):
            if i+k>=n:break
            line=[row[i+k]for row in rows[3:-3]]
            strand((30,'3e4b40'),line,.0007,4)
        tip=path[-1]+(path[-1]-path[-2]).normalized()*rand.uniform(.008,.027)
        strand((30,'784429'),path[-8:]+[tip],[.001,.0017,.0019,.0021,.0021,.0021,.002,.0018,.00027],6)
    for i in range(n-1):
        if (i+1,m-1) not in tears:
            strand((30,'95573c'),[rows[-1][i],rows[-1][i+1]],.00146,5)
    # Close the gap between the casque and the front of the gill slit.
    keys=[(.086,1.624,-.257),(.112,1.618,-.23),(.118,1.563,-.205),
          (.104,1.502,-.173),(.103,1.427,-.216),(.084,1.328,-.251)]
    root=[]
    for k in range(6,37):
        p=V(path_sample(keys,(k-6)*5/30));p.x*=s
        root.append([p.lerp(rows[k][0],u/7) for u in range(8)])
    for k in (1,3,6):
        strand((31,'55382f'),[r[k] for r in root],[.0001+.00236*sin(j*pi/30)for j in range(31)],6)
    grid((31,'422821'),root)


def spinal():
    # The short overlapping pieces keep the central ridge covered as the
    # shoulder blades move against the diagonal harness.
    for k in range(7):
        y=1.628-k*.066
        z=.118+.0096*k
        def site(v,u,worn):
            x=v*(.043+.026*u)
            return V((x,y-u*(.104-.043*v*v)+worn,z+.051*u+.02*sin(pi*u)-.014*v*v+worn))
        shell_leaf(site,1,23+k,False)
    for i in (-1,1):
        for j in range(5):
            y=1.326-.055*j
            keys=[(.011,y+.048,.156),(.052,y,.161),(.097,y-.031,.132),
                  (.14-.006*j,y-.042,.096),(.162-.006*j,y-.039,.026)]
            path=[V(path_sample(keys,j/4)) for j in range(17)]
            strand((31,'3b2d26'),[(i*p.x,p.y,p.z)for p in path],
                   [.004+.017*sin(pi*k/16)**.62 for k in range(17)],8)
