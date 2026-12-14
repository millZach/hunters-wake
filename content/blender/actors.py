"""Hunter models at true scale. The soles sit on y=0 and forward is -Z."""
from geometry import *
from shell import mantle_arm, fan, soles, backplate, spinal
from rigging import harness, sling
from sinew import haunch
from casque import casque
from gular import trunk, lamellae
from anatomy import face, glove, roll
from footwear import overtrousers, prosthesis, shoe
from tailoring import coat, sleeve, straps, belt, collar
FABRIC=(17,'453f3d')


def contour(mat, rings, count=16, side=1, crease=0):
    """Smooth cross sections (height, lateral, depth, width radius, depth radius)."""
    verts=[];faces=[]
    for i,(y,x,z,w,d) in enumerate(rings):
        for k in range(count):
            a=tau*k/count
            scale=1.+crease*(.41*sin(5*a+i)+.56*sin(7*a-1.72*i))
            verts.append((side*(x+w*cos(a)*scale),y,z+d*sin(a)*scale))
            if i:
                j=(i-1)*count+k
                n=(i-1)*count+(k+1)%count
                faces.append((j,j+count,n+count,n))
    n=len(verts)-count
    faces.extend([tuple(range(count)),tuple(reversed(range(n,n+count)))])
    geom(mat,verts,faces,True)


def kestrel():
    set_group('CYB_body')
    coat()
    straps()
    collar()
    belt()
    tube((17,'42362d'),(-.174,1.055,.177),(.174,1.055,.177),.072,28)
    for s in (-1,1):
        tube(FABRIC,(.1*s,1.055,.177),(.13*s,1.055,.177),.075,24)
    roll()
    set_group('CYB_head')
    face()
    for s in (-1,1):
        set_group('CYB_glove')
        glove(s)
        set_group('CYB_arm')
        sleeve(s)
        set_group('CYB_leg')
        overtrousers(s)
        prosthesis(s)
        shoe(s)


def mantle():
    set_group('ALI_body')
    trunk()
    set_group('ALI_head')
    contour((31,'312826'),[(1.461,0,-.105,.066,.063),(1.515,0,-.109,.081,.091),
                  (1.552,0,-.134,.087,.118),(1.58,0,-.14,.102,.168),
                  (1.623,0,-.124,.117,.192),(1.663,0,-.107,.119,.189),
                  (1.705,0,-.085,.108,.158),(1.746,0,-.082,.074,.124),
                  (1.766,0,-.070,.047,.096)],48,crease=.012)
    casque()
    for s in (-1,1):
        set_group('ALI_cape')
        fan(s)
        set_group('ALI_body')
        lamellae(s)
        set_group('ALI_arm')
        mantle_arm(s)
        set_group('ALI_leg')
        haunch(s)
        soles(s)
        set_group('ALI_body')
        for j in range(4):
            backplate(s,j)
    spinal()
    harness()
    set_group('ALI_belt')
    sling()


def equipment():
    from outfitting import energy_cell, anchor
    energy_cell()
    anchor()
    # A sight-permeable divider is raised while the countdown is running.
    set_group("BARRIER")
    for x in (-2.75,-1.4,1.4,2.75):
        box(METAL,(x,.58,0),(.095,1.16,.13))
        box(RUST,(x,.11,0),(.14,.22,.19))
        box((23,'ff8230'),(x,1.225,0),(.083,.08,.087))
    box(DARK,(0,1.086,0),(5.7,.211,.141))
    for s in (-1,1):
        box((18,'d39443'),(0,1.091,s*.079),(5.68,.156,.025))
    tube(STEEL,(-2.83,.652,0),(2.83,.652,0),.036,9)
