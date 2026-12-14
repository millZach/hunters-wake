"""Pattern pieces that share the same cloth surface as the coat panels."""
from geometry import *
from anatomy import strand

CLOTH=(40,'89503a')
BIND=(40,'593629')
WORN=(40,'a46748')
LINING=(40,'4c3228')
THREAD=(17,'ab8562')


def stitches(path,stride=.008,direction=(0,.001,0),size=.00063):
    # Constant-length straight stitches, including along the turnover.
    start=0
    for p,q in zip(path,path[1:]):
        v=q-p
        length=v.length
        if length<1e-6:continue
        while start<length:
            a=p+v*(start/length)+V(direction)
            b=a+v*(stride*.59/length)
            strand(THREAD,[a,b],size,4)
            start+=stride
        start-=length


def collar():
    # The outer stand is cut on the bias and buckles near the diagonal
    # closure. Roll the lip inward and join to the storm lining.
    n=128
    def site(a,u):
        x=cos(a);z=sin(a)
        front=max(-z,0);back=max(0,z)
        height=.144+.056*back-.031*front+.013*x+.012*sin(3*a-.63)
        y=1.385+height*u+.014*sin(2*a+u*3)
        crease=sin(13*u+2.7*x+3.92*z+.89*sin(4*a))
        pressure=sin(pi*u)**.75
        gather=.0062*crease-.0095*math.exp(-((crease+.74)/.24)**2)
        gather+=.0048*sin(24*u+2.87*sin(3*a)+1.75*cos(6*a+u))
        crush=.0042*cos(6*a-3*u)+.0033*sin(11*a+u)+gather*pressure
        r=.115+.011*u+.010*sin(1.65*pi*u)+crush
        depth=.122+.016*u-.007*sin(1.921*pi*u)+crush
        return V((x*r+.010*u*u,y,-.024+z*depth+.012*back*u))
    def loop(u,shrink=0,drop=0):
        return [site(i*tau/n,u)-V((cos(i*tau/n)*shrink,drop,sin(i*tau/n)*shrink)) for i in range(n)]
    outer=[loop(j/36) for j in range(37)]
    inner=[loop(1,.003,-.002),loop(1,.007,-.001),loop(.993,.009,.0009),
           loop(.954,.009),loop(.87,.011),loop(.62,.017),loop(.46,.027),loop(.22,.041)]
    def wrap(rows,material):
        faces=[]
        for j in range(len(rows)-1):
            for i in range(n):
                p=j*n+i;q=j*n+(i+1)%n
                faces.append((p,p+n,q+n,q))
        geom(material,[p for row in rows for p in row],faces,True)
    wrap(outer+inner[:3],CLOTH)
    wrap(inner[2:],LINING)
    for idx,mat,w in [(36,BIND,.00238),(33,WORN,.00113),(8,BIND,.0014)]:
        path=outer[idx]+[outer[idx][0]]
        strand(mat,path,w,6)
        if idx>30:stitches(path,.0067,(0,.00175,0),.00059)
    for a in (.54,2.45,3.91,5.59):
        offset=V((.002*cos(a),0,.002*sin(a)))
        path=[site(a,j/36)+offset for j in range(2,34)]
        strand(BIND,path,.0011,5)
        stitches(path,.0072,offset*.68,.00051)

    # These inlays sit on the stand itself, sharing the wrinkle offsets.
    # A bed beneath each light prevents it from appearing to float at a turn.
    for j in range(3):
        ends=[]
        for i in range(9):
            a=pi/2+(i-4)*.022
            pt=site(a,.39+j*.093)
            ends.append(pt+V((.0011*cos(a),0,.0011*sin(a))))
        strand((22,'453b31'),ends,.0048,9)
        strand((41,'b2a48e'),[p+V((0,0,.0021))for p in ends],.0037,9)
        strand(SIGNAL,[p+V((0,0,.00518))for p in ends[1:-1]],.00158,7)


def split_yoke():
    # Rain cape running across the shoulder blades, spaced above the rear
    # bodice. Seams and straps follow the same cylindrical section.
    n=52;m=23
    rows=[];faces=[]
    for j in range(m):
        u=j/(m-1);row=[]
        for k in range(n):
            t=k/(n-1)
            angle=(.09+t*.82)*pi
            height=1.434-.133*u+.024*cos(t*tau)-.035*math.sin(t*pi)**2*u**3
            edge=(.008*sin(6*angle+5*u)+.0043*sin(17*angle-2*u))*u
            width=.174+.057*math.sin(min(1,u*1.8)*pi*.617)
            depth=.124+.034*math.sin(u*pi*.653)+.018*u+edge
            row.append(V((width*cos(angle),height,-.009+depth*sin(angle))))
            if k and j:
                p=j*n+k
                faces.append((p-n-1,p-n,p,p-1))
        rows.append(row)
    geom(CLOTH,[p for r in rows for p in r],faces,True)
    for j in (0,m-2,m-1):
        strand(BIND if j!=m-2 else WORN,rows[j],.00191 if j!=m-2 else .00125,5)
    stitches(rows[-2],direction=(0,0,.00181))
    for i in (12,39):
        seam=[row[i] for row in rows]
        strand(BIND,seam,.00229,6)
        stitches(seam,.007,(0,0,.00221))


def straps():
    """Project load-bearing leather and the zip facing onto the sewn coat."""
    from mathutils.bvhtree import BVHTree
    verts=[];faces=[]
    for (name,mat),(vs,fs,_) in groups.items():
        if name!='CYB_body' or mat[0]!=40:continue
        offset=len(verts)
        verts.extend(V((x,z,-y)) for x,y,z in vs)
        faces.extend(tuple(i+offset for i in f) for f in fs)
    tree=BVHTree.FromPolygons(verts,faces)
    def contour(x,y,front):
        ray=1 if front else -1
        hit=tree.ray_cast((x,y,-.46*ray),(0,0,ray),.8)[0]
        if hit is not None:return hit
        return V((x,y,-.105*ray))
    def strap(points,front=True,zipper=False):
        n=11;rows=[];faces=[]
        material=(40,'6e4531') if zipper else (17,'433731')
        direction=-1 if front else 1
        for j,((x0,y0),(x1,y1)) in enumerate(zip(points,points[1:])):
            count=max(4,int(math.hypot(x0-x1,y0-y1)*106))
            for k in range(count+(j==len(points)-2)):
                u=k/count
                x=x0*(1-u)+x1*u;y=y0*(1-u)+y1*u
                row=[]
                for i in range(n):
                    t=i/(n-1)-.5
                    if zipper:
                        p=contour(x+t*.042,y,front)
                    else:
                        p=contour(x+t*.035,y,front)
                    p.z+=direction*(.0068+.0029*cos(t*pi))
                    row.append(p)
                    if rows and i:
                        a=len(rows)*n+i
                        faces.append((a-n-1,a-n,a,a-1))
                rows.append(row)
        # Leather bridges the small hollows instead of following every fold.
        for _ in range(3):
            for j in range(1,len(rows)-1):
                for i in range(n):
                    p=rows[j][i]
                    m=(rows[j-1][i].z+rows[j+1][i].z)*.5
                    p.z+=direction*.67*max(0,(m-p.z)*direction)
        geom(material,[p for r in rows for p in r],faces,True)
        off=V((0,0,direction*.002))
        for i in (0,n-1):
            path=[r[i] for r in rows]
            strand(BIND,path,.00265,7)
            stitches([r[1 if not i else n-2]for r in rows],.0061,off,.00054)
        if zipper:
            path=[r[6]+off for r in rows]
            strand((6,'735c4e'),path,.00253,7)
            for p in path:
                beam((6,'aa8a65'),p+off+V((-.003,.0012,0)),
                     p+off+V((.004,-.0011,0)),.00213,.00256)
            p=path[min(3,len(path)-1)]
            beam((6,'ab8156'),p,p+V((.007,-.023,-.014)),.0094,.0031)
        elif front:
            for j in (int(len(rows)*.31),int(len(rows)*.73)):
                left,right=rows[j][0],rows[j][-1]
                for q in (left,right):
                    beam((6,'897566'),q+off*3+V((0,-.013,0)),q+off*3+V((0,.013,0)),.004)
                for t in (-.011,.011):
                    d=off*3+V((0,t,0))
                    beam((6,'8f806b'),left+d,right+d,.0053)
                beam((6,'84634f'),left+off*2,right+off*2,.0035)
        return rows[-1]
    for s in (-1,1):
        a=strap([(s*.118,1.027),(s*.119,1.147),(s*.127,1.243),
                 (s*.143,1.33),(s*.155,1.395),(s*.162,1.431)])
        b=strap([(s*.113,1.103),(s*.116,1.184),(s*.124,1.273),
                 (s*.139,1.346),(s*.15,1.397),(s*.162,1.431)],False)
        rows=[]
        for j in range(19):
            t=j/18
            rows.append([p.lerp(q,t)+V((0,.043*sin(pi*t),0))for p,q in zip(a,b)])
        faces=[(p,p+1,p+12,p+11)for j in range(18)for i in range(10)for p in [11*j+i]]
        geom((17,'433731'),[p for r in rows for p in r],faces,True)
        for i in (0,10):
            strand(BIND,[r[i]for r in rows],.00211,6)
    strap([(-.071,1.49),(-.038,1.455),(.019,1.42),(.065,1.38),(.073,1.332),
           (.051,1.237),(.022,1.174),(-.015,1.112),(-.051,1.04)],True,True)
