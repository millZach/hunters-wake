"""Enamel station instruments. All dimensions are metres.

The face and its printed layers share a local UV chart. The renderer shades
the needle, its penumbra and the glass in that chart in both water views.
"""
from geometry import V, geom, pi, sin, cos, tau

# Centre lines of a narrow, monoline industrial alphabet on a 6 by 9 grid.
STROKES={
    "0":"204062674929070220",
    "1":"173930 1050",
    "2":"07294967660060",
    "3":"096935556462402002",
    "4":"50590363",
    "5":"690905456462402001",
    "6":"684929070220406264451505",
    "7":"096920",
    "8":"1545656749290705150302204062644515",
    "9":"021040626749290706154565",
    "A":"003960 1454",
    "C":"6849190702104061",
    "D":"00093967624000",
    "E":"69090060 0454",
    "I":"2949 3930 2040",
    "N":"00096069",
    "R":"00094968664505 3560",
    "T":"0969 3930",
    "W":"0910345069",
    "c":"6556160402105061",
    "m":"0006 0516263530 3546566560",
    "s":"6556160504145362511001",
    "/":"0069",
    "o":"171829495857462617",
    "-":"0454"
}


def lettering(word,x,y,h,draw):
    spacing=.921*h
    x-=(len(word)-1)*.5*spacing
    for index,char in enumerate(word):
        for part in STROKES[char].split():
            points=[V((x+spacing*index+(float(a)-3)*h/9,y+(float(b)-4.5)*h/9))
                    for a,b in zip(part[::2],part[1::2])]
            for a,b in zip(points,points[1:]):
                d=(b-a).normalized()*(h*.079)
                r=V((-d.y,d.x))
                draw((a-r-d,b-r+d,b+r+d,a+r-d))


def enamel(center,side,kind):
    # A shared 240-degree sweep with five subdivisions per printed interval.
    scales=(
        ((-50,-25,0,25,50,75,100),"TIDE","cm"),
        ((0,2,4,6,8),"WIND","m/s"),
        ((-10,0,10,20,30),"AIR","oC"))
    ticks,title,unit=scales[kind+1]
    count=5*(len(ticks)-1)
    # One material, three padded UV islands from left to right.
    def print_at(points,color,depth):
        verts=[center+V((side*a,b,side*depth))for a,b in points]
        uv=[((kind+1.5+a/.276)/3,.5+b/.276)for a,b in points]
        geom((63,color),verts,[tuple(range(len(verts)))],False,uv)
    def ink(points):
        print_at(points,'172122',.00064)
    def scale(t,r):
        return V((r*sin(t),r*cos(t)))
    # The outer warning band follows the scale. Its major strokes stay
    # distinguishable even when the numerals only span a few pixels.
    lo=-2*pi/3
    step=4*pi/(3*count)
    print_at([scale(-i*tau/64,.135)for i in range(64)],'e3dfc5',0)
    for j in range(count+1):
        a=lo+step*j
        out=scale(a,1.)
        end=out*.117
        major=j%5==0
        start=end-out*(.019 if major else .011)
        edge=V((out.y,-out.x))*(.00206 if major else .0011)
        ink((start+edge,end+edge,end-edge,start-edge))
        if j<count:
            color='b43214' if j>=count-5 else '283536'
            print_at((scale(a,.121),scale(a,.125),scale(a+step,.125),scale(a+step,.121)),color,.00033)
        if major:
            label=scale(a,.081)
            lettering(str(ticks[j//5]),label.x,label.y,.0146,ink)
    lettering(title,0,-.047,.0138,ink)
    lettering(unit,0,-.069,.0122,ink)
