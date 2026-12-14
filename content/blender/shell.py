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
    n,m=(79,23) if large else (37,15)
    rand=Random(16337+seed*70+side)
    scars=[]
    for k in range(38 if large else 6):
        i=rand.uniform(2,n-2)
        scars.append((i,rand.uniform(m-5.14,m-1.03),rand.uniform(.38,1.53),rand.uniform(.46,1.85)))
    rows=[];fs=[];rim=[]
    holes=set()
    for j in range(m):
        u=j/(m-1);row=[]
        for i in range(n):
            v=i/(n-1)*2-1
            wave=cos(12.7*v+.58*sin(12*v)+seed)+.56*sin(29*v-seed*2)+.43*cos(57*v+seed)
            lip=.061*wave+.018*sin(52*v+seed)+.016*sin(76*v+2*seed)+rand.uniform(-.018,.018)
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
                           .00104 if j==m-1 and large else .00059,5)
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
    m,n=46,141
    rows=[];fs=[];tears=set()
    rand=Random(618130+s)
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
            start=surface(3.54+7.08*t,.956*s)+V((-.0031*s,-.004,.0018))
            endX=.088+.267*arch+.016*sin(t*8.)+.016*t
            endY=1.264+.221*arch+.049*t+.017*sin(t*13+.8*s)
            endZ=-.331+.597*t+.022*sin(t*9+.51)
            fraction=sin(pi*a)**.72
            endY+=.046*fraction-.023*sin(64*t+s)-.011*cos(107*t)
            endZ+=.029*fraction*cos(pi*t)
            endX-=.017*fraction
            phase=cos(tau*a+.12*sin(6*u+14*t))
            billow=sin(pi*u)
            flow=cos(2.1*pi*t+1.2*s)
            x=abs(start.x)+(endX-abs(start.x))*u
            x+=(.007+.0063*phase+.012*flow)*billow
            x+=.0037*sin(46*t+u*9)*u
            y=start.y*(1-u)+endY*u+.0083*phase*billow
            y+=.009*sin(5*u+4*t)*billow
            z=start.z*(1-u)+endZ*u+.0056*sin(tau*a)*billow
            z+=(-.017*cos(t*pi)+.0065*flow)*billow
            p=V((s*x,y,z))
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
    for i in range(0,n,10):
        path=[row[i]+V((s*.00138,0,0)) for row in rows]
        r=.00214 if i in (0,140) else rand.uniform(.0012,.00263)
        strand((30,'78634f') if i%3 else (30,'402a24'),path,
               [.00026+r*(1.-j/(m-1))**1.21*min(1.,j/7) for j in range(m)],6)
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
        tip=path[-1]+(path[-1]-path[-2]).normalized()*rand.uniform(.008,.027)
        strand((30,'784429'),path[-8:]+[tip],[.001,.0017,.0019,.0021,.0021,.0021,.002,.0018,.00027],6)
        if rand.random()<.74:
            bead((56,'84412a'),tip,rand.uniform(.00125,.00246),rand.uniform(.004,.0094))
    for i in range(n-1):
        if (i+1,m-1) not in tears:
            strand((30,'95573c'),[rows[-1][i],rows[-1][i+1]],.00081,5)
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
