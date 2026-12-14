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
            # Keep the continuous orbital rim on one hemisphere through
            # the turn under the brow. The final column meets the head.
            x=abs(coords[a+k].x)
            ny=(-.21-.23*sin(pi*t)) if upper else (.275-.32*t)
            socket=V(blender((side*(.227+16*(x-.031)),ny,-1))).normalized()
            n=me.vertices[a+k].normal
            if n.dot(socket)<0:n=-n
            n=socket.lerp(n,(.498 if upper else .371)*(1-t))
            normals.append(n.lerp(edge,t**2.6).normalized())
    for loop in me.loops:tex.data[loop.index].uv=uv[loop.vertex_index]
    me.normals_split_custom_set_from_vertices(normals)
    me.update()


def eyes(side, skin_point, strand, skin, head):
    brown=(25,'281914')
    def lid(t,upper):
        curve=sin(pi*t)**.82
        px=.01746+.02894*t
        py=1.6317+.00315*t+(.00536 if upper else -.00404)*curve
        py+=(.00066 if upper else .00028)*sin(t*tau)
        py+=.00037*side*t
        # Settle the medial corner on the actual nasal wall. The outer
        # corner still meets the temple at the same depth.
        pz=-.14156+.00875*t-.00551*curve+.00509*(1-t)**4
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
            q.z-=.00111*sin(pi*u)*sin(pi*t)**.742
            cornea.append(q)
            if j and k:
                h=15*j+k
                fs.append((h-16,h-15,h,h-1))
    geom((26,'d5bdaa'),cornea,fs if side>0 else [f[::-1] for f in fs],True)
    hairs=Random(48+side)
    for upper in (True,False):
        rim=[lid(k/40,upper)for k in range(41)]
        # Construct the full wedge of skin from the orbital edge to the
        # conjunctiva. The two end loops converge at the canthi.
        grid=[];faces=[];m=8
        for j,p in enumerate(rim):
            t=j/40
            width=sin(pi*t)**.47
            border=skin_point(p.x,p.y+(.00518 if upper else -.00648)*width,-.00024)
            for k in range(m):
                u=k/(m-1)
                q=p.lerp(border,u)
                # Roll the lid into a recessed crease under the brow bone.
                if upper:
                    # Lip of the tarsal plate, a line of shadow, then a
                    # deeper return into the hood of the upper eyelid.
                    bulge=.00204*sin(pi*u)+.00063*math.exp(-((u-.31)/.184)**2)
                    fold=.00126*math.exp(-((u-.716)/.146)**2)
                else:
                    bulge=.00131*sin(pi*u)+.00044*math.exp(-((u-.21)/.161)**2)
                    fold=.00034*math.exp(-((u-.762)/.151)**2)
                q.z-=(bulge-fold)*width*min(1.,u*7)
                grid.append(q)
                if j and k:
                    a=j*m+k
                    faces.append((a-m-1,a-m,a,a-1))
        eyelid(side,upper,grid,faces,m,skin,head)
        def taper(width):
            return [.00008+width*sin(pi*i/40)**.59 for i in range(41)]
        if upper:
            strand(brown,rim,taper(.000437),7)
            for j in range(67):
                t=.109+.836*(j+hairs.uniform(-.435,.435))/67
                a=lid(t,True)
                length=hairs.uniform(.69,1.22)*sin(pi*t)**.31
                # The rain pulls neighbouring lashes into small fans. A
                # curved tip cuts a readable edge against the upper lid.
                sweep=.0011+.0028*t+.00054*sin(j*1.36)
                flick=V((side*sweep,.00006,-.00352-.00317*t))*length
                path=[a,a+.43*flick-V((0,.00044,0)),
                      a+.79*flick+V((0,.00084*length,0)),
                      a+flick+V((side*.00052,.00286*length,-.00012))]
                width=hairs.uniform(.000082,.000129) if j%3 else .000146
                # Store the attachment for every vertex, including the
                # tip. A complete lash pivots with the moving margin.
                strand((59,'281914'),path,[width,width*.9,width*.56,.000013],4,
                       anchor=(t,(a.z+.157)*32))
        else:
            strand((24,'af6954'),[p+V((0,.00009,-.00009)) for p in rim],taper(.000128),5)
            # Plant sparse clusters in the rolled skin below the tear line.
            # Interpolate on the actual wedge so the roots stay attached.
            for j in range(16):
                t=.205+.699*(j+hairs.uniform(-.41,.41))/16
                for _ in range(1+(hairs.random()<.42)):
                    u=40*(t+hairs.uniform(-.012,.012))
                    k=int(u)*m
                    r=hairs.uniform(.64,1.29)
                    h=int(r)
                    a=grid[k+h].lerp(grid[k+h+1],r-h)
                    b=grid[k+h+m].lerp(grid[k+h+m+1],r-h)
                    root=a.lerp(b,u-int(u))
                    d=V((side*(.00021+.00126*t),-.00154,-.00137))*hairs.uniform(.61,1.21)
                    strand((25,'593429'),[root,root+d*.56+V((0,.00031,0)),root+d],
                           [.000064,.000046,.000008],3)
    corner=lid(.043,False).lerp(lid(.043,True),.45)
    ellipsoid((24,'9a5143'),corner+V((0,0,-.00022)),(.00141,.00077,.00049),14,9)


def auricle(side, skin, strand):
    # Behind the pinna, with the cable entering the implant under the hair.
    # Body vertices outside the orbital mesh have not been scaled laterally.
    def contact(y,z,lift=.0019):
        # Follow a radial arc at the nape. A purely lateral ray skips
        # over a narrow neck and leaves square tabs behind the ear.
        t=min(1.,max(0.,(1.61-y)*28.))
        t=t*t*(3.-2.*t)
        a=t*(z+.033)/.044
        axis=V((side*cos(a),0,sin(a)))
        origin=V((0,y,z+t*(-.033-z)))
        hit=skin.ray_cast(origin+axis*.16,-axis,.1598)[0]
        if hit is None:
            raise ValueError(f"Unseated ceramic insert at {y}, {z}")
        return hit+axis*lift
    # A ceramic earpiece runs under the ear into the upper neck.
    hook=[contact(y,z,.00126) for y,z in [
        (1.632,-.047),(1.635,-.039),(1.634,-.032),(1.631,-.025),
        (1.627,-.021),(1.619,-.017),(1.609,-.015),(1.602,-.014)]]
    strand((6,'887663'),hook,[.001,.0021,.0025,.0031,.0033,.00367,.0047,.0052],10)
    layers=[(1.622,-.014,.002),(1.614,-.013,.006),(1.604,-.010,.013),
            (1.594,-.011,.018),(1.586,-.014,.023),(1.577,-.016,.027),
            (1.566,-.017,.029),(1.557,-.018,.031),(1.542,-.018,.034),
            (1.527,-.019,.033),(1.513,-.021,.035),(1.498,-.023,.030),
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
    # Rows descend from the ear to the neck. Mirror the shell winding
    # so the visibility bake samples the outside of both inserts.
    geom((41,'bdad96'),points,faces if side<0 else [f[::-1] for f in faces],True)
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
