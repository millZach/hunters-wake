"""Mantle's anatomy, with one continuous skin along each limb.

All tendon relief is evaluated on the same rings as the muscles beneath it.
Angles measure from the anterior midline towards the outside of the limb.
"""
from geometry import *
from anatomy import strand
from casque import path_sample, grid

SKIN=(31,'423c42')
CORD=(31,'604b46')
INK=(31,'372f32')


def weight(t):
    return math.exp(-t*t) if -3<t<3 else 0.


def tissue(a,y,knots,muscles,side,symmetry=1.):
    # Evaluate the cross section and smoothly meet adjoining muscle lobes.
    for i in range(1,len(knots)):
        if knots[i][0]>=y:break
    t=max(0,min(1,(y-knots[i-1][0])/(knots[i][0]-knots[i-1][0])))
    _,x,z,width,depth=path_sample(knots,i-1+t)
    h=.00182*sin(6*a-6*y+side*.6)+.00119*sin(11*a+4*y)
    for centre,length,bearing,angle,rise,slant in muscles:
        k=(y-centre)/length
        if abs(k)>=2.8:continue
        across=2*sin(.5*(a-bearing-slant*k))
        h+=rise*weight(across/angle)*weight(k)
    ripple=.00069*cos(19*a-18*y+.7*sin(5*a+side))+.00038*cos(32*a+.6*sin(12*a+7*y))
    h=(h+ripple)*min(1.,(y-knots[0][0])*22,(knots[-1][0]-y)*23)
    return V((side*(x+sin(a)*(width+h)),y,z-cos(a)*(depth+h*symmetry)))


def wrap(site,knots,n=52,m=71):
    rows=[]
    for j in range(m+1):
        y=knots[0][0]+(knots[-1][0]-knots[0][0])*j/m
        row=[site(tau*k/n,y) for k in range(n)]
        rows.append(row+[row[0]])
    grid(SKIN,rows)
    for edge in (rows[0],rows[-1]):
        center=sum(edge,V())/len(edge)
        geom(SKIN,edge+[center],[(j,j+1,n+1)for j in range(n)],True)


def sinew(site,s,a,y0,y1,slant,r,mat=CORD):
    path=[];width=[]
    for k in range(27):
        t=k/26
        y=y0+(y1-y0)*t
        theta=a+slant*(t-.5)+.033*sin(5*t+3*a)
        normal=V((s*sin(theta),0,-cos(theta)))
        size=.00019+r*sin(pi*t)**.78
        path.append(site(theta,y)-normal*size*.42)
        width.append(size)
    strand(mat,path,width,7)


def forelimb(s):
    knots=[
        (.641,.403,-.068,.018,.027),(.687,.405,-.065,.032,.038),
        (.736,.402,-.046,.043,.051),(.815,.389,-.005,.056,.072),
        (.918,.374,.033,.067,.081),(1.006,.36,.06,.054,.067),
        (1.064,.353,.064,.052,.061),(1.114,.341,.048,.063,.081),
        (1.196,.317,.027,.072,.092),(1.268,.297,.004,.077,.095),
        (1.36,.263,-.021,.088,.118),(1.421,.236,-.012,.086,.095),
        (1.483,.222,0,.069,.064),(1.51,.211,-.014,.028,.032)]
    lobes=[
        (1.353,.098,.967,.84,.031,-.23),(1.34,.106,2.22,.69,.021,.32),
        (1.278,.112,5.8,.58,.02,-.209),(1.202,.091,.22,.609,.0213,.278),
        (1.205,.14,2.73,.62,.022,-.29),(1.22,.135,1.519,.14,-.0051,.31),
        (1.091,.034,2.88,.58,.017,.004),(1.045,.061,-.31,.593,-.007,.022),
        (.951,.112,.57,.48,.024,.35),(.883,.133,1.41,.52,.016,.33),
        (.919,.111,5.618,.61,.019,-.37),(.846,.166,3.71,.36,.014,.38),
        (.793,.193,4.31,.19,.0083,.262),(.741,.117,.08,.25,.007,.45)]
    def site(a,y):return tissue(a,y,knots,lobes,s)
    wrap(site,knots)
    for j,a in enumerate([.13,.46,.63,1.76,2.08,3.38,4.43,5.76]):
        sinew(site,s,a,.661+.015*(j%3),1.014+.029*(j%2),.63 if j<5 else -.27,
              .0028+.0018*(j%3),CORD if j%3 else INK)
    for i in range(5):
        sinew(site,s,.52+.376*i,1.085,1.389,.61,.00287 if i%2 else .00376,INK)
    # Flexion furrows lie across the inside of the arm, wrapping into the
    # elbow. The skin either side is continuous through full extension.
    for j in range(5):
        path=[site(-.82+.082*k,1.016+j*.009+.0067*cos(k*.34)+.003*sin(2*j+.32*k)) for k in range(21)]
        strand(INK,path,[.00031+.00147*sin(pi*k/20)for k in range(21)],5)
    return site


def haunch(s):
    knots=[
        (.035,.219,-.025,.053,.062),(.071,.216,-.011,.069,.086),
        (.122,.211,.039,.05,.081),(.173,.204,.093,.048,.061),
        (.241,.192,.136,.042,.057),(.289,.187,.155,.053,.066),
        (.32,.193,.148,.061,.074),(.355,.196,.118,.066,.078),
        (.401,.199,.066,.071,.092),(.452,.2,-.004,.058,.083),
        (.503,.205,-.053,.061,.076),(.554,.201,-.091,.073,.088),
        (.605,.19,-.086,.084,.094),(.673,.169,-.051,.102,.118),
        (.753,.148,.011,.105,.135),(.818,.124,.064,.120,.143),
        (.877,.109,.082,.105,.137),(.941,.102,.072,.066,.084),(.987,.09,.061,.033,.047)]
    lobes=[
        (.857,.116,2.973,.85,.044,-.072),(.805,.076,1.73,.704,.031,.32),
        (.681,.138,1.055,.57,.031,.256),(.714,.147,.035,.46,.017,-.243),
        (.644,.097,5.69,.41,.022,.38),(.69,.169,3.711,.71,.024,-.125),
        (.754,.167,.38,.126,-.008,.059),(.731,.176,1.472,.137,-.006,.107),
        (.561,.063,.027,.52,.011,.119),(.562,.054,1.36,.48,.012,-.185),
        (.581,.068,2.81,.633,-.014,-.161),(.379,.074,1.733,.7,.025,-.29),
        (.394,.085,4.685,.568,.017,.229),(.367,.086,.059,.483,.019,.23),
        (.293,.041,2.769,.69,.012,.19),(.221,.107,.08,.359,.009,.077),
        (.195,.072,4.61,.223,.0069,.21),(.206,.069,1.33,.142,.0051,-.076),
        (.125,.042,.937,.53,.018,.13),(.099,.042,4.969,.716,.026,.39)]
    def site(a,y):return tissue(a,y,knots,lobes,s)
    wrap(site,knots,62,91)
    for i in range(6):
        sinew(site,s,.22+.68*i,.564,.887,.993-.253*i,.00267+.0009*(i%3),INK if i%2 else CORD)
    # The outer tendon passes beside the knee and dives into the shin.
    # Follow the flexion crease instead of inflating the whole joint.
    for i in range(3):
        sinew(site,s,.655+.194*i,.432+.008*i,.711,.117+.19*i,.0022+.00072*i,CORD if i!=1 else INK)
    for j in range(9):
        sinew(site,s,.609*j,.103,.434,.2+.408*cos(j*2.21),.00238+.00179*(j%3),INK if j%2 else CORD)
    for j in range(4):
        sinew(site,s,.079+.19*j,.314,.558,.2,.002)
    for j in range(4):
        line=[site(1.068+.123*k,.503+j*.01+.011*cos(.23*k+1.38*j))for k in range(32)]
        strand((31,'382f2e'),line,[.0003+.00183*sin(i*pi/31)for i in range(32)],5)
