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
        return edge(a)-.027-.106*bell((abs(a)-.586)/.262)+.024*bell(a/.201)+.02*sin(4*a)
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
            grow=.00101+.00209*window(.83,.16,u)+.00054*sin(27*a+6*u)
            row.append(at(a,max(.0005,u*hairline(a)),grow-.00272*window(.934,1.,u))[0])
        cap.append(row)
    panel((25,'221e19'),cap,True)
    # Damped locks share a root direction. A short inner layer follows the
    # scalp and a finer, irregular second strand splits near each free end.
    colors=('221e19','1b1715','302522','352f29','171413','24201c','2b251f')
    for k in range(3026):
        a=rand.uniform(-pi,pi)
        u=rand.uniform(.015,1.046)**.779
        t=min(1.014,u)*hairline(a)
        root,n=at(a,t,.00011)
        wave=.50*sin(a*10.6+t*4.7)+.32*sin(a*17.3-t*9.4)
        crown=window(1.53,.56,t)*window(1.04,.646,u)
        top=window(1.65,.45,abs(a))*window(1.07,.507,u)
        # At the temples the crop tapers. The longer locks part towards
        # the right, bending up and then settling over the occiput.
        flow=V((-.64*top+.217*wave-.25,-.57+.97*top,.81+.186*wave))
        side=n.cross(flow)
        if side.length<.035:continue
        side.normalize()
        flow=side.cross(n).normalized()
        length=(.0065+.013*crown+.016*top)*rand.uniform(.74,1.266)
        lift=length*(.116+.079*wave+rand.uniform(.079,.247))
        curl=.31*wave+rand.uniform(-.194,.176)
        phase=rand.uniform(.22,1.12)
        count=2 if crown>.23 or k%4==0 else 1
        # The last few millimetres lie tangent to the scalp instead of
        # pointing into the air. Hide the other end beneath the cap.
        for j in range(count):
            width=(.00017+length*.0103)*(1. if j==0 else .44)
            start=root+side*rand.uniform(-.00066,.00066)
            col=rand.choice(colors) if k%63 else '5b5046'
            points=[]
            for i in range(7):
                v=i/6
                across=length*(curl*v+.084*sin(v*5.38+phase+j*.6)*v)
                rise=lift*sin(v*2.85)+.00055*v-.00037*(1.-v)
                rise+=.00133*top*window(0.,.54,v)+.00062*wave*v
                points.append(start+flow*length*v+side*across+n*rise)
            strand((25,col),points,[width*.36,width*.88,width,width*.79,width*.63,width*.27,.000033],4)
    # Stubble follows the jaw and upper lip. Leave a gap around the lip seam.
    for k in range(15600):
        x=rand.uniform(-.075,.075)
        y=rand.uniform(1.514,1.621)
        wide=abs(x)
        lip=1.569-.005*window(.016,.026,wide)
        if wide<.024 and abs(y-lip)<.0048:continue
        if wide<.018 and y>1.583:continue
        if y>1.583-.0038*bell((wide-.026)/.012)+.036*window(.038,.071,wide):continue
        q,normal,_,_=skin.ray_cast((x,y,-.345),(0,0,1),.302)
        if q is None or q.z>-.055:continue
        if normal.z>0:normal=-normal
        if wide<.024 and 1.574<y<1.584:weight=1.56
        else:weight=.421+.54*bell((y-1.546)/.014)
        if rand.random()>weight:continue
        d=V((rand.uniform(-.26,.26)+x*8,-.91,.107))+normal*.56
        length=rand.uniform(.00147,.00569)*weight
        width=rand.uniform(.000081,.000177)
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
    """Shape a mature face around the rig's fixed cornea and jaw pivots."""
    front=window(-.044,-.114,z)
    a=abs(x)
    jaw=bell((y-1.554)/.031)
    chin=bell((y-1.541)/.018)*bell(x/.029)
    brow=bell((y-1.649)/.008)*bell((a-.029)/.028)
    root=bell(x/.010)*bell((y-1.638)/.012)
    bridge=bell((x+.0018*bell((y-1.611)/.014))/.0139)*bell((y-1.617)/.028)
    tip=bell((y-1.599)/.009)*bell(x/.015)
    malar=bell((a-.047)/.017)*bell((y-1.609)/.014)
    hollow=bell((a-.047)/.02)*bell((y-1.584)/.014)
    mouth=bell(x/.029)*bell((y-1.57)/.014)
    neck=1.-window(1.493,1.53,y)
    # A shallow unilateral notch at the left brow, prominent nasal
    # bridge and squarer chin. Keep the eyelids aligned across a blink.
    lower=window(1.627,1.596,y)
    x*=1.+.022*lower+.134*jaw+.081*neck+.116*bridge+.068*tip+.047*mouth+.051*malar
    z+=front*(.0043*mouth-.0079*brow-.0125*chin-.0071*bridge-.0027*tip-.0025*root
              -.0039*malar+.0048*hollow+.00165*bell((x+.035)/.003)*brow)
    # Compress the lip loop around the actual meeting line, leaving
    # corners creased and the lower lip free to move on a breath.
    seam=1.5694+.0011*bell((a-.013)/.01)
    y-=front*(.706*(y-seam)*bell((y-seam)/.0096)*window(.031,.018,a)
             +.0017*bell((a-.022)/.008)*mouth+.0022*bridge+.0018*tip+.0013*brow
             +.0041*chin)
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
