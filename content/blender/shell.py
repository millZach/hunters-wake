"""Mantle. Layered shell growth, gill fans, leathery joints and woven harness."""
from geometry import *
from anatomy import strand,curved_panel
from casque import path_sample,grid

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

def recess(corners,rand):
    """Inset a chipped, curved oval into a worn quadrilateral."""
    a,b,c,d=corners
    w=min((a-b).length,(d-c).length)
    h=min((a-d).length,(b-c).length)
    r=min(w,h)*rand.uniform(.25,.46)
    if r<.0006:return grid(OLD,[[a,b],[d,c]])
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
    geom(OLD,points,faces,True)
    strand(EDGE,points[4:]+points[4:5],min(.00076,r*.28),4)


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


def scute(s,center,width,depth,length,angle,seed=1):
    c=V(center);large=seed<3
    def site(v,u,worn):
        a=v*2.06
        spread=.53+.44*u+.102*sin(2.77*u)
        r=spread*width+worn
        x=cos(a)*r+u*angle*(1.-.36*v*v)
        z=sin(a)*(depth*spread+worn)-.017*cos(a)
        y=-length*u*(.98-.38*v*v)+.021*sin(pi*u)*(1-.37*v*v)+.006*sin(7*v+seed)+worn
        if large:
            x-=.023*(1-u)
            y-=.039*abs(sin(a))**1.7+.016*v*v
            z+=.019*u*cos(a)
        if seed>=7:
            z-=.061*u
            y+=.017*v
        return c+V((s*x,y,z))
    shell_leaf(site,s,seed,large)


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
    for i in range(3):
        scute(s,(s*(.214+i*.031),1.551-i*.063,-.014+i*.004),.118-i*.015,.203-i*.014,
              .119+i*.026,.081-i*.015,i)
    for i in range(4):
        scute(s,(s*(.331+i*.013),1.052-i*.075,.038-i*.038),.084-i*.009,.115-i*.012,
              .142-i*.012,.046-i*.006,7+i)
    for i in range(8):
        a=i/7*pi-.5
        path=[(.252+.070*sin(a),1.36,-.04+.111*cos(a)),
              (.293+.075*sin(a),1.235,.01+.093*cos(a)),
              (.312+.074*sin(a),1.151,.046+.081*cos(a)),
              (.32+.059*sin(a),1.07,.048+.062*cos(a))]
        strand((31,'433937' if i%2 else '3d3430'),[(s*x,y,z)for x,y,z in path],
               [.007,.021,.019,.004],8)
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
    nail=line[-1]-line[-2]
    d=nail.normalized()
    tip=line[-1]+d*(.043 if toe else .036)
    tip.y=max(tip.y,.004)
    tip.x-=s*.006
    q=V((.0,.005 if toe else .0,-.003 if not toe else .0))
    strand((29,'927755'),[line[-3],line[-2]+q,line[-1]+q,
           line[-1].lerp(tip,.48)+q*.46,tip],[radii[-3]*.86,radii[-2]*1.13,radii[-1]*1.06,
           radii[-1]*.72,.0009],10)
    for k in range(1,count):
        p=line[k*6]
        r=radii[k*6]
        ellipsoid((31,'504343'),p,(r*1.03,r*1.05,r*1.17),12,8)
        # The folds wrap across each joint rather than intersecting the fingers.
        tangent=(line[k*6+1]-line[k*6-1]).normalized()
        ext=V((0,1,0) if toe else (s*.83,0,-.53))
        ext=(ext-ext.dot(tangent)*tangent).normalized()
        cross=ext.cross(tangent).normalized()
        for j in (-1,0,1):
            path=[]
            for i in range(10):
                a=(i-4.5)*.237
                radius=r*(1.13 if j==0 else 1.026)
                path.append(p+tangent*(.33*r*j)+radius*(ext*cos(a)+cross*sin(a)))
            strand((31,'312827' if j else '675043'),path,.0014,5)


def grasp(s):
    # A palm under the overlapping tendons prevents gaps during a reach.
    ellipsoid((31,'493e41'),(s*.372,.682,-.112),(.056,.084,.068),22,14)
    for i in range(4):
        x=.335+.023*i
        z=-.156+.028*i
        l=[.94,1.,.92,.76][i]
        w=[1.,1.,.94,.84][i]
        arc=(i-1.5)*.009
        digit(s,[(x,.705,z,.023*w),(x+arc,.656,z-.017,.021*w),
                 (x+.018+arc,.671-.112*l,z-.049,.018*w),
                 (x+.013+arc,.663-.157*l,z-.058,.015*w),
                 (x-.014+arc,.667-.198*l,z-.042,.011*w),
                 (x-.022+arc,.666-.204*l,z-.025,.009*w)])
        strand((31,'685048'),[(s*.359,.859,-.075+i*.017),
               (s*(.374+.009*i),.751,-.149+.023*i),
               (s*(x+.015),.661,z-.021)], [.006,.009,.004],9)
    digit(s,[(.354,.702,-.126,.037),(.312,.674,-.151,.027),(.29,.627,-.18,.023),
             (.297,.593,-.206,.016),(.313,.58,-.21,.012)],thumb=True)


def soles(s):
    ellipsoid((31,'443c3e'),(s*.18,.062,-.061),(.081,.06,.104),22,12)
    for j in range(3):
        t=j-1
        off=abs(t)*.023
        digit(s,[(.18+.024*t,.115,-.018,.029),(.18+.047*t,.075,-.091+off,.04),
                 (.18+.068*t,.045,-.155+off,.034),(.18+.078*t,.034,-.19+off,.028),
                 (.18+.078*t,.025,-.218+off,.021)],toe=True)
        for k in range(2):
            x=s*(.18+.049*t+.01*k)
            strand((31,'5c5350'),[(s*.183,.233,.119),(x,.115,-.01),
                   (x,.097,-.077+off),(x+s*.024*t,.071,-.153+off)],[.004,.011,.007,.003])


def mantle_leg(s):
    for i in range(7):
        u=i/6
        path=[(.119+.107*u,.884,.004+.027*u),(.142+.129*u,.76,-.092+.103*u),
              (.161+.093*u,.659,-.163+.067*u),(.162+.08*u,.574,-.187+.049*u)]
        strand((31,'3f3840' if i%2 else '453e42'),[(s*x,y,z)for x,y,z in path],
               [.009,.028,.021,.005],8)
    for i in range(6):
        t=i/5
        keys=[(.221-.096*t,.533,-.036-.041*t,.005),
              (.246-.093*t,.464,.04-.073*t,.013),
              (.263-.109*t,.385,.134-.07*t,.026),
              (.233-.073*t,.324,.212-.043*t,.021),
              (.199-.042*t,.262,.203-.047*t,.009),
              (.213-.047*t,.179,.111-.049*t,.006),
              (.23-.073*t,.083,.027-.046*t,.003)]
        path=[path_sample(keys,k/5)for k in range(31)]
        strand((31,'51413a' if i%3 else '44362e'),[(s*x,y,z)for x,y,z,r in path],
               [r for x,y,z,r in path],8)
    for i in range(2):
        x=.184-.005*i
        scute(s,(s*x,.62-i*.059,-.124+.057*i),.054,.062,.081,.015,3+i)
        strand(SOFT,[(s*(.20+.018*i),.477,-.048),(s*(.201+.019*i),.387,.078),
                    (s*(.201+.018*i),.301,.154),(s*(.18+.012*i),.109,.001)],
               [.014,.028,.019,.007])
    for i in range(7):
        t=i/6
        p=V((s*.180,.106+.085*t,.006+.078*t))
        strand((31,'574d47'),[p+V((s*.043,0,0)),p+V((s*.035,.006,-.047)),
                               p+V((0,.009,-.067)),p+V((-s*.029,.003,-.041))],.0036,6)

def fan(s):
    # Radial cartilage rays carry a thin pleated membrane. Let the trailing
    # edge recede between rays, with scallops and tears interrupting the rim.
    m,n=37,99
    rows=[];fs=[];tears=set()
    rand=Random(618130+s)
    for _ in range(17):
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
            rootX=.073+.039*base-.042*t*t
            rootY=1.687+.082*sin(pi*t*1.31)-.003*t
            rootZ=-.26+.345*t
            endX=.117+.166*arch+.028*cos(t*9.)-.047*t
            endY=1.293+.231*arch-.032*t+.031*cos(t*13+.8*s)
            endZ=-.27+.516*t
            # The margin is pleated around each rib at intervals that spread
            # out naturally over the shoulder. Only the frayed ends are ragged.
            endY+=.046*sin(pi*a)**.79-.010*sin(64*t+s)-.007*cos(107*t)
            phase=cos(tau*a)
            billow=sin(pi*u)
            x=rootX*(1-u)+endX*u+(.051+.011*phase)*billow
            x+=.011*cos(t*46+6*u)*u+.0042*sin(t*57+9*u)
            y=rootY*(1-u)+endY*u+.049*billow+.005*phase*billow
            z=rootZ*(1-u)+endZ*u+.012*sin(tau*a)*billow-.031*cos(t*pi)*billow
            row.append(V((s*x,y,z)))
            if i and j and (i,j) not in tears:
                k=(j-1)*n+i
                fs.append((k-1,k,k+n,k+n-1))
        rows.append(row)
    for i,j in sorted(tears):
        recess([rows[j-1][i-1],rows[j-1][i],rows[j][i],rows[j][i-1]],rand)
    points=[blender(p)for row in rows for p in row]
    ob=mesh('ALI_cape_30_Lamella',points,fs,GILL,[True]*len(fs))
    uv=ob.data.uv_layers.new(name='Rays')
    for poly in ob.data.polygons:
        for l in poly.loop_indices:
            k=ob.data.loops[l].vertex_index
            uv.data[l].uv=(.04+.94*(k%n)/(n-1),1.-(k//n)/(m-1))
    for i in range(0,n,7):
        path=[row[i]+V((s*.00138,0,0)) for row in rows]
        r=.0061 if i in (0,98) else rand.uniform(.0021,.00425)
        strand((30,'78634f') if i%3 else (30,'402a24'),path,
               [.0008+r*(1.-j/(m-1))**1.32 for j in range(m)],6)
        for k in (1,3):
            if i+k>=n:break
            line=[row[i+k]for row in rows[3:-3]]
            strand((30,'3e4b40'),line,.0007,4)
        tip=path[-1]+(path[-1]-path[-2]).normalized()*rand.uniform(.012,.048)
        strand((30,'784429'),path[-8:]+[tip],[.001,.0017,.0019,.0021,.0021,.0021,.002,.0018,.00027],6)
    for i in range(n-1):
        if (i+1,m-1) not in tears:
            strand((30,'95573c'),[rows[-1][i],rows[-1][i+1]],.00146,5)
    # Close the gap between the casque and the front of the gill slit.
    keys=[(.086,1.624,-.257),(.112,1.618,-.23),(.118,1.563,-.205),
          (.146,1.502,-.199),(.166,1.427,-.232),(.134,1.335,-.233)]
    root=[]
    for k in range(37):
        p=V(path_sample(keys,k*5/36));p.x*=s
        root.append([p.lerp(rows[k][0],u/7) for u in range(8)])
    for k in (1,3,6):
        strand((31,'55382f'),[r[k] for r in root],.0029,6)
    grid((31,'422821'),root)


def harness():
    keys=[(-.203,1.462,-.159),(-.18,1.403,-.224),(-.109,1.334,-.257),
          (-.031,1.258,-.254),(.034,1.17,-.23),(.108,1.073,-.186),
          (.146,1.009,-.128),(.17,.971,-.06)]
    path=[V(path_sample(keys,i/8))for i in range(57)]
    curved_panel((17,'433029'),path,.096,axis=(.8,.4,0),edge=CORD)
    bands=[]
    for k in range(-3,4):
        row=[]
        for j,p in enumerate(path):
            tangent=(path[min(j+1,56)]-path[max(0,j-1)]).normalized()
            side=tangent.cross(V((0,0,1))).normalized()
            row.append(p+side*(.0131*k+.0011*cos(k+j*2))+V((0,0,-.003-.002*sin(2*j+k))))
        bands.append(row)
        strand((17,'5c4132' if k%2 else '493228'),row,.0076,7)
    for i in range(1,55):
        for a,b in ((0,1),(5,6)):
            m=bands[a][i]+V((0,0,-.008))
            n=bands[b][i+1]+V((0,0,-.008))
            strand(FIBER,[m,(m+n)*.5+V((0,0,-.002)),n],.00175,4)
    for j in (18,33):
        p=path[j]+V((0,0,-.013))
        tube((1,'996b3f'),p,p+V((0,0,-.007)),.029,24,.025)
        tube((6,'67492b'),p+V((0,0,-.007)),p+V((0,0,-.012)),.019,22,.014)
    back_strap()


def back_strap():
    keys=[(.165,.975,-.047),(.188,.966,.069),(.144,.989,.153),
          (.097,1.071,.175),(.048,1.147,.21),(-.006,1.207,.268),
          (-.045,1.263,.276),(-.094,1.339,.273),(-.149,1.427,.223),
          (-.184,1.499,.161),(-.199,1.523,.049),(-.209,1.511,-.056),(-.204,1.44,-.169)]
    path=[V(path_sample(keys,k/5))for k in range(61)]
    media=[]
    for j,q in enumerate(path):
        tangent=(path[min(j+1,len(path)-1)]-path[max(0,j-1)]).normalized()
        ref=V((-.59,.49,.0))
        n=(ref-ref.dot(tangent)*tangent).normalized()
        media.append([q+n*(.0105*(k-4))for k in range(9)])
    grid((17,'392a21'),media)
    for k in range(9):
        path=[r[k]+V((.0017*cos(2*j+k),0,.0032*sin(k*1.8+j*1.74))) for j,r in enumerate(media)]
        strand((17,'523429' if k%2 else '4d3025'),path,.00598,6)
    for k in range(11,47):
        for i in (0,7):
            p,q=media[k][i],media[k+1][i+1]
            strand(FIBER,[p+V((0,0,.008)),q+V((0,0,.008))],.0017,5)


def spinal():
    # The short overlapping pieces keep the central ridge covered as the
    # shoulder blades move against the diagonal harness.
    for k in range(6):
        y=1.59-k*.064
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


def fastening():
    # Fishing cord hangs from the iliac crest down over the haunch.
    def belt(a,v,back):
        size=sin(pi*v)**.84
        x=sin(a)*(.183+.034*v+.019*size)
        z=.081+cos(a)*(.147+.011*v+.036*size)+.003*cos(22*a+20*v)
        y=.959+.028*abs(sin(a))-.102*v-.063*cos(a)**2
        if back:y-=v*(.221*cos(a)**4+.042)
        else:y-=v*(.087*cos(a)**6)
        return V((x,y,z))
    for i in range(7):
        line=[belt(-pi/1.58+k*pi/1.58/32,i/7,False) for k in range(65)]
        strand(CORD if i%2 else (17,'623824'),line,.0084,6)
    for j in range(-11,12):
        path=[belt(j*.082+.022*sin(k*1.7+j),k/16,True) for k in range(17)]
        strand((17,'653825'),path,.00323 if j%3 else .00478,5)
    for i in range(11):
        path=[belt(k*.041,max(0,i/11+.016*sin(1.57*k+3*i)),True) for k in range(-22,23)]
        strand(FIBER if i%4==1 else CORD,path,.0021,5)


def sling():
    fastening()
    for i in range(8):
        x=(i-3.5)*.022
        path=[]
        for j in range(17):
            t=j/16
            path.append((x*(1-.27*t),.855-t*(.339-.029*abs(i-3.5)),-.117-.019*sin(pi*t)+.003*cos(t*24)))
        strand(CORD,path,.0037,5)
    for j in range(12):
        v=j/11
        line=[]
        for i in range(21):
            x=(i-10)*.0087
            t=abs(i-10)/10
            line.append((x*(1-.27*v),.836-v*(.315-.111*t),-.118-.021*sin(pi*v)+.0036*sin(22*t)))
        strand(FIBER if j%3==0 else CORD,line,.0021,5)
    # Two knots at the hips gather the lower netting.
    for s in (-1,1):
        for i in range(4):
            path=[(s*(.073+.02*i),.865,-.125),(s*(.152+.015*i),.812,-.09),
                  (s*(.20+.017*i),.733,-.059),(s*(.212+.01*i),.666,-.016)]
            strand(CORD if i%2 else (17,'603c2f'),path,[.008,.006,.004,.002])
