"""Bake the sub-millimetre part of the groom into a pair of coverage channels.

The two sides share a pole at the crown. The sampler uses rest coordinates so
the cropped hair follows every joint, even across the face atlas seam.
"""
from pathlib import Path
from math import pi, sin, cos, exp
import numpy as np


def edge(a):
    # Polar angle of the hairline at longitude a. Broken peaks at the
    # forehead, swept-back corners, a narrow sideburn in front of each ear.
    t=(1.586-.499*cos(a)+.018*cos(4*a)+.011*cos(11*a+.58)
       -.156*abs(sin(a))**4-.067*exp(-((abs(a)-.77)/.245)**2)
       -.132*exp(-(a/.73)**4)+.024*exp(-(a/.115)**2)
       +.164*exp(-((abs(a)-1.126)/.099)**2)
       +.0049*sin(54*a)+.0084*sin(23*a)+.0035*cos(35*a+.7))
    return t


def coverage():
    n=1024
    pad=8
    xscale=(n-2*pad)/pi
    yscale=n/2.45
    x=np.arange(n)
    y=np.arange(n)[:,None]
    sides=[]
    for sign in (-1,1):
        rng=np.random.default_rng(19660+sign)
        a=np.clip((x+.5-pad)/xscale,0,pi)
        rim=np.array([edge(i*sign) for i in a])
        def part(u):
            # Glimpses of scalp left between the front rows.
            ang=np.sin(rim)*np.sin(a)
            row=2*np.abs((ang*4.35+.046*np.sin(14*u+sign)+.5)%1.-.5)
            return (np.maximum(0.,row-.69)*np.maximum(0.,1-a*.86)
                    *np.clip(u*8.,0.,1.)*np.exp(-u*2.65))
        def smooth(z):
            f=np.clip(z,0.,1.)
            return f*f*(3.-2.*f)
        d=rim-(y+.5)/yscale
        side=smooth((a-.691)/.53)*(1.-smooth((a-1.44)/.61))
        density=smooth((d+.016)/(.178+.228*side))
        density=(.518+.355*smooth((d-.04)/.38)+.042*rng.normal(size=(n,n)))*density
        density*=1.-.22*side-1.57*part(d)
        # Integrate short curves into a coverage field before generating mipmaps.
        # Fibres taper and turn towards their nearest plait.
        def strokes(count,lo,hi,spread,reach,strength,steps):
            base=rng.uniform(-.054,pi+.054,count)
            longitude=base*sign
            theta=np.array([edge(v) for v in longitude])
            theta+=rng.uniform(lo,hi,count)
            length=rng.uniform(.36,1.05,count)*reach
            sweep=spread*(rng.normal(.0,.37,count)+.54*np.sin(28*base+.7))
            bend=rng.uniform(-1,1,count)
            wave=rng.uniform(.6,1.82,count)*pi
            weight=strength*rng.uniform(.33,1.34,count)
            field=np.zeros((n,n))
            for i in range(steps):
                t=i/(steps-1)
                dx=(base+sweep*t+spread*.16*bend*np.sin(t*wave))*xscale+pad
                dy=(theta-length*t+.0053*bend*np.sin(4*t))*yscale
                ix=np.floor(dx).astype(np.int32)
                iy=np.floor(dy).astype(np.int32)
                fx,fy=dx-ix,dy-iy
                for j,k,b in ((0,0,(1-fx)*(1-fy)),(1,0,fx*(1-fy)),(0,1,(1-fx)*fy),(1,1,fx*fy)):
                    np.add.at(field,((iy+k)%n,np.clip(ix+j,0,n-1)),b*weight*(.12+.88*sin(pi*t)**.51))
            return 1.-np.exp(-field)
        thin=strokes(47400,-.477,.022,.038,.052,.345,27)
        boundary=strokes(2650,-.124,.062,.068,.107,.39,52)
        loose=strokes(1411,-.091,.018,.093,-.085,.67,66)
        # Let the last few millimetres of each wisp show bare skin
        # between roots. Taper the cropped sides above the temples.
        roots=smooth((d+.041)/(.121+.139*side))
        short=thin*(.153+.48*roots)*(1.-.32*side)
        field=1.-(1.-density)*(1.-short)*(1.-.62*boundary)*(1.-.69*loose)
        field*=1.-.28*side*(1.-smooth((d-.092)/.326))
        # Strands plastered flat against the temples are thinner than one
        # texel. Integrate over their length before the cooker makes mipmaps.
        # Each lock shares a root, then splits and curls away near its tip.
        wet=np.zeros((n,n))
        u=np.linspace(0.,1.,941)
        for k in range(13):
            a=.793 if not k else rng.uniform(.689,1.137)
            t=edge(sign*a)-rng.uniform(.017,.094)
            reach=(.541 if sign>0 else .488) if not k else rng.uniform(.161,.367)
            arc=rng.uniform(.013,.15)
            bow=rng.uniform(-.037,.037)
            for strand in range(rng.integers(2,6)):
                bend=rng.uniform(-.031,.036)
                f=rng.uniform(.62,1.05) if strand else 1.
                s=u*f
                curl=(.014+.011*sin(k*.94)**2)*np.sin(9.16*s+k*.73)
                path=a+arc*s+bow*np.sin(s*4.61)+curl+bend*s*s
                ix=path*xscale+pad-.5
                iy=(t+reach*s+.009*np.sin(12.26*s))*yscale-.5
                x0=ix.astype(int);y0=iy.astype(int)
                fx=ix-x0;fy=iy-y0
                weight=(.39 if strand else .74)*np.hypot(np.gradient(ix),np.gradient(iy))
                weight*=(1-u**3)*(.77+.23*np.sin(u*7.32+k))
                for dx,dy,v in ((0,0,(1-fx)*(1-fy)),(1,0,fx*(1-fy)),(0,1,(1-fx)*fy),(1,1,fx*fy)):
                    np.add.at(wet,(y0+dy,x0+dx),weight*v)
        field=1.-(1.-field)*np.exp(-1.73*wet)
        field[:,:pad]=field[:,pad:pad+1]
        field[:,-pad:]=field[:,-pad-1:-pad]
        sides.append(field)
    data=np.stack(sides,axis=-1)
    path=Path(__file__).resolve().parents[1]/'scans'/'kestrel.groom'
    encoded=b'UWG1'+np.clip(np.rint(255*data),0,255).astype(np.uint8).tobytes()
    if not path.exists() or path.read_bytes()!=encoded:
        path.write_bytes(encoded)


def plait(row,path,basis):
    """Three locks cross alternately. Give each one a continuous direction
    map in the otherwise unused interval between strands and scalp UVs.
    """
    from geometry import V, mesh, blender, tau, strand
    from random import Random
    stride=4
    n=stride*(len(path)-1)+1
    steps=9

    def sample(nodes,k):
        j=min(len(nodes)-2,k//stride)
        u=k/stride-j
        a,b,c,d=(nodes[max(0,min(len(nodes)-1,j+l))] for l in (-1,0,1,2))
        return b+.5*u*((c-a)+u*((2*a-5*b+4*c-d)+u*(3*(b-c)+d-a)))

    centers=[sample(path,k) for k in range(n)]
    axes=[sample(basis,k).normalized() for k in range(n)]
    sides=[axes[j].cross(centers[min(j+1,n-1)]-centers[max(0,j-1)]).normalized() for j in range(n)]
    length=[0.]
    for j in range(1,n):
        length.append(length[-1]+(centers[j]-centers[j-1]).length)
    for lock,dye in enumerate(('322017','201613','3c2a20')):
        fiber=[];radii=[]
        for k,p in enumerate(centers):
            j=k/stride
            phase=j*(1.317+.097*sin(row*3.62))+.612*sin(j*.311+row)+row*1.47+tau*lock/3
            thick=min(1.,(j+.32)/6.83)*(.937+.061*sin(j*.76+row)+.081*sin(row*1.37))
            # A figure eight in section gives two crossings per cycle.
            offset=.00353*sin(phase)*sides[k]+.00128*sin(phase*2)*axes[k]
            fiber.append(p+thick*offset)
            radii.append(.00028+.00209*thick+.00023*sin(phase*2.471)*thick)
        pts=[];faces=[];uv=[]
        transverse=axes[0]
        for k,p in enumerate(fiber):
            along=(fiber[min(n-1,k+1)]-fiber[max(0,k-1)]).normalized()
            transverse=(transverse-along.dot(transverse)*along).normalized()
            across=along.cross(transverse).normalized()
            for j in range(steps):
                a=tau*j/steps
                pts.append(blender(p+radii[k]*(cos(a)*transverse+.95*sin(a)*across)))
                if k:
                    q=steps*(k-1)
                    a=q+j;b=q+(j+1)%steps
                    faces.append((a,b,b+steps,a+steps))
                    uv.extend((.003+.033*(j+x)/steps,1.-length[k-1+y]/length[-1])
                              for x,y in ((0,0),(1,0),(1,1),(0,1)))
        ob=mesh(f'CYB_head_25_Plait_{row}_{lock}',pts,faces,(25,dye),[True]*len(faces))
        layer=ob.data.uv_layers.new(name='Weave')
        for loop in ob.data.loops:
            layer.data[loop.index].uv=uv[loop.index]
        # Follow the real plait through its turns. Short clumps separate
        # at a crossing and fall back into the lock a few millimetres on.
        rng=Random(6473+127*row+36*lock)
        for j in range(20):
            begin=rng.randrange(8,n-31)
            count=rng.randrange(11,30)
            angle=rng.uniform(-1.73,1.73)
            rate=rng.uniform(-.74,.74)
            loose=rng.uniform(.00032,.00146)
            radius=rng.uniform(.000063,.000147)
            pathlet=[];width=[]
            for step in range(count):
                u=step/(count-1)
                k=begin+step
                t=angle+u*rate+.12*sin(5*u+.32*begin)
                tangent=(fiber[k+1]-fiber[k-1]).normalized()
                normal=(axes[k]*cos(t)+sides[k]*sin(t))
                normal=(normal-tangent*tangent.dot(normal)).normalized()
                spread=.89*radii[k]+loose*sin(pi*u)**.72
                pathlet.append(fiber[k]+spread*normal)
                width.append(radius*(.53+.52*sin(pi*u)))
            strand((25,rng.choice(('251913','281e19','3d2b21','211713'))),pathlet,width,3)
