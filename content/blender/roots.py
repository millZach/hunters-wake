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
    t=(1.586-.485*cos(a)+.024*cos(4*a)+.015*cos(11*a+.58)
       -.157*abs(sin(a))**4-.065*exp(-((abs(a)-.77)/.22)**2)
       +.164*exp(-((abs(a)-1.126)/.099)**2)
       +.0051*sin(54*a)+.0121*sin(23*a)+.0035*cos(35*a+.7))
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
        density=smooth((d+.016)/(.133+.238*side))
        density=(.518+.355*smooth((d-.04)/.38)+.042*rng.normal(size=(n,n)))*density
        density*=1.-.23*side-1.34*part(d)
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
        field[:,:pad]=field[:,pad:pad+1]
        field[:,-pad:]=field[:,-pad-1:-pad]
        sides.append(field)
    data=np.stack(sides,axis=-1)
    path=Path(__file__).resolve().parents[1]/'scans'/'kestrel.groom'
    encoded=b'UWG1'+np.clip(np.rint(255*data),0,255).astype(np.uint8).tobytes()
    if not path.exists() or path.read_bytes()!=encoded:
        path.write_bytes(encoded)
