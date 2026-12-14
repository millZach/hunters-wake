"""Eyelid folds, wet line, tapered lashes and a ceramic behind-ear insert."""
from geometry import *


def eyelid(side,upper,coords,faces,columns,skin,head):
    """Match the surrounding skin at the rim including pigment and shading.

    Interpolate the existing head's UVs and normals on the boundary. The
    return from the wet margin through the crease needs a continuous highlight.
    """
    def sample(p):
        q,_,index,_=skin.ray_cast((p.x,p.y,-.34),(0,0,1),.31)
        if q is None:raise ValueError("No surface under the eyelid")
        face=head.polygons[index]
        local=V(blender(q))
        layers=head.uv_layers.active.data
        values=head.color_attributes.active_color.data
        uv=V((0.,0.));rgb=V();normal=V();total=0.
        # Close to the lid, all incident polygons are very small quads.
        for l in face.loop_indices:
            k=head.loops[l].vertex_index
            vertex=head.vertices[k]
            w=1./max(1.e-11,(vertex.co-local).length_squared)
            uv+=w*layers[l].uv
            rgb+=w*V(values[k].color[:3])
            normal+=w*vertex.normal
            total+=w
        return uv/total,rgb/total,normal.normalized()

    if (side>0)!=upper:faces=[f[::-1]for f in faces]
    ob=mesh("CYB_head_24_Lid",[blender(q)for q in coords],faces,
            (24,'945c42'),[True]*len(faces))
    me=ob.data
    tex=me.uv_layers.new(name='Head')
    tint=me.color_attributes.new(name='Pigment',type='BYTE_COLOR',domain='POINT')
    uv=[];normals=[]
    for j in range(len(coords)//columns):
        a=j*columns
        end,light,edge=sample(coords[a+columns-1])
        middle,dye,_=sample(coords[a+columns-3])
        for k in range(columns):
            t=k/(columns-1)
            uv.append(middle.lerp(end,t*t))
            color=dye.lerp(light,t)
            tint.data[a+k].color=tuple(color)+(1.,)
            n=me.vertices[a+k].normal
            if n.dot(edge)<0:n=-n
            normals.append(n.lerp(edge,.12+.88*t**1.35).normalized())
    for loop in me.loops:tex.data[loop.index].uv=uv[loop.vertex_index]
    me.normals_split_custom_set_from_vertices(normals)
    me.update()


def eyes(side, skin_point, strand, skin, head):
    brown=(25,'281914')
    def lid(t,upper):
        curve=sin(pi*t)**.82
        px=.01746+.02894*t
        py=1.63257+.00156*t+(.00356 if upper else -.00323)*curve
        py+=(.00042 if upper else -.00032)*sin(t*tau)
        py+=.00037*side*t
        pz=-.14164+.00913*t-.00511*curve
        return V((side*px,py,pz))
    # Join the lens to the two lids, including both corners. This stops the
    # sclera escaping through the outside of the eye during a blink.
    cornea=[];fs=[]
    for j in range(41):
        t=j/40
        a=lid(t,False)
        b=lid(t,True)
        for k in range(15):
            u=k/14
            q=a.lerp(b,u)
            q.z-=.00081*sin(pi*u)*sin(pi*t)**.742
            cornea.append(q)
            if j and k:
                h=15*j+k
                fs.append((h-16,h-15,h,h-1))
    geom((26,'d5bdaa'),cornea,fs,True)
    for upper in (True,False):
        rim=[lid(k/40,upper)for k in range(41)]
        # Construct the full wedge of skin from the orbital edge to the
        # conjunctiva. The two end loops converge at the canthi.
        grid=[];faces=[];m=8
        for j,p in enumerate(rim):
            t=j/40
            width=sin(pi*t)**.43
            border=skin_point(p.x,p.y+(.00582 if upper else -.00624)*width,-.00034)
            for k in range(m):
                u=k/(m-1)
                q=p.lerp(border,u)
                q.z-=(.00071 if upper else .00059)*sin(pi*u)*width
                grid.append(q)
                if j and k:
                    a=j*m+k
                    faces.append((a-m-1,a-m,a,a-1))
        eyelid(side,upper,grid,faces,m,skin,head)
        def taper(width):
            return [.00008+width*sin(pi*i/40)**.59 for i in range(41)]
        if upper:
            strand(brown,rim,taper(.00043),6)
            for j in range(52):
                t=.09+.881*j/52
                a=lid(t,True)
                flick=V((side*(.00062+.00116*t),.00043,-.00149-.0015*t))
                strand(brown,[a,a+flick*.5,a+flick+V((side*.00022,.00054,-.00013))],
                       [.000105,.000061,.000013],4)
        else:
            strand((24,'955749'),[p+V((0,.000097,-.00015)) for p in rim],taper(.000085),5)
    ellipsoid((24,'9a5143'),(side*.0186,1.63272,-.1422),(.00134,.00055,.00042),14,9)


def auricle(side, skin, strand):
    # Behind the pinna, with the cable entering the implant under the hair.
    # Body vertices outside the orbital mesh have not been scaled laterally.
    def contact(y,z,lift=.0019):
        hit=skin.ray_cast((side*.16,y,z),(-side,0,0),.155)[0]
        if hit is None:
            return V((side*.059,y,z))
        return hit+V((side*lift,0,0))
    # A ceramic earpiece runs under the ear into the upper neck.
    hook=[contact(y,z,.00126) for y,z in [
        (1.632,-.047),(1.635,-.039),(1.634,-.032),(1.631,-.025),
        (1.627,-.021),(1.619,-.017),(1.609,-.015),(1.602,-.014)]]
    strand((6,'887663'),hook,[.001,.0021,.0025,.0031,.0033,.00367,.0047,.0052],10)
    layers=[(1.622,-.014,.002),(1.614,-.013,.006),(1.604,-.011,.009),
            (1.594,-.013,.015),(1.586,-.015,.019),(1.577,-.016,.023),
            (1.566,-.017,.024),(1.557,-.018,.024),(1.542,-.019,.024),
            (1.527,-.021,.028),(1.513,-.023,.028),(1.498,-.026,.022),
            (1.481,-.026,.016),(1.46,-.027,.011)]
    points=[];faces=[]
    for j,(y,z,w) in enumerate(layers):
        for i in range(13):
            u=i/6-1
            q=contact(y,z+w*u,.0023+.0007*(1-u*u))
            points.append(q)
            if i and j:
                a=j*13+i
                faces.append((a-14,a-1,a,a-13))
    geom((41,'bdad96'),points,faces,True)
    for i in (0,12):
        strand((22,'393836'),points[i::13],.00112,7)
    strand((6,'85755d'),[p+V((side*.00044,0,0))for p in points[5::13]],.00082,7)
    for j in (4,5,6):
        p=points[j*13+3]
        tube((22,'484138'),p,p+V((side*.001,0,0)),.00196,12)
        tube((6,'625341'),p+V((side*.001,0,0)),p+V((side*.00144,0,0)),.00121,10)


def vertebrae(skin,strand):
    """Three interlocking plates bridge the lower ends of the auricular shells."""
    def point(x,y,d):
        v=skin.ray_cast((x,y,.147),(0,0,-1),.174)[0]
        if v is None:
            v=V((x,y,.014-6.7*x*x))
        z=max(v.z,.0141-7.98*x*x+(1.536-y)*.147)
        return V((x,y,z+d))
    for j in range(3):
        mid=1.554-j*.0192
        rows=[];pts=[];faces=[]
        for i in range(7):
            u=i/6
            row=[]
            for k in range(25):
                v=k/12-1
                x=(.039+.0021*j+.0027*u)*v
                y=mid+.0097-.021*u-.0074*v*v+.0034*math.exp(-v*v*7)
                height=.0019+.0022*sin(pi*u)**.55+.0016*math.exp(-v*v*9)
                p=point(x,y,height)
                pts.append(p)
                row.append(p)
                if i and k:
                    a=i*25+k
                    faces.append((a-26,a-1,a,a-25))
            rows.append(row)
        geom((41,'cfbc9f'),pts,faces,True)
        strand((22,'443832'),rows[-1],.00078,7)
        for k in (2,22):
            strand((6,'7e6d52'),[r[k]for r in rows],.00042,6)
        o=point(0.,mid+.002,.0061)
        ellipsoid((22,'403932'),o,(.0059,.0094,.0024),18,11)
        ellipsoid((6,'6c5b3d'),o+V((0,0,.00191)),(.00424,.00742,.00151),18,11)
        ellipsoid((23,'e98c2a'),o+V((0,0,.00311)),(.00257,.00542,.00159),18,11)
