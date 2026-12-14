"""Rook, the first scout. Keep the body and the separate rain cape on the same armature."""
import math
from geometry import V, Random, set_group, strand, ellipsoid, bead, tube, geom, pi, sin, cos, tau, sqrt
from anatomy import face, glove
from tailoring import (coat, coat_shell, straps, belt, sleeve, loop, loft, panel, mark,
                       stitches, closed, pleat, arm_profile)
from footwear import shoe, overtrousers
from roots import edge


def window(a,b,x):
    t=min(1,max(0,(x-a)/(b-a)))
    return t*t*(3.-2.*t)


def bell(q):
    return math.exp(-q*q)


def crop(skin):
    """Cut damp clumps to the surface of the head. Shorter at the temples."""
    rand=Random(315644)
    origin=V((0,1.644,-.046))
    def hairline(a):
        return edge(a)-.015-.149*bell((abs(a)-.586)/.226)+.047*bell(a/.173)
    def at(a,t,above=0.):
        d=V((sin(t)*sin(a),cos(t),-sin(t)*cos(a)))
        p=skin.ray_cast(origin,d,.22)[0]
        return (p if p is not None else origin+d*.09)+d*above,d
    cap=[]
    for j in range(38):
        row=[]
        for i in range(165):
            a=-pi+tau*i/165
            u=j/37
            grow=.00128+.00237*window(.83,.16,u)+.00054*sin(27*a+6*u)
            row.append(at(a,max(.0005,u*hairline(a)),grow-.00272*window(.934,1.,u))[0])
        cap.append(row)
    panel((25,'221e19'),cap,True)
    colors=('281e18','201915','322923','43362d','1b1816','282523','372b21')
    for k in range(1970):
        a=rand.uniform(-pi,pi)
        u=rand.uniform(.015,1.08)**.753
        t=min(1.017,u)*hairline(a)
        root,n=at(a,t,.00032)
        # The direction combs back from the temples and tips forward at the part.
        wave=.61*sin(a*11+t*4.9)+.18*sin(a*28.2-t*9.4)
        crown=window(1.4,.59,t)*window(1.02,.645,u)
        top=window(1.69,.42,abs(a))*window(1.06,.591,u)
        flow=V((-.655+.37*wave,-.34,1.-1.94*top))
        side=n.cross(flow)
        if side.length<.041:continue
        side.normalize()
        length=(.007+.016*crown+.009*top)*rand.uniform(.73,1.46)
        flow=side.cross(n).normalized()
        lift=length*(.285+.083*wave+rand.uniform(.0,.239))
        curl=rand.uniform(-.24,.36)+wave*.31
        count=2 if crown>.18 or k%3==0 else 1
        for j in range(count):
            thick=(.0003+length*.019)*(1. if j==0 else .34)
            start=root+side*rand.uniform(-.0013,.0013)
            col=rand.choice(colors) if k%31 else '71675a'
            strand((25,col),[start+flow*length*t+side*length*(curl*t+.122*sin(4.46*t+j*.49)*t)
                           +n*(lift*sin(t*(2.96-.35*j))+.0016*t) for t in (0,.28,.55,.83,1.)],
                   [thick*.43,thick,thick*.83,thick*.41,.000048],4)
    # Stubble follows the jaw and upper lip. Leave a gap around the lip seam.
    for k in range(10760):
        x=rand.uniform(-.075,.075)
        y=rand.uniform(1.514,1.621)
        wide=abs(x)
        lip=1.569-.005*window(.016,.026,wide)
        if wide<.024 and abs(y-lip)<.0061:continue
        if wide<.018 and y>1.583:continue
        if y>1.583-.0038*bell((wide-.026)/.012)+.036*window(.038,.071,wide):continue
        q,normal,_,_=skin.ray_cast((x,y,-.345),(0,0,1),.302)
        if q is None or q.z>-.055:continue
        if normal.z>0:normal=-normal
        if wide<.024 and 1.575<y<1.584:weight=1.31
        else:weight=.5+.49*bell((y-1.546)/.012)
        if rand.random()>weight:continue
        d=V((rand.uniform(-.33,.33)+x*6,-.91,.087))+normal*.45
        length=rand.uniform(.00099,.00428)*weight
        width=rand.uniform(.000107,.000235)
        strand((25,rand.choice(colors) if k%17 else '867361'),
               [q-normal*.00018,q+d*length*.47+normal*.00018,q+d*length],
               [width,width*.82,.000025],3)
    # A smoke-glass implant stands proud of the right cheekbone.
    lines=[]
    for i in range(37):
        u=i/36
        row=[]
        for j in range(7):
            v=j/6
            x=.0654-.0119*u+(.003+.0094*sin(pi*u)**.78)*(v-.5)
            y=1.644-.0408*u-.00193*sin(u*7)+.0014*v
            q=skin.ray_cast((x,y,-.33),(0,0,1),.31)[0]
            if q is None:raise ValueError("Temple implant out of bounds")
            row.append(q+V((0,0,-.00112-.0009*sin(v*pi))))
        lines.append(row)
    panel((6,'443e37'),lines)
    panel((10,'343a39'),[[p-V((0,0,.00034)) for p in l[1:-1]] for l in lines[1:-1]])
    for i in (0,6):
        strand((6,'897258'),[l[i] for l in lines],.00034,5)
    pin=lines[23][3]
    ellipsoid((6,'463527'),pin,(.00208,.00212,.0017),14,8)
    ellipsoid((28,'e39748'),pin-V((0,0,.00158)),(.00094,.00099,.00063),14,8)


def profile(x,y,z):
    """Give the shared facial loops a wider jaw and deeper, firmer features."""
    front=window(-.044,-.114,z)
    a=abs(x)
    jaw=bell((y-1.552)/.037)
    chin=bell((y-1.54)/.018)*bell(x/.026)
    brow=bell((y-1.648)/.009)*bell((a-.029)/.027)
    bridge=bell(x/.0129)*bell((y-1.617)/.029)
    lip=bell(x/.028)*bell((y-1.57)/.012)
    neck=1.-window(1.493,1.53,y)
    x*=1.+.017+.164*jaw+.125*neck+.109*bridge
    z+=front*(.0052*lip-.0051*brow-.0085*chin-.0067*bridge
              +.00186*bell((a-.039)/.017)*bell((y-1.586)/.015))
    y-=front*(.0086*chin+.0021*bridge+.00199*brow)
    z-=.014*neck
    return x,y,z


def rain_cape():
    """The left side drops over an arm. The right side folds above the elbow."""
    canvas=(17,'67674a')
    binding=(17,'484735')
    welts=(17,'8a8061')
    set_group('CYB_mack')
    def cape(a,u,rise=0):
        side=sin(a)
        front=cos(a)
        # The pulling point is above the buckle. The front edges overlap
        # only at the neck, leaving the belt and closure accessible.
        left=window(.0,.94,-side)
        back=window(.13,.92,-front)
        drop=.195+.161*left+.185*back+.041*sin(3*a+.92)+.032*sin(5*a-.53)
        fold=.019*sin(9*a-2*u+.73*sin(4*a+u))+.009*cos(16*a+u)
        fold+=.005*cos(25*a-u*4+.44*sin(9*a+3*u))
        fold+=.0034*sin(47*a+u*13+sin(11*a-u*6))
        gather=sin(18.*u+a*3.7+sin(7*a+u*3))
        neck=1.-window(.0,.51,u)
        ease=window(.0,.406,u)**.53
        r=.097+ease*(.208+.017*left)+.007*u*left
        r-=.024*u*window(.22,.85,side)
        d=.114+.067*ease+.014*u+.027*back
        force=fold*(.38+.64*ease)+.0071*neck*gather+rise
        # A ridge scallops the hem. The flyaway corner trails behind the hip.
        x=(r+force)*side-.006*u
        z=-front*(d+force)-.044*(1.-ease)-.012+.021*u*u-.022*front*window(.38,.91,abs(side))
        y=1.491+.049*back-.016*front-.068*ease*abs(side)-drop*u**1.61
        y+=.013*neck*gather+.0082*neck*sin(27*u+4.53*a)+.01*fold
        y+=.0064*sin(7*a+4.*u)*u
        return V((x,y,z))
    for flap in (-1,1):
        def cut(v,u,offset=0):
            begin=(.04*flap-.05)+(.124+.337*(flap>0))*u**1.5
            # The diagonal overlap starts on the narrow side, then divides
            # in front. Carry one continuous sewn seam over the spine.
            a=begin+v*(pi+.012-begin)
            return cape(flap*a+.184-.296*u,u,offset+(.0038 if flap<0 else 0))
        rows=[[cut(i/113,j/72) for i in range(114)] for j in range(73)]
        panel(canvas,rows,False,flap>0)
        for line in (rows[-1], [r[0] for r in rows], [r[-1] for r in rows]):
            strand(binding,line,.00284,7)
        for u in (.972,.988):
            strip=[cut(i/143,u,.0014) for i in range(144)]
            strand(binding,strip,.00086,5)
            stitches(strip,.0065,(.0004,-.00117,.0004),.00049,welts)
        for a in (.013,.476,.878):
            line=[cut(a,t/102,.0015) for t in range(103)]
            strand(binding,line,.0014,6)
            stitches(line,.0064,(flap*.00116,0,-.00053),.00054,welts)
        rand=Random(833+flap)
        for j in range(37):
            q=cut(rand.uniform(.041,.971),rand.uniform(.1,.93),.0027)
            ellipsoid((55,'514e37'),q,(.0014,.0023,.00132),7,5)
        for j in range(9):
            if rand.random()<.45:bead((55,'655f42'),cut((j+.35)/9,1),.0017,.0062)
    # A collapsed hood makes an open, hollow fold at the nape.
    def collar(a,t):
        back=(1.-cos(a))*.5
        q=.012*sin(a*8.+.96*sin(t*11))+.008*sin(4.*a+t*17)
        r=.101+.046*sin(t*pi)+.122*back**3+.027*t+q
        p=V((sin(a)*r,1.506-.141*t+.065*back-.063*back**5*sin(t*pi),-.031-cos(a)*(r*.83)))
        p.y+=.018*sin(2*a+t*5)+.009*sin(11*a+t*8)*sin(t*pi)
        return p
    hood=[[collar(tau*i/128,t/36)for i in range(128)]for t in range(37)]
    panel((17,'595942'),hood,True)
    for i in (0,2,30,36):
        mark(binding,closed(hood[i]),.00283 if not i else .0016,(0,.0017,-.0008))
    tie=[cape(-.39+i*.92/36,.223+.063*i/36,.009) for i in range(37)]
    for j in (-1,1):
        strand((16,'66513c'),[p+V((0,j*.005,0)) for p in tie],.00315,6)
    q=tie[24]
    tube((6,'9b815b'),q+V((0,.012,0)),q-V((0,.012,0)),.0057,12)


def legs(s):
    set_group('CYB_leg')
    overtrousers(s)
    # A gaiter with loose folds sits over the heel of a high boot.
    form=[(.076,.145,.019,.049,.067),(.126,.146,.023,.055,.064),
          (.157,.143,.017,.06,.063),(.207,.145,.011,.057,.062),
          (.295,.145,.006,.067,.075),(.354,.141,.003,.072,.084),
          (.406,.135,-.009,.068,.08),(.475,.132,-.038,.068,.083)]
    def surface(a,y):
        x,z,w,d=loft(form,y)
        bunch=bell((y-.175)/.08)+.54*bell((y-.409)/.071)
        q=.0027*sin(a*8-y*9)+.00196*cos(13*a+y*34)
        q+=bunch*(.00652*cos(114*y+sin(a*2.3+y*23))+.0024*cos(215*y+sin(a*3)))
        q+=.0023*sin(a*5.1+y*17)*cos(a*9-y*5)
        return V((s*(x+sin(a)*(w+q)),y,z-cos(a)*(d+q)))
    rows=[loop(surface,.082+.408*t/74,52)for t in range(75)]
    panel((17,'454343'),rows,True,s<0)
    for i in (4,9,16,60,68):
        mark((17,'302e2c'),closed(rows[i]),.0023,(0,.0012,0))
    for i in (10,39):
        mark((17,'524f45'),[r[i]for r in rows],.0021,(.0011*s,0,-.0005))
    shoe(s)


def arm(s):
    set_group('CYB_arm')
    if s<0:
        sleeve(s)
    else:
        def outer(a,y):
            x,z,w,d=loft(arm_profile,y)
            q=.0025*sin(8*a+14*y)+.0027*sin(13*a-22*y)
            q+=(.0095*sin(128*y+1.17*cos(a*3.3+y*12))+.0023*cos(14*a+y*44))*bell((y-1.195)/.078)
            return V((x+sin(a)*(w+q),y,z-cos(a)*(d+q)))
        rows=[loop(outer,1.133+.319*j/77,48)for j in range(78)]
        panel((40,'494945'),rows,True)
        for i in (0,1,3,6,10,19,57):
            mark((17,'343434'),closed(rows[i]),.0025,(.0012,0,-.0013))
        def case(a,y,lift=0.):
            x,z,w,d=loft(arm_profile,y)
            taper=.776+.152*window(.891,.959,y)
            return V((x+sin(a)*(w*taper+lift),y,z-cos(a)*(d*taper+lift)))
        rows=[loop(case,.879+.27*t/46,56)for t in range(47)]
        panel((22,'262624'),rows,True)
        for i in (0,2,6,12,15,17,36,37,40,43,45):
            mark((6,'676661'),closed(rows[i]),.0029)
        for j in range(5):
            rows=[]
            for k in range(35):
                t=k/34
                row=[]
                for i in range(17):
                    u=i/16
                    a=tau*(j-.24+.89*u)/5+.187*t
                    y=.898+.207*t+.022*sin(a+.4)*t+.006*sin(u*pi)
                    row.append(case(a,y,.0037+.0027*sin(u*pi)**.47))
                rows.append(row)
            panel((41,'97948b') if j!=3 else (6,'77736a'),rows)
            for path in ([r[0]for r in rows],rows[0],rows[-1]):
                strand((6,'494745'),path,.0016,5)
            for y in (3,-4):
                for x in (3,-4):
                    q=rows[y][x]
                    ellipsoid((6,'635d52'),q,(.0023,.0024,.0028),9,5)
        strip=[case(1.36+.19*i/30,.909+.151*i/30,.0071)for i in range(31)]
        strand((6,'393833'),strip,.00214,6)
        strand((28,'d98a48'),[p+V((.0018,0,0))for p in strip],.00079,5)
        ellipsoid((6,'5f5950'),(.317,1.116,.02),(.011,.036,.034),26,14)
    set_group('CYB_glove')
    glove(s)


def rook():
    set_group('CYB_body')
    coat()
    straps(coat_shell())
    belt()
    rain_cape()
    set_group('CYB_head')
    face(crop)
    for s in (-1,1):
        arm(s)
        legs(s)
