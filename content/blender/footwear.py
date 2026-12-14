"""Kestrel's storm trousers, ceramic calves and low-cut treaded shoes."""
from geometry import *
from anatomy import strand
from tailoring import (BONE, CARBON, CORD, EDGE, HIDE, TRIM, TWILL, WEB, bell,
                       closed, loft, loop, mark, panel, pleat, stitches)

leg_profile=[
    (.447,.132,-.034,.064,.071),(.477,.132,-.038,.066,.08),
    (.495,.131,-.037,.078,.082),(.53,.129,-.03,.078,.088),
    (.57,.127,-.028,.083,.082),(.61,.125,-.02,.085,.093),
    (.71,.113,.003,.099,.112),(.813,.104,.012,.107,.129),
    (.86,.097,.015,.103,.128),(.923,.09,.021,.096,.124),
    (.983,.09,.016,.084,.109),(1.038,.083,.013,.077,.108),
    (1.066,.073,.012,.076,.103)]


def eased(t):
    t=max(0,min(1,t))
    return t*t*(3-2*t)


def overtrousers(s):
    def trouser(a,y,lift=0):
        # At the fork, two tubular legs become one continuous waistband.
        x,z,w,d=loft(leg_profile,y)
        sa=sin(a);ca=cos(a)
        rise=eased((y-.814)/.124)
        gather=bell((y-.55)/.114)
        delta=.0017*sin(5*a-16*y+s)+.0025*cos(9*a+13*y-.61*s)
        delta+=.00121*sin(15*a+18*y)+.0011*cos(18*a-14*y+.81)
        for h,k,angle,size in [
            (.468,.016,.13,.0077),(.495,.026,1.74,.0134),(.526,-.038,.1,.0132),
            (.558,-.013,3.,.0119),(.594,.035,2.51,.0133),(.65,-.054,.25,.0121),
            (.724,.051,1.4,.0063),(.785,.036,.1,.006),(.846,-.065,1.48,.0094),
            (.952,.047,.09,.0049)]:
            phase=a+angle+s*(.41+.38*sin(37*h))
            line=y-h+.009*sin(a*3+h*9)+.0036*sin(6*a+17*y)+k*sin(phase)
            line+=s*.009*cos(53*h)+.004*sin(4*a+37*h)
            weight=(.5+.5*sin(phase+.41*s))**1.12
            delta+=size*pleat(line,.013+.008*(h>.57))*(.12+.91*weight)
        # Large diagonals break at the knee and are pulled up by the
        # seat. Their angle varies with the crease at the outer seam.
        delta+=bell((y-.59)/.123)*.0122*pleat(y-.591-.062*sin(a+.226*s),.023)*(.66-.34*ca)
        delta+=bell((y-.753)/.113)*.0083*pleat(y-.76+.098*sin(a+.38),.022)*(.58+.42*ca)
        delta+=bell((y-.856)/.079)*.0063*pleat(y-.844+.049*sin(a-.35),.012)*(.54-.46*ca)
        delta+=.0048*bell((y-.941)/.123)*cos(a*7+7*y)
        delta+=.0037*pleat(a-.496+.69*cos(3*y),.127)
        # Keep the centre seam closed under the fly and at the seat.
        delta*=(1-.83*rise*abs(ca))*min(1,max(0,(1.067-y)*45))
        radius=x+w
        gap=(x+(w+delta)*sa)*(1-rise)+(radius+delta)*max(0,sa)*rise
        width=max(0,gap)+lift*sa
        z=z-ca*(d+delta+lift)-.012*bell((y-.493)*20.)*max(0,ca)
        return V((s*width,y+.006*cos(3*a+s)*gather,z))
    steps=76
    bottom=[loop(trouser,.447+.491*j/93,steps) for j in range(94)]
    panel(TWILL,bottom,True,s<0)
    top=[[trouser(pi*i/(steps//2),.938+.128*j/18)for i in range(steps//2+1)]for j in range(19)]
    panel(TWILL,top,flip=s<0)
    for a in (1.22,1.267):
        line=[trouser(a+.12*sin(3*k/50),.461+.58*k/100,.00079)for k in range(101)]
        mark(WEB if a==1.22 else EDGE,line,.00141,(s*.00153,0,0))
    for a in (.34,2.94):
        path=[trouser(a+.069*cos(13*y),y,.0004) for y in [.51+k*.005 for k in range(104)]]
        strand(TWILL,path,.00153,5)
    for row in (bottom[0],bottom[2],bottom[4]):
        mark(EDGE,closed(row),.00203)
    for j in (0,1):
        opening=[trouser(1.41-.69*k/27+.046*j,.925+.109*k/27,.0033)for k in range(28)]
        mark(EDGE if j else WEB,opening,.0023,(s*.00183,0,-.00068))
    if s==-1:
        fly=[trouser(.057,.931+.113*k/24,.002)for k in range(25)]
        mark(WEB,fly,.00184,(0,0,-.002))
        return
    # Box pleat at the centre of a single cargo pocket. The flap curls at
    # each corner and has a reinforced, weathered lower hem.
    for flap in (False,True):
        rows=[]
        for j in range(19):
            v=j/18
            row=[]
            for k in range(31):
                u=k/30
                a=.473+1.33*u
                y=(.806+.052*v if flap else .692+.15*v)+.0073*cos(pi*2*u)
                depth=(.022 if flap else .013)+.003*cos(8*u+4*v)
                depth+=.0088*bell((u-.46)*16)*sin(pi*v)
                depth-=.007*bell((u-.58)*16)*sin(pi*v)
                depth+=.0032*bell((u-.8)*17)
                if not flap:depth*=.48+.52*sin(pi*v)**.16
                row.append(trouser(a,y,depth))
            rows.append(row)
        panel((17,'594e46'),rows)
        for line in (rows[0],rows[-1],[r[0]for r in rows],[r[-1]for r in rows]):
            mark(EDGE,line,.00197,(.00167,0,-.00132))
        if flap:
            for i in (5,25):
                p=rows[6][i]
                tube((6,'817160'),p,p+V((.0038,0,-.00191)),.0057,12)


def prosthesis(s):
    # Exposed tendon housing from the shoe to the calf. Shoulder of the
    # ceramic panel sweeps around to the back, tapering towards the ankle.
    base=[(.084,.145,.019,.035,.035),(.112,.143,.017,.036,.038),
          (.157,.143,.019,.031,.034),(.198,.143,.011,.031,.037),
          (.268,.14,.004,.042,.042),(.344,.138,.001,.054,.053),
          (.396,.133,-.012,.052,.055),(.441,.132,-.026,.048,.052),
          (.473,.132,-.031,.056,.06)]
    def tendon(a,y,d=0):
        x,z,w,r=loft(base,y)
        add=d+.0018*sin(a*14+2*y)
        return V((s*(x+(w+add)*sin(a)),y,z-(r+add)*cos(a)))
    panel(CARBON,[loop(tendon,.084+j*.389/39,50)for j in range(40)],True,s<0)
    for a in (.11,1.5,2.79,3.49,4.54,5.7):
        path=[tendon(a+.23*sin(13*y),y,.002)for y in [.121+.005*k for k in range(40)]]
        mark((6,'847c6a') if a in (2.79,3.49) else (22,'53483b'),path,.00386)
    for y in (.115,.165,.171,.176):
        mark(WEB,closed([tendon(tau*k/54,y,.002) for k in range(54)]),.00261)
    # Sculpt each sweeping longitudinal section independently, so the line
    # down the shin stays sharp as the wider back plate curves away.
    keys=[(.177,.144,.011,.036,.052),(.197,.144,.009,.038,.059),
          (.248,.141,.002,.043,.067),(.303,.139,-.001,.052,.069),
          (.369,.136,-.008,.064,.072),(.412,.134,-.02,.066,.074),
          (.444,.132,-.028,.064,.071),(.482,.131,-.034,.062,.068)]
    def plate(a,t,h=0):
        y0=.181+.103*(.5-.5*cos(a))**1.23-.013*sin(a)
        y1=.437+.016*sin(2*a-.73)+.018*abs(sin(a))-.016*max(0,-cos(a))
        y=y0+(y1-y0)*t
        x,z,w,r=loft(keys,y)
        chine=.0061*bell((a-.19)/.37)+.0039*bell((a+.43)/.29)
        chine+=.0045*bell((a-1.)/.19)*sin(.58+2*t)
        depth=h+chine+.0007*cos(a*7+t*2)
        return V((s*(x+(w+depth)*sin(a)),y,z-(r+depth)*cos(a)))
    cols=68
    rows=[[plate(-pi+tau*k/cols,i/38) for k in range(cols)]for i in range(39)]
    panel(BONE,rows,True,s<0)
    for j in (0,38):
        lip=[plate(-pi+tau*k/cols,j/38,-.006)for k in range(cols)]
        panel((41,'978b75'),[rows[j],lip],True)
        mark((41,'baa98e'),closed(rows[j]),.00173)
    # Undercut around the dim amber strip and the split rear shell.
    for i in range(3):
        path=[]
        for k in range(38):
            t=k/37
            a=(.61+.09*t+.19*sin(pi*t),-.85-.63*sin(.7+pi*t),2.83-.62*t)[i]
            path.append(plate(a,t,.0002))
        mark((22,'57483e'),path,.00338 if not i else .00109)
        if not i:
            path=[plate(.61+.09*t+.19*sin(pi*t),t,.00313)for t in [.041+.902*k/37 for k in range(38)]]
            strand((23,'ec9c44'),path,[.00066+.00098*sin(k*pi/37)**.34 for k in range(38)],6)
    for a,t in [(-.42,.09),(-.67,.89),(1.27,.28),(1.94,.95),(2.9,.28)]:
        p=plate(a,t,.0004)
        tube((6,'726657'),p,plate(a,t,.0021),.00353,10)
        tube(CARBON,plate(a,t,.00208),plate(a,t,.00238),.0018,7)
    # Stiffened fabric guard gathered into the ceramic rim.
    rows=[]
    for j in range(11):
        row=[]
        for k in range(cols):
            a=-pi+tau*k/cols
            lower=plate(a,1,-.006)
            upper=tendon(a,.473,.007)
            row.append(lower.lerp(upper,j/10))
        rows.append(row)
    panel((17,'514741'),rows,True,s<0)
    for i in (0,3,6):
        mark(EDGE,closed(rows[i]),.00135)


def shoe(s):
    # Cross sections along a foot-shaped last. The toe box is wider on the
    # inside of the foot, with a lowered outer row of lace loops.
    last=[
        (-.197,-.003,.012,.046,.019),(-.187,-.001,.043,.060,.012),
        (-.169,.001,.058,.069,.008),(-.136,.003,.064,.074,.003),
        (-.093,.005,.061,.086,0),(-.067,.006,.057,.101,0),
        (-.038,.006,.051,.116,.003),(-.008,.004,.05,.129,.005),
        (.024,0,.053,.115,.001),(.053,-.001,.052,.112,0),
        (.083,-.002,.045,.119,0),(.092,0,.033,.112,.004),
        (.098,0,.012,.091,.013)]
    def surface(u,z,d=0):
        x,w,height,rocker=loft(last,z)
        x+=.144
        # A rounded vamp breaks into the two reinforced side panels.
        roll=max(0.,1.-abs(u)**2.65)**.48
        y=.034+rocker+(height-.034)*roll
        return V((s*(x+u*(w+d)),y+d,z))
    across=44
    along=68
    def arch(z,h=0):
        return [surface(-cos(k*pi/across),z,h)for k in range(across+1)]
    upper=[arch(-.197+.295*j/along)for j in range(along+1)]
    panel((22,'504841'),upper)
    for end in (upper[0],upper[-1]):
        panel(HIDE,[end,[V((p.x,.033,p.z))for p in end]])
    # A profiled rubber welt, with a turned-up toe and a heel brake.
    def sole(h,d):
        def outline(t,z):
            q=surface(t,z,d)
            q.y+=h-d
            return q
        return [outline(t,-.197+.295*(j if t>0 else 1-j))for t in (1,-1)
                for j in [k/along for k in range(along+1)]]
    for mat,h1,d1,h2,d2 in [(CARBON,-.025,.004,-.019,.007),((22,'685949'),-.019,.007,-.007,.006),
                             ((22,'836e56'),-.007,.006,-.005,.005),((22,'393028'),-.005,.005,.002,0)]:
        panel(mat,[sole(h1,d1),sole(h2,d2)],True)
    bottom=sole(-.025,.004)
    panel(CARBON,[bottom[:along+1],bottom[along+1:][::-1]])
    for k in range(13):
        z=-.178+.0216*k
        for j in (-1,1):
            x,w,h,r=loft(last,z)
            v=V((s*(.144+x),.007+r,z))
            beam((22,'302e29'),v+V((s*j*.003,0,-.004)),v+V((s*j*(w+.005),0,.004)),.0148,.0125)
    # Toe cap, tongue, ankle collar and curved reinforcement over the eyelets.
    panel((22,'38332f'),[arch(-.197+.044*k/14,.0025)for k in range(15)])
    mark(CORD,arch(-.155,.0026),.00183,(0,.00184,0))
    panel((22,'443a33'),[arch(.051+.046*k/12,.0028)for k in range(13)])
    tongue=[[surface(-.49+.98*k/16,-.114+.108*j/24,.0031)for k in range(17)]for j in range(25)]
    panel(WEB,tongue)
    mark(EDGE,tongue[-1],.00354)
    ring=[V((s*(.144+.042*cos(t)),.115-.007*sin(t),.022+.048*sin(t))) for t in [tau*k/46 for k in range(47)]]
    strand(WEB,ring,.00972,8)
    eyelets=[]
    for direction in (-1,1):
        facing=[]
        for j in range(31):
            u=j/30
            facing.append([surface(direction*(.376+.32*k/9+.13*u),-.128+.119*u,.0039) for k in range(10)])
        panel((22,'635240'),facing)
        for i in (0,-1):
            mark(EDGE,[r[i] for r in facing],.00199,(0,.002,0))
        eye=[]
        for j in range(6):
            p=facing[3+j*5][5]
            p+=V((0,.0023,0))
            tube(TRIM,p,p+V((0,.0022,0)),.0049,12)
            eye.append(p+V((0,.0043,0)))
        eyelets.append(eye)
        for k in range(2):
            line=[surface(direction*(.64+.349*t/12),-.03+.071*k+.029*t/12,.002)for t in range(13)]
            mark(EDGE,line,.00332,(s*.0011,.0017,0))
    for j in range(5):
        for k in (0,1):
            p,q=eyelets[k][j],eyelets[1-k][j+1]
            line=[p.lerp(q,t/10)+V((0,(.008+.006*j/5+.0025*k)*sin(t*pi/10),0)) for t in range(11)]
            strand((17,'756653'),line,.00221,6)
